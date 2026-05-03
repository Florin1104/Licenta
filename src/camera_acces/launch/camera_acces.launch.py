from launch import LaunchDescription
from launch_ros.actions import Node


def generate_launch_description():

    kinect_camera_node = Node(
        package="camera_acces",
        executable="kinect_camera_node",
        name="kinect_camera_node",
        output="screen",
        parameters=[
            {
                "rgb_frame_id": "kinect_rgb_optical_frame",
                "depth_frame_id": "kinect_depth_optical_frame",
                "device_index": 0
            }
        ],
    )

    kinect_camera_viewer = Node(
        package="camera_acces",
        executable="kinect_camera_viewer",
        name="kinect_camera_viewer",
        output="screen",
        parameters=[
            {
                "viewer_fps": 30,
                "depth_range_threshold": 200.0,
                "result_timeout_sec": 1.0,

                # (îți las și ce aveai înainte, dar nu sunt folosite în codul viewer actual)
                "depth_required": True,
                "depth_threshold": 400.0
            }
        ],
    )

    face_recognition_node = Node(
        package="camera_acces",
        executable="face_recognition_node",
        name="face_recognition_node",
        output="screen",
        parameters=[{
            "dataset_path": "/home/florin/ros2_ws/dataset",
            "model_path": "/home/florin/ros2_ws/models/face_lbph.yml",
            "recognition_threshold": 70.0,
            "enroll_required": 20,
            "stable_required": 3
        }],
    )

    return LaunchDescription([
        kinect_camera_node,
        kinect_camera_viewer,
        face_recognition_node,
    ])
