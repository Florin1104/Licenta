#include <rclcpp/rclcpp.hpp>
#include <image_transport/image_transport.hpp>
#include <sensor_msgs/msg/image.hpp>
#include <cv_bridge/cv_bridge.hpp>
#include <opencv2/opencv.hpp>
#include <ctime>
#include <thread>

class MonitoringCameraNode : public rclcpp::Node
{
public:
  MonitoringCameraNode()
  : Node("monitoring_camera_node")
  {
    // ---- Parametri ----
    device_index_ = this->declare_parameter<int>("device_index", 2);
    width_ = this->declare_parameter<int>("width", 640);
    height_ = this->declare_parameter<int>("height", 480);
    fps_ = this->declare_parameter<int>("fps", 30); // Crescut la 30 pentru fluiditate
    topic_ = this->declare_parameter<std::string>("topic", "/monitor/rgb/image_raw");
    motion_threshold_ = this->declare_parameter<int>("motion_threshold", 3000);

    pub_ = image_transport::create_publisher(this, topic_);

    // Încercăm deschiderea inițială
    openCamera();

    // Timer-ul rulează la frecvența dorită
    auto period_ms = std::chrono::milliseconds(1000 / std::max(1, fps_));
    timer_ = this->create_wall_timer(period_ms, std::bind(&MonitoringCameraNode::captureFrame, this));
  }

  ~MonitoringCameraNode()
  {
    if (cap_.isOpened()) {
      cap_.release();
    }
  }

private:
  void openCamera()
  {
    if (cap_.isOpened()) cap_.release();
    
    cap_.open(device_index_, cv::CAP_V4L2);
    if (!cap_.isOpened()) {
      RCLCPP_ERROR(this->get_logger(), "Eroare hardware: Nu pot deschide /dev/video%d", device_index_);
    } else {
      cap_.set(cv::CAP_PROP_FRAME_WIDTH, width_);
      cap_.set(cv::CAP_PROP_FRAME_HEIGHT, height_);
      cap_.set(cv::CAP_PROP_FPS, fps_);
      RCLCPP_INFO(this->get_logger(), "Cameră conectată la /dev/video%d", device_index_);
    }
  }

  void captureFrame()
  {
    cv::Mat frame;
    
    // ---- LOGICA AUTO-RECOVERY ----
    if (!cap_.isOpened() || !cap_.read(frame) || frame.empty()) {
      error_count_++;
      if (error_count_ >= max_errors_) {
        RCLCPP_WARN(this->get_logger(), "Senzor deconectat. Încerc reconectarea...");
        openCamera();
        error_count_ = 0;
      }
      return;
    }
    error_count_ = 0;

    // ---- LOGICA DETECȚIE MIȘCARE ----
    cv::Mat gray, diff, thresh;
    cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);
    cv::GaussianBlur(gray, gray, cv::Size(7, 7), 0); // Optimizat de la 21 la 7

    bool motion_now = false;
    if (!prev_frame_.empty()) {
      cv::absdiff(prev_frame_, gray, diff);
      cv::threshold(diff, thresh, 25, 255, cv::THRESH_BINARY);
      cv::dilate(thresh, thresh, cv::Mat(), cv::Point(-1, -1), 2);
      
      if (cv::countNonZero(thresh) > motion_threshold_) {
        motion_now = true;
      }
    }
    prev_frame_ = gray.clone();

    // ---- DESENARE OVERLAY (Vizibil în User Page / Camere) ----
    
    // 1. Indicator Mișcare
    if (motion_now) {
      // Dreptunghi roșu în colț cu text
      cv::rectangle(frame, cv::Point(10, 10), cv::Point(180, 40), cv::Scalar(0, 0, 255), -1);
      cv::putText(frame, "MOTION DETECTED", cv::Point(15, 30), 
                  cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(255, 255, 255), 2);
    }

    // 2. Timestamp (Data și Ora curentă)
    time_t rawtime;
    struct tm * timeinfo;
    char time_buffer[80];
    time(&rawtime);
    timeinfo = localtime(&rawtime);
    strftime(time_buffer, sizeof(time_buffer), "%d-%m-%Y %H:%M:%S", timeinfo);
    
    // Text fundal (negru) pentru lizibilitate ceas
    cv::putText(frame, time_buffer, cv::Point(width_ - 185, height_ - 15), 
                cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 0, 0), 2);
    // Text ceas (alb)
    cv::putText(frame, time_buffer, cv::Point(width_ - 185, height_ - 15), 
                cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(255, 255, 255), 1);

    // ---- PUBLICARE ROS ----
    std_msgs::msg::Header header;
    header.stamp = now();
    header.frame_id = "monitor_rgb_frame";

    auto msg = cv_bridge::CvImage(header, "bgr8", frame).toImageMsg();
    pub_.publish(msg);
  }

  // Membri
  int device_index_{2};
  int width_{640};
  int height_{480};
  int fps_{30};
  std::string topic_;
  
  // Detecție mișcare
  cv::Mat prev_frame_;
  int motion_threshold_{3000};
  
  // Auto-recovery
  int error_count_{0};
  const int max_errors_{15};

  cv::VideoCapture cap_;
  image_transport::Publisher pub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

int main(int argc, char** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<MonitoringCameraNode>());
  rclcpp::shutdown();
  return 0;
}