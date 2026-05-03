#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>
#include <cv_bridge/cv_bridge.hpp>

#include "face_verification_msgs/srv/start_enroll.hpp"
#include "face_verification_msgs/srv/stop_enroll.hpp"
#include "face_verification_msgs/msg/recognition_result.hpp"
#include <std_msgs/msg/string.hpp>

#include <opencv2/opencv.hpp>
#include <opencv2/face.hpp>

#include <filesystem>
#include <vector>
#include <map>
#include <string>
#include <algorithm>

namespace fs = std::filesystem;

class FaceRecognitionNode : public rclcpp::Node
{
public:
  FaceRecognitionNode()
  : Node("face_recognition_node")
  {
    // -------------------- Parameters (defaults keep current behavior) --------------------
    this->declare_parameter<std::string>("dataset_path", "/home/florin/ros2_ws/dataset");
    this->declare_parameter<std::string>("model_path",   "/home/florin/ros2_ws/models/face_lbph.yml");
    this->declare_parameter<double>("recognition_threshold", 70.0);
    this->declare_parameter<int>("enroll_required", 20);

    // ✅ NEW: stabilization parameter
    this->declare_parameter<int>("stable_required", 3);

    dataset_path_ = this->get_parameter("dataset_path").as_string();
    model_path_   = this->get_parameter("model_path").as_string();
    recognition_threshold_ = this->get_parameter("recognition_threshold").as_double();
    enroll_required_ = this->get_parameter("enroll_required").as_int();
    stable_required_ = this->get_parameter("stable_required").as_int();

    // Ensure model directory exists
    try {
      fs::create_directories(fs::path(model_path_).parent_path());
    } catch (...) {
      // ignore
    }

    auto qos = rclcpp::SensorDataQoS();

    face_sub_ = create_subscription<sensor_msgs::msg::Image>(
      "/kinect/face/cropped",
      qos,
      std::bind(&FaceRecognitionNode::faceCallback, this, std::placeholders::_1)
    );

    result_pub_ = create_publisher<face_verification_msgs::msg::RecognitionResult>(
      "/face_recognition/result", 10
    );

    start_enroll_srv_ = create_service<face_verification_msgs::srv::StartEnroll>(
      "/face_recognition/start_enroll",
      std::bind(&FaceRecognitionNode::startEnrollCallback, this,
        std::placeholders::_1, std::placeholders::_2)
    );

    stop_enroll_srv_ = create_service<face_verification_msgs::srv::StopEnroll>(
      "/face_recognition/stop_enroll",
      std::bind(&FaceRecognitionNode::stopEnrollCallback, this,
        std::placeholders::_1, std::placeholders::_2)
    );

    recognizer_ = cv::face::LBPHFaceRecognizer::create();

 
    // ✅ ADĂUGAT AICI: Inițializarea publisher-ului pentru LCD
    door_pub_ = create_publisher<std_msgs::msg::String>("/sensor/door_control", 10);
    last_sent_time_ = this->now();

    // ✅ Load model + rebuild label_map_ at startup
    if (fs::exists(model_path_)) {
      try {
        recognizer_->read(model_path_);
        loadDataset(); // important: rebuild mapping + images_ list (for info)
        model_trained_ = !images_.empty(); // trained is valid only if dataset has data
        RCLCPP_INFO(get_logger(), "LBPH model loaded from disk: %s", model_path_.c_str());
        RCLCPP_INFO(get_logger(), "Dataset loaded: %zu samples, %zu identities",
                    images_.size(), label_map_.size());
      } catch (...) {
        model_trained_ = false;
        RCLCPP_WARN(get_logger(), "Failed to read model, waiting for enrollment");
      }
    } else {
      RCLCPP_WARN(get_logger(), "No saved model found – waiting for enrollment");
    }

    RCLCPP_INFO(get_logger(),
      "Face Recognition Node READY | dataset=%s | model=%s | thr=%.2f | enroll_required=%d | stable_required=%d",
      dataset_path_.c_str(), model_path_.c_str(), recognition_threshold_, enroll_required_, stable_required_);
  }

private:
  /* ================= DATASET ================= */

