cmake_minimum_required(VERSION 3.8)
project(camera_acces)

set(CMAKE_CXX_STANDARD 17)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(cv_bridge REQUIRED)
find_package(image_transport REQUIRED)
find_package(OpenCV REQUIRED)
find_package(face_verification_msgs REQUIRED)
find_package(std_msgs REQUIRED)
find_package(diagnostic_msgs REQUIRED)



# ========================
# Kinect camera node
# ========================
add_executable(kinect_camera_node
  src/kinect_camera_node.cpp
)

ament_target_dependencies(kinect_camera_node
  rclcpp sensor_msgs cv_bridge image_transport
)

target_link_libraries(kinect_camera_node
  ${OpenCV_LIBS} freenect
)

# ========================
# Kinect viewer
# ========================
add_executable(kinect_camera_viewer
  src/kinect_camera_viewer.cpp
)

ament_target_dependencies(kinect_camera_viewer
  rclcpp sensor_msgs cv_bridge image_transport face_verification_msgs diagnostic_msgs
)

target_link_libraries(kinect_camera_viewer
  ${OpenCV_LIBS}
)

# ========================
# Face recognition  ⚠️ DOAR ASTA
# ========================
add_executable(face_recognition_node
  src/face_recognition_node.cpp
)

ament_target_dependencies(face_recognition_node
  rclcpp sensor_msgs cv_bridge face_verification_msgs
)

target_link_libraries(face_recognition_node
  ${OpenCV_LIBS}
)

install(TARGETS
  kinect_camera_node
  kinect_camera_viewer
  face_recognition_node
  DESTINATION lib/${PROJECT_NAME}
)


install(DIRECTORY launch
  DESTINATION share/${PROJECT_NAME}
)
install(DIRECTORY include/
  DESTINATION include/
)




ament_package()
