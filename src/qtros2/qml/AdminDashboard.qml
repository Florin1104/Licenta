import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12

Item {
    id: root
    readonly property var stack: StackView.view

    // ✅ model local pentru admini (se actualizează când rosBridge.users se schimbă)
    ListModel { id: adminModel }

    Rectangle { anchors.fill: parent; color: "#0b1220" }

    // ✅ auto-refresh pentru adminModel când se schimbă lista de users
    Connections {
        target: rosBridge

        function onUsersChanged() {
            adminModel.clear()

            for (var i = 0; i < rosBridge.users.length; i++) {
                var u = rosBridge.users[i]
                if ((u.role || "").toLowerCase() === "admin") {
                    adminModel.append({ name: u.name || "" })
                }
            }

            console.log("[AdminDashboard] Admin list updated:", adminModel.count)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        // Header
        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Label { text: "Admin Dashboard"; color: "white"; font.pixelSize: 26; font.bold: true }

            Item { Layout.fillWidth: true }

            Button {
                text: "Refresh users"
                onClicked: {
                    console.log("[AdminDashboard] Refresh users clicked")
                    rosBridge.refreshUsers()
                }
            }

            Button {
                text: "Camera tuning"
                onClicked: {
                    console.log("[AdminDashboard] Camera tuning clicked. stack=", root.stack)
                    if (!root.stack) {
                        console.log("[AdminDashboard] ERROR: StackView.view is null -> cannot navigate")
                        return
                    }
                    root.stack.push("qrc:/qml/CameraTuningAdmin.qml")
                }
            }

            Button {
                text: "Back"
                onClicked: {
                    console.log("[AdminDashboard] Back clicked. stack=", root.stack)
                    rosBridge.resetAdminUnlock()
                    if (root.stack) root.stack.pop()
                }
            }
        }

        // Admin status
        Rectangle {
            Layout.fillWidth: true
            radius: 12
            color: "#0f172a"
            border.color: "#1f2a44"
            border.width: 1
            Layout.preferredHeight: 56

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
                    text: "System: " + rosBridge.launchStatus
                    color: "#cbd5e1"
                }
            }
        }

        // Users + Right panels
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12

            // Users list
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 560
                radius: 14
                color: "#0f172a"
                border.color: "#1f2a44"
                border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Label { text: "Users"; color: "white"; font.pixelSize: 18; font.bold: true }
                        Item { Layout.fillWidth: true }
                        Button {
                            text: "Retrain model"
                            onClicked: {
                                console.log("[AdminDashboard] Retrain clicked")
                                rosBridge.retrainModel()
                            }
                        }
                    }

                    Label {
                        text: rosBridge.usersStatus
                        color: "#cbd5e1"
                        font.pixelSize: 13
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        model: rosBridge.users
                        clip: true
                        spacing: 8

                        delegate: Rectangle {
                            width: ListView.view.width
                            height: 64
                            radius: 12
                            color: "#111827"
                            border.color: "#1f2a44"
                            border.width: 1

                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 10

                                ColumnLayout {
                                    spacing: 2
                                    Label {
                                        text: (modelData.name || "-") + " (" + (modelData.role || "-") + ")"
                                        color: "white"
                                        font.bold: true
                                    }
                                    Label {
                                        text: "folder: " + (modelData.folder || "-") + " | samples: " + (modelData.samples || 0)
                                        color: "#cbd5e1"
                                        font.pixelSize: 12
                                    }
                                }

                                Item { Layout.fillWidth: true }

                                Button {
                                    text: "Delete"
                                    onClicked: {
                                        console.log("[AdminDashboard] Delete clicked:", modelData.folder)
                                        rosBridge.deleteUser(modelData.folder)
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // Right side: Enroll + Change PIN
            ColumnLayout {
                Layout.fillHeight: true
                Layout.preferredWidth: 360
                spacing: 12

                // Enroll panel
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 260
                    radius: 14
                    color: "#0f172a"
                    border.color: "#1f2a44"
                    border.width: 1

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 10

                        Label { text: "Enroll"; color: "white"; font.pixelSize: 18; font.bold: true }

                        Label {
                            text: rosBridge.adminStatus
                            color: "#cbd5e1"
                            font.pixelSize: 13
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }

                        TextField { id: nameField; placeholderText: "name (ex: florin)"; Layout.fillWidth: true }

                        ComboBox {
                            id: roleBox
                            Layout.fillWidth: true
                            model: ["user", "admin"]
                            currentIndex: 0
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Button {
                                text: "Start enroll"
                                onClicked: {
                                    console.log("[AdminDashboard] Start enroll:", nameField.text, roleBox.currentText)
                                    rosBridge.startEnroll(nameField.text, roleBox.currentText)
                                }
                            }

                            Button {
                                text: "Stop enroll"
                                onClicked: {
                                    console.log("[AdminDashboard] Stop enroll")
                                    rosBridge.stopEnroll()
                                }
                            }
                        }
                    }
                }

                // Change PIN panel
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

                        Label { text: "Change admin PIN"; color: "white"; font.pixelSize: 18; font.bold: true }

                        Label {
                            text: "Alege un admin existent (admin_*) și setează un PIN nou."
                            color: "#cbd5e1"
                            font.pixelSize: 12
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }

                        ComboBox {
                            id: adminSelect
                            Layout.fillWidth: true

                            model: adminModel
                            textRole: "name"
                            enabled: adminModel.count > 0
                        }

                        Label {
                            visible: adminModel.count === 0
                            text: "⚠️ Nu există admini în dataset (admin_*)"
                            color: "#f59e0b"
                            font.pixelSize: 12
                        }

                        TextField {
                            id: newPin
                            Layout.fillWidth: true
                            placeholderText: "New PIN (4-10 chars)"
                            echoMode: TextInput.Password
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Button {
                                text: "Set PIN"
                                enabled: adminSelect.currentIndex >= 0 && newPin.text.length >= 4
                                onClicked: {
                                    console.log("[AdminDashboard] Set PIN for:", adminSelect.currentText)
                                    var ok = rosBridge.setAdminPin(adminSelect.currentText, newPin.text)
                                    if (ok) newPin.text = ""
                                }
                            }

                            Button {
                                text: "Refresh"
                                onClicked: rosBridge.refreshUsers()
                            }

                            Item { Layout.fillWidth: true }
                        }

                        Label {
                            text: rosBridge.adminStatus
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

    Component.onCompleted: {
        console.log("[AdminDashboard] Loaded. stack=", root.stack)
        rosBridge.refreshUsers()
    }
}