// kinect_camera_node.cpp
//
// ROS 2 node that publishes Kinect v1 RGB + Depth using libfreenect.
// Improvements vs. initial version:
//  - Thread-safe frame handling (mutex)
//  - Dedicated freenect event thread (prevents timer/spin blocking)
//  - SensorData QoS (best-effort, small queue) suitable for cameras
//  - Basic disconnect/error handling (logs + stops publishing loop)
//  - Cleaner shutdown sequence
//
// Topics:
//  - /kinect/rgb/image_raw   (sensor_msgs/Image, encoding rgb8)
//  - /kinect/depth/image_raw (sensor_msgs/Image, encoding 16UC1)

#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>
#include <std_msgs/msg/header.hpp>

#include <cv_bridge/cv_bridge.hpp>
#include <image_transport/image_transport.hpp>

#include <libfreenect/libfreenect.h>
#include <opencv2/opencv.hpp>

#include <atomic>
#include <chrono>
#include <cstring>
#include <mutex>
#include <thread>

class KinectCameraNode : public rclcpp::Node
{
public:
  KinectCameraNode()
  : Node("kinect_camera_node")
  {
    // ---- QoS for sensor streams (camera) ----
    // SensorDataQoS => best effort + small history; ideal for high-rate video.
    qos_ = rclcpp::SensorDataQoS();

    // image_transport publisher that uses the node QoS profile
    // create_publisher has overloads that accept rmw_qos_profile_t in many distros;
    // if yours doesn't, see NOTE below and switch to the fallback.
    rgb_pub_ = image_transport::create_publisher(
      this,
      "/kinect/rgb/image_raw",
      qos_.get_rmw_qos_profile()
    );
    depth_pub_ = image_transport::create_publisher(
      this,
      "/kinect/depth/image_raw",
      qos_.get_rmw_qos_profile()
    );

    // ---- Init libfreenect ----
    if (freenect_init(&ctx_, nullptr) < 0) {
      RCLCPP_FATAL(get_logger(), "freenect_init failed");
      throw std::runtime_error("freenect_init failed");
    }

    // Optional: reduce libfreenect log noise (FREENECT_LOG_INFO / WARNING / ERROR)
    freenect_set_log_level(ctx_, FREENECT_LOG_WARNING);

    if (freenect_open_device(ctx_, &dev_, 0) < 0) {
      RCLCPP_FATAL(get_logger(), "Cannot open Kinect device (index 0)");
      freenect_shutdown(ctx_);
      ctx_ = nullptr;
      throw std::runtime_error("freenect_open_device failed");
    }

    // ---- Configure RGB ----
    freenect_set_video_mode(
      dev_,
      freenect_find_video_mode(FREENECT_RESOLUTION_MEDIUM, FREENECT_VIDEO_RGB)
    );
    freenect_set_video_callback(dev_, &KinectCameraNode::rgbCallback);

    // ---- Configure Depth ----
    freenect_set_depth_mode(
      dev_,
      freenect_find_depth_mode(FREENECT_RESOLUTION_MEDIUM, FREENECT_DEPTH_MM)
    );
    freenect_set_depth_callback(dev_, &KinectCameraNode::depthCallback);

    // Set user pointer so static callbacks can reach this instance
    freenect_set_user(dev_, this);

    // Pre-allocate frames (avoid allocations in callback)
    rgb_frame_   = cv::Mat(480, 640, CV_8UC3);
    depth_frame_ = cv::Mat(480, 640, CV_16UC1);

    // Start streams
    if (freenect_start_video(dev_) < 0) {
      RCLCPP_FATAL(get_logger(), "Failed to start Kinect video stream");
      cleanupFreenect();
      throw std::runtime_error("freenect_start_video failed");
    }
    if (freenect_start_depth(dev_) < 0) {
      RCLCPP_FATAL(get_logger(), "Failed to start Kinect depth stream");
      cleanupFreenect();
      throw std::runtime_error("freenect_start_depth failed");
    }

    running_.store(true);

    // Dedicated thread for freenect event processing:
    // This prevents blocking the ROS executor and makes behavior more stable in VMs.
    freenect_thread_ = std::thread(&KinectCameraNode::freenectLoop, this);

    // Optional watchdog: logs if no frames are received for a while
    last_rgb_time_ = now();
    last_depth_time_ = now();
    watchdog_timer_ = create_wall_timer(
      std::chrono::seconds(2),
      std::bind(&KinectCameraNode::watchdog, this)
    );

    RCLCPP_INFO(get_logger(), "Kinect camera node started (RGB + DEPTH)");
  }

  ~KinectCameraNode() override
  {
    // Stop loop
    running_.store(false);

    // Join thread safely
    if (freenect_thread_.joinable()) {
      freenect_thread_.join();
    }

    // Stop streams and close device/context
    cleanupFreenect();
  }

private:
  // --------------------------
  // Static callbacks (libfreenect)
  // --------------------------