  void loadDataset()
  {
    images_.clear();
    labels_.clear();
    label_map_.clear();
    next_label_ = 0;

    if (!fs::exists(dataset_path_)) {
      RCLCPP_WARN(get_logger(), "Dataset path does not exist: %s", dataset_path_.c_str());
      return;
    }

    // ✅ stable order: sort user folders
    std::vector<fs::path> user_dirs;
    for (const auto& entry : fs::directory_iterator(dataset_path_)) {
      if (entry.is_directory()) user_dirs.push_back(entry.path());
    }
    std::sort(user_dirs.begin(), user_dirs.end());

    for (const auto& user_dir : user_dirs) {
      int label = next_label_++;
      label_map_[label] = user_dir.filename().string(); // ex: "admin_Florin"

      // ✅ stable order for images too
      std::vector<fs::path> imgs;
      for (const auto& img : fs::directory_iterator(user_dir)) {
        if (img.is_regular_file()) imgs.push_back(img.path());
      }
      std::sort(imgs.begin(), imgs.end());

      for (const auto& img_path : imgs) {
        cv::Mat face = cv::imread(img_path.string(), cv::IMREAD_GRAYSCALE);
        if (face.empty()) continue;

        cv::resize(face, face, cv::Size(160, 160));
        images_.push_back(face);
        labels_.push_back(label);
      }
    }
  }

  bool retrainAndSave()
  {
    loadDataset();

    if (images_.empty()) {
      model_trained_ = false;
      RCLCPP_WARN(get_logger(), "No images found – model NOT trained");
      return false;
    }

    recognizer_->train(images_, labels_);
    recognizer_->save(model_path_);
    model_trained_ = true;

    last_label_ = -1;
    stable_count_ = 0;

    RCLCPP_INFO(get_logger(),
      "LBPH retrained & saved (%zu samples, %zu identities) -> %s",
      images_.size(), label_map_.size(), model_path_.c_str());

    return true;
  }

  /* ================= SERVICES ================= */

  void startEnrollCallback(
    const std::shared_ptr<face_verification_msgs::srv::StartEnroll::Request> req,
    std::shared_ptr<face_verification_msgs::srv::StartEnroll::Response> res)
  {
    enroll_mode_ = true;
    enroll_name_ = req->name;
    enroll_role_ = req->role;
    enroll_count_ = 0;

    fs::create_directories(dataset_path_ + "/" + enroll_role_ + "_" + enroll_name_);

    RCLCPP_INFO(get_logger(), "START ENROLL: %s (%s)",
                enroll_name_.c_str(), enroll_role_.c_str());

    res->success = true;
    res->message = "Enrollment started";
  }

  void stopEnrollCallback(
    const std::shared_ptr<face_verification_msgs::srv::StopEnroll::Request>,
    std::shared_ptr<face_verification_msgs::srv::StopEnroll::Response> res)
  {
    enroll_mode_ = false;

    RCLCPP_INFO(get_logger(), "STOP ENROLL → Retraining + Saving model");

    const bool ok = retrainAndSave();

    res->success = ok;
    res->message = ok ? "Enrollment stopped, model retrained & saved"
                      : "No images found, model NOT trained";
  }

  /* ================= IMAGE CALLBACK ================= */

