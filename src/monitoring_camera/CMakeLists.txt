cmake_minimum_required(VERSION 3.8)
project(monitoring_camera)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(image_transport REQUIRED)
find_package(cv_bridge REQUIRED)
find_package(OpenCV REQUIRED)

add_executable(monitoring_camera_node src/monitoring_camera_node.cpp)

ament_target_dependencies(monitoring_camera_node
  rclcpp
  sensor_msgs
  image_transport
  cv_bridge
)

target_link_libraries(monitoring_camera_node
  ${OpenCV_LIBS}
)

install(TARGETS
  monitoring_camera_node
  DESTINATION lib/${PROJECT_NAME}
)

ament_package()