  static void rgbCallback(freenect_device* dev, void* rgb, uint32_t /*timestamp*/)
  {
    auto* self = static_cast<KinectCameraNode*>(freenect_get_user(dev));
    if (!self || !self->running_.load()) return;

    // Copy into pre-allocated cv::Mat with mutex protection
    {
      std::lock_guard<std::mutex> lock(self->rgb_mutex_);
      std::memcpy(self->rgb_frame_.data, rgb, 640 * 480 * 3);
    }

    // Create message referencing the cv::Mat (cv_bridge will copy into ROS msg)
    // Note: we keep the mutex scope small; cv_bridge uses the Mat data immediately.
    sensor_msgs::msg::Image::SharedPtr msg;
    {
      std::lock_guard<std::mutex> lock(self->rgb_mutex_);
      msg = cv_bridge::CvImage(
        std_msgs::msg::Header(),
        "rgb8",
        self->rgb_frame_
      ).toImageMsg();
    }

    msg->header.stamp = self->now();
    msg->header.frame_id = "kinect_rgb_optical_frame";

    self->rgb_pub_.publish(msg);
    self->last_rgb_time_ = self->now();
  }

  static void depthCallback(freenect_device* dev, void* depth, uint32_t /*timestamp*/)
  {
    auto* self = static_cast<KinectCameraNode*>(freenect_get_user(dev));
    if (!self || !self->running_.load()) return;

    {
      std::lock_guard<std::mutex> lock(self->depth_mutex_);
      std::memcpy(self->depth_frame_.data, depth, 640 * 480 * sizeof(uint16_t));
    }

    sensor_msgs::msg::Image::SharedPtr msg;
    {
      std::lock_guard<std::mutex> lock(self->depth_mutex_);
      msg = cv_bridge::CvImage(
        std_msgs::msg::Header(),
        "16UC1",
        self->depth_frame_
      ).toImageMsg();
    }

    msg->header.stamp = self->now();
    msg->header.frame_id = "kinect_depth_optical_frame";

    self->depth_pub_.publish(msg);
    self->last_depth_time_ = self->now();
  }

  // --------------------------
  // Freenect processing loop
  // --------------------------
  void freenectLoop()
  {
    // Process freenect events until stopped. On device disconnect,
    // freenect_process_events can return < 0.
    while (rclcpp::ok() && running_.load()) {
      int rc = freenect_process_events(ctx_);
      if (rc < 0) {
        RCLCPP_ERROR(get_logger(),
                     "freenect_process_events returned %d (device might be disconnected). Stopping loop.",
                     rc);
        running_.store(false);
        break;
      }
      // Small sleep can reduce CPU usage in VMs without affecting FPS too much.
      // If you want maximum FPS, you can remove or lower this.
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
  }

  // --------------------------
  // Watchdog (optional)
  // --------------------------
  void watchdog()
  {
    if (!running_.load()) {
      RCLCPP_WARN_THROTTLE(get_logger(), *get_clock(), 5000,
                           "Kinect loop is stopped (running_=false).");
      return;
    }

    auto t = now();
    auto rgb_dt = (t - last_rgb_time_).seconds();
    auto depth_dt = (t - last_depth_time_).seconds();

    if (rgb_dt > 2.0) {
      RCLCPP_WARN(get_logger(), "No RGB frames received for %.1f seconds", rgb_dt);
    }
    if (depth_dt > 2.0) {
      RCLCPP_WARN(get_logger(), "No DEPTH frames received for %.1f seconds", depth_dt);
    }
  }

  // --------------------------
  // Cleanup helper
  // --------------------------
  void cleanupFreenect()
  {
    // Guard: some resources might already be null if init failed midway
    if (dev_) {
      // Best effort stop streams (ignore errors)
      freenect_stop_video(dev_);
      freenect_stop_depth(dev_);
      freenect_close_device(dev_);
      dev_ = nullptr;
    }
    if (ctx_) {
      freenect_shutdown(ctx_);
      ctx_ = nullptr;
    }
  }

private:
  // Publishers
  image_transport::Publisher rgb_pub_;
  image_transport::Publisher depth_pub_;
  rclcpp::SensorDataQoS qos_;

  // Optional timer
  rclcpp::TimerBase::SharedPtr watchdog_timer_;

  // Freenect handles
  freenect_context* ctx_{nullptr};
  freenect_device*  dev_{nullptr};

  // Frames + synchronization
  cv::Mat rgb_frame_;
  cv::Mat depth_frame_;
  std::mutex rgb_mutex_;
  std::mutex depth_mutex_;

  // Threading / state
  std::thread freenect_thread_;
  std::atomic<bool> running_{false};

  // Watchdog timestamps
  rclcpp::Time last_rgb_time_{0, 0, RCL_ROS_TIME};
  rclcpp::Time last_depth_time_{0, 0, RCL_ROS_TIME};

  // NOTE (QoS fallback):
  // If your ROS 2 distro/image_transport version does NOT provide the overload
  // image_transport::create_publisher(node, topic, rmw_qos_profile),
  // then replace the publisher creation with:
  //
  //   image_transport::ImageTransport it(this->shared_from_this());
  //   rgb_pub_ = it.advertise("/kinect/rgb/image_raw", 1);
  //   depth_pub_ = it.advertise("/kinect/depth/image_raw", 1);
  //
  // and set QoS later by subscribing with SensorDataQoS in the viewer/recognition nodes.
};

int main(int argc, char** argv)
{
  rclcpp::init(argc, argv);
  try {
    auto node = std::make_shared<KinectCameraNode>();
    rclcpp::spin(node);
  } catch (const std::exception& e) {
    // If constructor throws, print error and exit cleanly
    std::cerr << "Failed to start KinectCameraNode: " << e.what() << std::endl;
  }
  rclcpp::shutdown();
  return 0;
}