  void faceCallback(const sensor_msgs::msg::Image::SharedPtr msg)
  {
    cv::Mat face;
    try {
      face = cv_bridge::toCvCopy(msg, "bgr8")->image;
    } catch (...) {
      return;
    }

    if (face.empty()) return;

    cv::cvtColor(face, face, cv::COLOR_BGR2GRAY);
    cv::resize(face, face, cv::Size(160,160));

    // ---------- ENROLL ----------
    if (enroll_mode_) {
      std::string path =
        dataset_path_ + "/" + enroll_role_ + "_" + enroll_name_ + "/" +
        std::to_string(enroll_count_) + ".png";

      cv::imwrite(path, face);
      enroll_count_++;

      if (enroll_count_ >= enroll_required_) {
        enroll_mode_ = false;
        RCLCPP_INFO(get_logger(), "Enrollment finished (auto-stop) -> Retraining now...");
        retrainAndSave(); // ✅ saves model automatically
      }
      return;
    }

    // ---------- RECOGNITION ----------
    if (!model_trained_) return;

    int predicted_label = -1;
    double confidence = 0.0;

    try {
      recognizer_->predict(face, predicted_label, confidence);
    } catch (...) {
      return;
    }

    // Map label -> identity string
    std::string identity = "UNKNOWN";
    if (label_map_.count(predicted_label))
      identity = label_map_[predicted_label]; // ex: "admin_Florin"

    // Threshold accept (raw)
    const bool accept_raw = (confidence < recognition_threshold_);

    // -------- Stabilization --------
    // Only stabilize if raw accept is true and identity exists
    bool stable_ok = false;

    if (accept_raw && identity != "UNKNOWN") {
      if (predicted_label == last_label_) {
        stable_count_++;
      } else {
        last_label_ = predicted_label;
        stable_count_ = 1;
      }

      stable_ok = (stable_count_ >= stable_required_);
    } else {
      // reset if not confident
      last_label_ = -1;
      stable_count_ = 0;
      stable_ok = false;
    }

    // Parse identity => role + name (only if stable_ok)
    std::string role = "NONE";
    std::string person = "UNKNOWN";

    if (stable_ok) {
      auto pos = identity.find('_');
      if (pos != std::string::npos) {
        role = identity.substr(0, pos);
        person = identity.substr(pos + 1);
      } else {
        role = "user";
        person = identity;
      }
    }

    face_verification_msgs::msg::RecognitionResult result;
    result.name = stable_ok ? person : "UNKNOWN";
    result.role = stable_ok ? role : "NONE";
    result.confidence = static_cast<float>(confidence); // keep raw confidence for debugging
    result.authorized = stable_ok;

    // -------- DECLANȘARE ACCES --------
    if (stable_ok && person != "UNKNOWN") {
      auto current_time = this->now();
      // Previne spam-ul către Arduino (trimite o dată la 5 secunde)
      if (person != last_sent_name_ || (current_time - last_sent_time_).seconds() > 5.0) {
        std_msgs::msg::String door_msg;
        door_msg.data = person; 
        door_pub_->publish(door_msg);
        
        last_sent_name_ = person;
        last_sent_time_ = current_time;
        RCLCPP_INFO(get_logger(), "Acces acordat. Comanda trimisă către LCD pentru: %s", person.c_str());
      }
    }

    result_pub_->publish(result);
  }

  /* ================= MEMBERS ================= */

  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr face_sub_;
  rclcpp::Publisher<face_verification_msgs::msg::RecognitionResult>::SharedPtr result_pub_;

  rclcpp::Service<face_verification_msgs::srv::StartEnroll>::SharedPtr start_enroll_srv_;
  rclcpp::Service<face_verification_msgs::srv::StopEnroll>::SharedPtr stop_enroll_srv_;

  cv::Ptr<cv::face::LBPHFaceRecognizer> recognizer_;

  std::vector<cv::Mat> images_;
  std::vector<int> labels_;
  std::map<int, std::string> label_map_;

  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr door_pub_;
std::string last_sent_name_ = "";
rclcpp::Time last_sent_time_{0, 0, RCL_ROS_TIME};

  std::string dataset_path_;
  std::string model_path_;
  int next_label_{0};

  bool model_trained_{false};

  double recognition_threshold_{70.0};
  int last_label_{-1};
  int stable_count_{0};
  int stable_required_{3};    // ✅ now configurable

  bool enroll_mode_{false};
  std::string enroll_name_;
  std::string enroll_role_;
  int enroll_count_{0};
  int enroll_required_{20};   // configurable
};

int main(int argc, char** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<FaceRecognitionNode>());
  rclcpp::shutdown();
  return 0;
}
