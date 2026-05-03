import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12

ApplicationWindow {
    id: win
    visible: true
    width: 980
    height: 600
    title: "qtros2 GUI"

    // Fundalul general al aplicației (opțional, pentru aspect)
    background: Rectangle {
        color: "#0b1220"
    }

    StackView {
        id: stackView
        anchors.fill: parent
        initialItem: Qt.resolvedUrl("qrc:/qml/UserPage.qml")
    }

    // Am scos Popup-ul cu ChartView și funcția updateChart
}