import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12

Item {
    id: root
    readonly property var stack: StackView.view

    Rectangle { anchors.fill: parent; color: "#0b1220" }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Label {
                text: "Camere"
                color: "white"
                font.pixelSize: 26
                font.bold: true
            }

            Item { Layout.fillWidth: true }

            Button {
                text: "Back"
                onClicked: if (root.stack) root.stack.pop()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12

            // Camera 1 - Kinect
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

                    Label { text: "Camera 1: Kinect (curent)"; color: "white"; font.pixelSize: 18; font.bold: true }

                    Label {
                        text: "RGB: /kinect/rgb/image_raw"
                        color: "#cbd5e1"
                        font.pixelSize: 13
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: 12
                        color: "#111827"
                        border.color: "#1f2a44"
                        border.width: 1
                        clip: true

                        Image {
                            anchors.fill: parent
                            fillMode: Image.PreserveAspectFit
                            cache: false
                            source: "image://ros/kinect_rgb?c=" + rosBridge.frameCounter
                        }

                        Label {
                            anchors.bottom: parent.bottom
                            anchors.left: parent.left
                            anchors.margins: 8
                            text: rosBridge.rosOk ? "ROS OK" : "ROS OFF"
                            color: "#cbd5e1"
                            font.pixelSize: 12
                        }
                    }
                }
            }

            // Camera 2 - Monitoring
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 14
                color: "#0f172a"
                border.color: "#1f2a44"
                border.width: 1

                ColumnLayout {
                    id: cam2
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 10

                    // ✅ MAX refresh (~60 FPS)
                    property int monTick: 0
                    Timer {
                        interval: 16            // ~60 FPS
                        running: rosBridge.monitoringRunning
                        repeat: true
                        onTriggered: cam2.monTick++
                    }

                    Label { text: "Camera 2: Monitoring (webcam)"; color: "white"; font.pixelSize: 18; font.bold: true }

                    Label {
                        text: "RGB: /monitor/rgb/image_raw"
                        color: "#cbd5e1"
                        font.pixelSize: 13
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Button {
                            text: rosBridge.monitoringRunning ? "Stop" : "Start"
                            onClicked: {
                                if (rosBridge.monitoringRunning) rosBridge.stopMonitoringCamera()
                                else rosBridge.startMonitoringCamera(2)   // MY8077 = /dev/video2
                            }
                        }

                        Label {
                            text: rosBridge.monitoringRunning ? "RUNNING" : "STOPPED"
                            color: "#cbd5e1"
                            font.pixelSize: 12
                            verticalAlignment: Text.AlignVCenter
                        }

                        Item { Layout.fillWidth: true }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: 12
                        color: "#111827"
                        border.color: "#1f2a44"
                        border.width: 1
                        clip: true

                        Image {
                            anchors.fill: parent
                            fillMode: Image.PreserveAspectFit
                            cache: false

                            sourceSize.width: 640
                            sourceSize.height: 480

                            source: "image://ros/monitor_rgb?c=" + cam2.monTick
                        }

                        Label {
                            anchors.bottom: parent.bottom
                            anchors.left: parent.left
                            anchors.margins: 8
                            text: rosBridge.rosOk ? "ROS OK" : "ROS OFF"
                            color: "#cbd5e1"
                            font.pixelSize: 12
                        }
                    }
                }
            }
        }
    }
}