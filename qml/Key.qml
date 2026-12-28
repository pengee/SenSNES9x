// NES for Sensus - one button. It takes no touches itself: main.qml works out which are held.
import QtQuick 2.0

Rectangle {
    id: key
    property int code
    property string label
    property string note: ""
    property bool strong: false
    property bool lit: false
    property string tint: ""                                        // the four face buttons, in the Super Famicom colours
    property string ink: "#f2e6da"                                  // the letter, light on the coloured faces
    property bool down: plane.held[code] === true

    radius: 12
    color: tint !== "" ? (down ? Qt.lighter(tint, 1.45) : tint)
                       : down ? "#e0532b" : lit ? "#8a5a1c" : strong ? "#8c1f14" : "#2a211e"
    border.color: tint !== "" ? Qt.darker(tint, 1.7) : strong ? "#c8402c" : "#4a3a32"; border.width: 3
    Column {
        anchors.centerIn: parent
        Text {
            width: key.width - 14; horizontalAlignment: Text.AlignHCenter
            fontSizeMode: Text.HorizontalFit; minimumPixelSize: 12
            text: key.label; color: key.ink; font.bold: true; font.pixelSize: key.strong ? 44 : 22
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: key.note !== ""
            text: key.note; color: "#c9b3a3"; font.pixelSize: 16
        }
    }
}
