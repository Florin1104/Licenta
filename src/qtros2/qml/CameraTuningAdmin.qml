import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12

Item {
    id: root
    readonly property var stack: StackView.view

    Rectangle {
        anchors.fill: parent
        color: "#0b1220"
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        // =========================
        // HEADER
        // =========================
        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Label {
                text: "Camera tuning (Admin)"
                color: "white"
                font.pixelSize: 26
                font.bold: true
            }

            Item { Layout.fillWidth: true }

            Button {
                text: "Back"
                onClicked: {
                    console.log("[CameraTuning] Back clicked, stack =", root.stack)
                    if (root.stack) root.stack.pop()
                }
            }
        }

        // =========================
        // ADMIN STATUS BAR
        // =========================
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 56
            radius: 12
            color: "#0f172a"
            border.color: "#1f2a44"
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 10

                Label {
                    text: "ADMIN: " + (rosBridge.adminUnlocked ? "Unlocked ✅" : "Locked ❌")
                    color: "white"
                    font.bold: true
                }

                Item { Layout.fillWidth: true }

                Label {
                    text: "Camera parameters (UI only for now)"
                    color: "#94a3b8"
                    font.pixelSize: 12
                }
            }
        }

        // =========================
        // SPLIT VIEW: KINECT / CAMERA 2
        // =========================
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12

            // ==================================================
            // KINECT SETTINGS
            // ==================================================
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 14
                color: "#0f172a"
                border.color: "#1f2a44"
                border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 10

                    Label {
                        text: "Kinect – camera curentă"
                        color: "white"
                        font.pixelSize: 18
                        font.bold: true
                    }

                    Label {
                        text: "Reglaje pentru kinect_camera_node / viewer.\n(Le legăm la ROS params sau restart launch ulterior.)"
                        color: "#cbd5e1"
                        font.pixelSize: 13
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: "#1f2a44" }

                    // device index
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Label {
                            text: "device_index"
                            color: "#cbd5e1"
                            Layout.preferredWidth: 160
                        }

                        SpinBox {
                            id: kinectDevice
                            from: 0
                            to: 10
                            value: 0
                            editable: true
                            Layout.fillWidth: true
                        }
                    }

                    // depth required
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Label {
                            text: "depth_required"
                            color: "#cbd5e1"
                            Layout.preferredWidth: 160
                        }

                        Switch {
                            id: kinectDepthRequired
                            checked: true
                        }

                        Item { Layout.fillWidth: true }
                    }

                    // depth threshold
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Label {
                            text: "depth_threshold"
                            color: "#cbd5e1"
                            Layout.preferredWidth: 160
                        }

                        Slider {
                            id: kinectDepthThreshold
                            from: 50
                            to: 1000
                            value: 200
                            stepSize: 10
                            Layout.fillWidth: true
                        }

                        Label {
                            text: Math.round(kinectDepthThreshold.value).toString()
                            color: "white"
                            width: 60
                        }
                    }

                    // min face size
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Label {
                            text: "min_face_size"
                            color: "#cbd5e1"
                            Layout.preferredWidth: 160
                        }

                        Slider {
                            id: kinectMinFace
                            from: 40
                            to: 200
                            value: 80
                            stepSize: 5
                            Layout.fillWidth: true
                        }

                        Label {
                            text: Math.round(kinectMinFace.value).toString()
                            color: "white"
                            width: 60
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Button {
                            text: "Apply (coming soon)"
                            enabled: false
                        }

                        Button {
                            text: "Reset"
                            onClicked: {
                                kinectDevice.value = 0
                                kinectDepthRequired.checked = true
                                kinectDepthThreshold.value = 200
                                kinectMinFace.value = 80
                            }
                        }

                        Item { Layout.fillWidth: true }
                    }
                }
            }

            // ==================================================
            // CAMERA 2 (VIITOARE)
            // ==================================================
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 14
                color: "#0f172a"
                border.color: "#1f2a44"
                border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 10

                    Label {
                        text: "Camera 2 – viitoare"
                        color: "white"
                        font.pixelSize: 18
                        font.bold: true
                    }

                    Label {
                        text: "Placeholder pentru webcam / IP camera / RealSense."
                        color: "#cbd5e1"
                        font.pixelSize: 13
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: "#1f2a44" }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Label {
                            text: "source_type"
                            color: "#cbd5e1"
                            Layout.preferredWidth: 160
                        }

                        ComboBox {
                            id: cam2Type
                            Layout.fillWidth: true
                            model: ["webcam", "ip_camera", "realsense", "other"]
                            currentIndex: 0
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Label {
                            text: "device / url"
                            color: "#cbd5e1"
                            Layout.preferredWidth: 160
                        }

                        TextField {
                            id: cam2Source
                            Layout.fillWidth: true
                            placeholderText: "/dev/video0 sau rtsp://..."
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Label {
                            text: "width"
                            color: "#cbd5e1"
                            Layout.preferredWidth: 160
                        }

                        SpinBox {
                            id: cam2Width
                            from: 160
                            to: 3840
                            value: 640
                            editable: true
                            Layout.fillWidth: true
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Label {
                            text: "height"
                            color: "#cbd5e1"
                            Layout.preferredWidth: 160
                        }

                        SpinBox {
                            id: cam2Height
                            from: 120
                            to: 2160
                            value: 480
                            editable: true
                            Layout.fillWidth: true
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Label {
                            text: "fps"
                            color: "#cbd5e1"
                            Layout.preferredWidth: 160
                        }

                        Slider {
                            id: cam2Fps
                            from: 1
                            to: 60
                            value: 30
                            stepSize: 1
                            Layout.fillWidth: true
                        }

                        Label {
                            text: Math.round(cam2Fps.value).toString()
                            color: "white"
                            width: 60
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Button {
                            text: "Apply (coming soon)"
                            enabled: false
                        }

                        Button {
                            text: "Reset"
                            onClicked: {
                                cam2Type.currentIndex = 0
                                cam2Source.text = ""
                                cam2Width.value = 640
                                cam2Height.value = 480
                                cam2Fps.value = 30
                            }
                        }

                        Item { Layout.fillWidth: true }
                    }
                }
            }
        }
    }

    Component.onCompleted: {
        console.log("[CameraTuningAdmin] Loaded. stack =", root.stack)
    }
}
