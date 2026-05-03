import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12

Item {
    id: root
    readonly property var stack: StackView.view

    // Fundal
    Rectangle { anchors.fill: parent; color: "#0b1220" }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        // =========================
        // HEADER
        // =========================
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Label {
                text: "Control Panel"
                color: "white"
                font.pixelSize: 26
                font.bold: true
            }

            Item { Layout.fillWidth: true }

            Button {
                text: "Admin"
                onClicked: if (root.stack) root.stack.push("qrc:/qml/AdminLogin.qml")
            }

            Button {
                text: "Camere"
                onClicked: if (root.stack) root.stack.push("qrc:/qml/CamerasPage.qml")
            }
        }

        // ==================================================
        // TOP CARD: RECOGNITION & MONITORING
        // ==================================================
        Rectangle {
            Layout.fillWidth: true
            radius: 14
            color: "#0f172a"
            border.color: "#1f2a44"
            border.width: 1
            Layout.preferredHeight: 180

            RowLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 24

                // --- PANOU STÂNGA: RECOGNITION ---
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Recognition"; color: "white"; font.pixelSize: 18; font.bold: true }
                        Item { Layout.fillWidth: true }
                        
                        RowLayout {
                            spacing: 5
                            visible: !!rosBridge.launchRunning
                            Rectangle { width: 8; height: 8; radius: 4; color: "#22c55e" }
                            Label { text: "LIVE 👤"; color: "#22c55e"; font.pixelSize: 12; font.bold: true }
                        }
                        Label { 
                            text: "OFFLINE"; color: "#64748b"; font.pixelSize: 12; font.bold: true
                            visible: !rosBridge.launchRunning 
                        }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: "#1f2a44" }

                    GridLayout {
                        columns: 2; rowSpacing: 2
                        Label { text: "User:"; color: "#94a3b8"; font.pixelSize: 13 }
                        Label { text: rosBridge.name || "-"; color: "white"; font.bold: true; font.pixelSize: 13 }
                        Label { text: "Auth:"; color: "#94a3b8"; font.pixelSize: 13 }
                        Label { 
                            text: rosBridge.authorized ? "YES" : "NO"
                            color: rosBridge.authorized ? "#22c55e" : "#ef4444"
                            font.pixelSize: 13; font.bold: true 
                        }
                    }

                    Item { Layout.fillHeight: true }

                    RowLayout {
                        spacing: 8
                        Button {
                            text: "Start"
                            Layout.fillWidth: true
                            enabled: !rosBridge.launchRunning
                            onClicked: rosBridge.startLaunch()
                        }
                        Button {
                            text: "Stop"
                            Layout.fillWidth: true
                            enabled: rosBridge.launchRunning
                            onClicked: rosBridge.stopLaunch()
                        }
                    }
                }

                Rectangle { Layout.fillHeight: true; width: 1; color: "#1f2a44" }

                // --- PANOU DREAPTĂ: MONITORING ---
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Monitoring"; color: "white"; font.pixelSize: 18; font.bold: true }
                        Item { Layout.fillWidth: true }

                        RowLayout {
                            spacing: 5
                            visible: !!rosBridge.monitoringRunning
                            Rectangle { width: 8; height: 8; radius: 4; color: "#38bdf8" }
                            Label { text: "LIVE 👁️"; color: "#38bdf8"; font.pixelSize: 12; font.bold: true }
                        }
                        Label { 
                            text: "STANDBY"; color: "#64748b"; font.pixelSize: 12; font.bold: true
                            visible: !rosBridge.monitoringRunning 
                        }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: "#1f2a44" }

                    GridLayout {
                        columns: 2; rowSpacing: 2
                        Label { text: "Status:"; color: "#94a3b8"; font.pixelSize: 13 }
                        Label { text: rosBridge.monitoringRunning ? "Active" : "Ready"; color: "white"; font.pixelSize: 13 }
                        Label { text: "Motion:"; color: "#94a3b8"; font.pixelSize: 13 }
                        Label { text: "Armed"; color: "#38bdf8"; font.pixelSize: 13; visible: !!rosBridge.monitoringRunning }
                        Label { text: "None"; color: "#64748b"; font.pixelSize: 13; visible: !rosBridge.monitoringRunning }
                    }

                    Item { Layout.fillHeight: true }

                    RowLayout {
                        spacing: 8
                        Button {
                            text: "Start"
                            Layout.fillWidth: true
                            enabled: !rosBridge.monitoringRunning
                            onClicked: rosBridge.startMonitoringCamera() 
                        }
                        Button {
                            text: "Stop"
                            Layout.fillWidth: true
                            enabled: rosBridge.monitoringRunning
                            onClicked: rosBridge.stopMonitoringCamera()
                        }
                    }
                }
            }
        }

        // ==================================================
        // BOTTOM SPLIT: RECENT ACTIVITY (LEFT) & SENSORS (RIGHT)
        // ==================================================
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12

            // --- PANOU STÂNGA JOS: RECENT ACTIVITY ---
            Rectangle {
                Layout.fillHeight: true
                Layout.preferredWidth: parent.width * 0.4
                radius: 14
                color: "#0f172a"
                border.color: "#1f2a44"
                border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 10

                    Label { text: "Recent activity"; color: "white"; font.pixelSize: 18; font.bold: true }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        model: rosBridge.recent
                        clip: true
                        spacing: 6
                        delegate: Rectangle {
                            width: ListView.view.width; height: 40; radius: 8
                            color: "#111827"; border.color: "#1f2a44"
                            Label {
                                anchors.verticalCenter: parent.verticalCenter; anchors.left: parent.left; anchors.leftMargin: 12
                                text: modelData || ""; color: "#cbd5e1"; font.pixelSize: 13
                            }
                        }
                    }
                }
            }

            // --- PANOU DREAPTA JOS: GRID SENSORI 2x2 ---
            GridLayout {
                Layout.fillHeight: true
                Layout.fillWidth: true
                Layout.preferredHeight: 300 // Optimizare pentru Recursive Rearrange
                columns: 2
                rowSpacing: 12
                columnSpacing: 12

                // Senzor 1: Temperatura
                Rectangle {
                    Layout.fillWidth: true; Layout.fillHeight: true
                    radius: 14; color: "#0f172a"; border.color: "#1f2a44"; border.width: 1
                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: 14
                        RowLayout {
                            Label { text: "Temperatură"; color: "#94a3b8"; font.pixelSize: 14; font.bold: true }
                            Item { Layout.fillWidth: true }
                            Rectangle { width: 8; height: 8; radius: 4; color: (rosBridge.temperature || 0) > 0 ? "#22c55e" : "#ef4444" }
                        }
                        Item { Layout.fillHeight: true }
                        Label {
                            text: (rosBridge.temperature || 0) > 0 ? rosBridge.temperature.toFixed(1) + "°C" : "--.-°C"
                            color: (rosBridge.temperature || 0) > 30 ? "#ef4444" : "#38bdf8"
                            font.pixelSize: 32; font.bold: true
                            Layout.alignment: Qt.AlignHCenter
                        }
                        Item { Layout.fillHeight: true }
                    }
                }

                // Senzor 2: Umiditate
                Rectangle {
                    Layout.fillWidth: true; Layout.fillHeight: true
                    radius: 14; color: "#0f172a"; border.color: "#1f2a44"; border.width: 1
                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: 14
                        RowLayout {
                            Label { text: "Umiditate"; color: "#94a3b8"; font.pixelSize: 14; font.bold: true }
                            Item { Layout.fillWidth: true }
                            Rectangle { width: 8; height: 8; radius: 4; color: (rosBridge.humidity || 0) > 0 ? "#22c55e" : "#ef4444" }
                        }
                        Item { Layout.fillHeight: true }
                        Label { 
                            text: (rosBridge.humidity || 0) > 0 ? rosBridge.humidity.toFixed(1) + " %" : "--.- %"
                            color: "#38bdf8"
                            font.pixelSize: 32; font.bold: true; Layout.alignment: Qt.AlignHCenter 
                        }
                        Item { Layout.fillHeight: true }
                    }
                }

                // Senzor 3: Gaz
                Rectangle {
                    Layout.fillWidth: true; Layout.fillHeight: true
                    radius: 14; color: "#0f172a"; border.color: "#1f2a44"; border.width: 1
                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: 14
                        RowLayout {
                            Label { text: "Gaz (MQ2)"; color: "#94a3b8"; font.pixelSize: 14; font.bold: true }
                            Item { Layout.fillWidth: true }
                            Rectangle { width: 8; height: 8; radius: 4; color: (rosBridge.gas || 0) > 0 ? "#22c55e" : "#ef4444" }
                        }
                        Item { Layout.fillHeight: true }
                        Label { 
                            text: (rosBridge.gas || 0) > 0 ? rosBridge.gas + " ppm" : "-- ppm"
                            color: (rosBridge.gas || 0) > 300 ? "#ef4444" : "#38bdf8"
                            font.pixelSize: 32; font.bold: true; Layout.alignment: Qt.AlignHCenter 
                        }
                        Item { Layout.fillHeight: true }
                    }
                }

                // Senzor 4: Apă
                Rectangle {
                    Layout.fillWidth: true; Layout.fillHeight: true
                    radius: 14; color: "#0f172a"; border.color: "#1f2a44"; border.width: 1
                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: 14
                        RowLayout {
                            Label { text: "Senzor Apă"; color: "#94a3b8"; font.pixelSize: 14; font.bold: true }
                            Item { Layout.fillWidth: true }
                            Rectangle { width: 8; height: 8; radius: 4; color: rosBridge.flood ? "#ef4444" : "#22c55e" }
                        }
                        Item { Layout.fillHeight: true }
                        Label { 
                            text: rosBridge.flood ? "ALERTĂ" : "NORMAL" 
                            color: rosBridge.flood ? "#ef4444" : "#38bdf8"
                            font.pixelSize: 32; font.bold: true; Layout.alignment: Qt.AlignHCenter 
                        }
                        Item { Layout.fillHeight: true }
                    }
                }
            } 
        } 
    }

    // ==================================================
    // ENROLL
    // ==================================================
    Button {
        text: "➕ Înregistrare Nouă"
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        anchors.margins: 25
        onClicked: enrollInputDialog.open()
    }

    Dialog {
        id: enrollInputDialog
        title: "Date Utilizator Nou"
        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Ok | Dialog.Cancel

        ColumnLayout {
            spacing: 15
            width: 250
            TextField { id: enrollNameField; placeholderText: "Nume Complet"; Layout.fillWidth: true }
            ComboBox { id: enrollRoleField; model: ["user", "admin"]; Layout.fillWidth: true }
        }

        onAccepted: {
            rosBridge.startEnroll(enrollNameField.text, enrollRoleField.currentText)
            enrollNameField.text = ""
            enrollPopup.open() 
        }
    }

    Popup {
        id: enrollPopup
        anchors.centerIn: parent
        width: 400
        height: 500
        modal: true
        focus: true
        visible: (rosBridge.enrollProgress || 0) > 0

        background: Rectangle { color: "#1e293b"; radius: 12; border.color: "#3b82f6"; border.width: 2 }

        ColumnLayout {
            anchors.fill: parent; anchors.margins: 20; spacing: 15
            
            Label { text: "Înregistrare Profil Nou"; color: "white"; font.pixelSize: 20; font.bold: true; Layout.alignment: Qt.AlignHCenter }

            Rectangle {
                width: 300; height: 220
                color: "black"; radius: 10; clip: true
                Layout.alignment: Qt.AlignHCenter
                border.color: (rosBridge.enrollProgress || 0) >= 1.0 ? "#22c55e" : "#3b82f6"
                border.width: 2

                Image {
                    anchors.fill: parent
                    fillMode: Image.PreserveAspectCrop
                    source: "image://ros/kinect_rgb?c=" + rosBridge.frameCounter
                    cache: false
                }
            }

            Label {
                text: rosBridge.enrollInstruction || ""; color: "#60a5fa"; font.pixelSize: 16; font.bold: true
                Layout.alignment: Qt.AlignHCenter; horizontalAlignment: Text.AlignHCenter; Layout.fillWidth: true; wrapMode: Text.Wrap
            }

            ProgressBar {
                Layout.fillWidth: true; value: rosBridge.enrollProgress || 0
                background: Rectangle { implicitHeight: 10; color: "#334155"; radius: 5 }
                contentItem: Item { Rectangle { width: parent.width * (rosBridge.enrollProgress || 0); height: parent.height; color: "#22c55e"; radius: 5 } }
            }

            Label { text: Math.round((rosBridge.enrollProgress || 0) * 100) + "% completat"; color: "#94a3b8"; font.pixelSize: 12; Layout.alignment: Qt.AlignHCenter }

            Button {
                text: "Finalizează"
                visible: (rosBridge.enrollProgress || 0) >= 1.0
                Layout.alignment: Qt.AlignHCenter
                
                contentItem: Text {
                    text: parent.text; color: "white"; font.bold: true; horizontalAlignment: Text.AlignHCenter
                }

                background: Rectangle {
                    implicitWidth: 150; implicitHeight: 40; color: "#22c55e"; radius: 8
                }

                onClicked: {
                    rosBridge.stopEnroll() 
                    enrollPopup.close()    
                }
            }
        }
    }
}