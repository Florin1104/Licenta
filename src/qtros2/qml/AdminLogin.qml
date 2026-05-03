import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12

Item {
    id: root
    readonly property var stack: StackView.view

    Rectangle { anchors.fill: parent; color: "#0b1220" }

    ColumnLayout {
        anchors.centerIn: parent
        width: 560
        spacing: 12

        Label {
            text: "Admin Unlock"
            color: "white"
            font.pixelSize: 28
            font.bold: true
            horizontalAlignment: Text.AlignHCenter
            Layout.fillWidth: true
        }

        Rectangle {
            Layout.fillWidth: true
            radius: 14
            color: "#0f172a"
            border.color: "#1f2a44"
            border.width: 1
            Layout.preferredHeight: 56

            RowLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 12

                Label { text: "Method:"; color: "white" }

                RadioButton { id: rbFace; text: "Face"; checked: true }
                RadioButton { id: rbPin;  text: "PIN" }

                Item { Layout.fillWidth: true }

                Button {
                    text: "Back"
                    onClicked: {
                        rosBridge.resetAdminUnlock()
                        if (root.stack) root.stack.pop()
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            radius: 14
            color: "#0f172a"
            border.color: "#1f2a44"
            border.width: 1
            Layout.preferredHeight: rbFace.checked ? 220 : 240

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 10

                Label {
                    text: rbFace.checked ? "Unlock via Face Recognition (ADMIN only)" : "Unlock via PIN (name + pin)"
                    color: "white"
                    font.pixelSize: 16
                    font.bold: true
                }

                Label {
                    text: rosBridge.adminUnlockStatus
                    color: rosBridge.adminUnlocked ? "#22c55e" : "#f59e0b"
                    font.pixelSize: 14
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }

                // Face
                ColumnLayout {
                    visible: rbFace.checked
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Button {
                            text: rosBridge.adminFaceMode ? "Cancel" : "Start face unlock"
                            onClicked: {
                                if (rosBridge.adminFaceMode) rosBridge.cancelAdminFaceUnlock()
                                else rosBridge.startAdminFaceUnlock()
                            }
                        }

                        Item { Layout.fillWidth: true }

                        Button {
                            text: "Open Admin"
                            enabled: rosBridge.adminUnlocked
                            onClicked: {
                                if (!root.stack) return
                                root.stack.push("qrc:/qml/AdminDashboard.qml")
                            }
                        }
                    }

                    Label {
                        text: "Tip: dacă nu te recunoaște, selectează metoda PIN."
                        color: "#cbd5e1"
                        font.pixelSize: 12
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                }

                // PIN
                ColumnLayout {
                    visible: rbPin.checked
                    spacing: 10

                    TextField { id: pinName; placeholderText: "admin name (ex: florin)"; Layout.fillWidth: true }

                    TextField {
                        id: pinField
                        placeholderText: "PIN (4-10 chars)"
                        echoMode: TextInput.Password
                        Layout.fillWidth: true
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Button {
                            text: "Unlock with PIN"
                            onClicked: {
                                var ok = rosBridge.unlockAdminWithPin(pinName.text, pinField.text)
                                if (ok && root.stack) {
                                    root.stack.push("qrc:/qml/AdminDashboard.qml")
                                }
                            }
                        }

                        Item { Layout.fillWidth: true }

                        Button {
                            text: "Open Admin"
                            enabled: rosBridge.adminUnlocked
                            onClicked: {
                                if (!root.stack) return
                                root.stack.push("qrc:/qml/AdminDashboard.qml")
                            }
                        }
                    }

                    Label {
                        text: "PIN-ul e verificat local din dataset (pin.sha256)."
                        color: "#cbd5e1"
                        font.pixelSize: 12
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                }
            }
        }
    }
}