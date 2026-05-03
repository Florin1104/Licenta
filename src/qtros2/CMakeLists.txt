cmake_minimum_required(VERSION 3.8)
project(qtros2)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# --- ROS2 ---
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)
find_package(std_srvs REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(cv_bridge REQUIRED)
find_package(OpenCV REQUIRED)
find_package(face_verification_msgs REQUIRED)

# --- Qt5 ---
find_package(Qt5 REQUIRED COMPONENTS Core Gui Qml Quick Widgets Charts)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

add_executable(qtros2_app
  src/main.cpp
  src/ros_bridge.cpp
  qml/qml.qrc
)

target_include_directories(qtros2_app PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/src
)

ament_target_dependencies(qtros2_app
  rclcpp
  std_msgs
  std_srvs
  sensor_msgs
  cv_bridge
  face_verification_msgs
)

target_link_libraries(qtros2_app
  Qt5::Core
  Qt5::Gui
  Qt5::Qml
  Qt5::Quick
  Qt5::Widgets
  Qt5::Charts
  ${OpenCV_LIBS}
)

install(TARGETS qtros2_app
  DESTINATION lib/${PROJECT_NAME}
)

ament_package()