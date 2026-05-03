#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>
#include <std_msgs/msg/header.hpp>

#include <cv_bridge/cv_bridge.hpp>
#include <image_transport/image_transport.hpp>

#include <opencv2/opencv.hpp>

#include "face_verification_msgs/msg/recognition_result.hpp"

#include <vector>
#include <string>

class KinectCameraViewer : public rclcpp::Node
{
public:
  KinectCameraViewer()
  : Node("kinect_camera_viewer")
  {
    auto qos = rclcpp::SensorDataQoS();

    rgb_sub_ = create_subscription<sensor_msgs::msg::Image>(
      "/kinect/rgb/image_raw", qos,
      std::bind(&KinectCameraViewer::rgbCallback, this, std::placeholders::_1)
    );

    depth_sub_ = create_subscription<sensor_msgs::msg::Image>(
      "/kinect/depth/image_raw", qos,
      std::bind(&KinectCameraViewer::depthCallback, this, std::placeholders::_1)
    );

    // Crop publisher -> FaceRecognitionNode
    face_pub_ = image_transport::create_publisher(this, "/kinect/face/cropped");

    // Subscribe to recognition result
    result_sub_ = create_subscription<face_verification_msgs::msg::RecognitionResult>(
      "/face_recognition/result",
      10,
      std::bind(&KinectCameraViewer::resultCallback, this, std::placeholders::_1)
    );

    if (!face_cascade_.load("/usr/share/opencv4/haarcascades/haarcascade_frontalface_default.xml")) {
      RCLCPP_FATAL(get_logger(), "Cannot load Haar cascade");
      rclcpp::shutdown();
      return;
    }

    last_result_.name = "Unknown";
    last_result_.role = "-";
    last_result_.confidence = 0.0f;
    last_result_.authorized = false;
    last_result_time_ = now();

    RCLCPP_INFO(get_logger(), "KinectCameraViewer READY (crop + recognition result, no imshow)");
  }

private:
  void rgbCallback(const sensor_msgs::msg::Image::SharedPtr msg)
  {
    try {
      rgb_frame_ = cv_bridge::toCvCopy(msg, "bgr8")->image;
    } catch (const cv_bridge::Exception& e) {
      RCLCPP_ERROR(get_logger(), "cv_bridge rgb error: %s", e.what());
      return;
    }
    process();
  }

  void depthCallback(const sensor_msgs::msg::Image::SharedPtr msg)
  {
    try {
      depth_frame_ = cv_bridge::toCvCopy(msg, "16UC1")->image;
    } catch (const cv_bridge::Exception& e) {
      RCLCPP_ERROR(get_logger(), "cv_bridge depth error: %s", e.what());
      return;
    }
    process();
  }

  void resultCallback(const face_verification_msgs::msg::RecognitionResult::SharedPtr msg)
  {
    last_result_ = *msg;
    last_result_time_ = now();
  }

  void process()
  {
    if (rgb_frame_.empty())
      return;

    const bool have_depth = !depth_frame_.empty();

    cv::Mat gray;
    cv::cvtColor(rgb_frame_, gray, cv::COLOR_BGR2GRAY);

    std::vector<cv::Rect> faces;
    face_cascade_.detectMultiScale(gray, faces, 1.1, 5, 0, cv::Size(80, 80));

    for (const auto& face : faces)
    {
      // (depth optional) – păstrăm logica ta
      bool real_face = true;

      if (have_depth) {
        cv::Rect r = face & cv::Rect(0, 0, depth_frame_.cols, depth_frame_.rows);
        if (r.width > 0 && r.height > 0) {
          cv::Mat depth_roi = depth_frame_(r);
          double minD = 0, maxD = 0;
          cv::minMaxLoc(depth_roi, &minD, &maxD);
          double depth_range = maxD - minD;
          real_face = (depth_range > 200.0);
        }
      }

      // publish crop ALWAYS (important for enrollment)
      cv::Rect r = face & cv::Rect(0, 0, rgb_frame_.cols, rgb_frame_.rows);
      if (r.width <= 0 || r.height <= 0)
        continue;

      cv::Mat cropped = rgb_frame_(r).clone();

      auto out_msg = cv_bridge::CvImage(std_msgs::msg::Header(), "bgr8", cropped).toImageMsg();
      out_msg->header.stamp = now();
      out_msg->header.frame_id = "kinect_face_cropped";

      face_pub_.publish(out_msg);

      (void)real_face; // momentan nu mai desenăm overlay, doar crop
    }
  }

private:
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr rgb_sub_;
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr depth_sub_;
  rclcpp::Subscription<face_verification_msgs::msg::RecognitionResult>::SharedPtr result_sub_;

  image_transport::Publisher face_pub_;

  cv::CascadeClassifier face_cascade_;
  cv::Mat rgb_frame_;
  cv::Mat depth_frame_;

  face_verification_msgs::msg::RecognitionResult last_result_;
  rclcpp::Time last_result_time_;

  const double result_timeout_sec_{1.0};
};

int main(int argc, char **argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<KinectCameraViewer>());
  rclcpp::shutdown();
  return 0;
}
