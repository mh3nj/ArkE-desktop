import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: aboutDlg
    title: bridge.t("app.about.title")
    modal: true
    anchors.centerIn: parent
    width: 440

    background: Rectangle {
        color: bridge.activeTheme.bg2
        border.color: bridge.activeTheme.line
        radius: 16
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        Image {
            Layout.alignment: Qt.AlignHCenter
            source: "qrc:/assets/logo.svg"
            sourceSize: Qt.size(56, 56)
            width: 56
            height: 56
        }

        Text {
            Layout.alignment: Qt.AlignHCenter
            text: "ARK-E"
            color: bridge.activeTheme.fg
            font.pixelSize: 16
            font.bold: true
            font.letterSpacing: 3
        }

        Text {
            Layout.fillWidth: true
            text: bridge.aboutAttribution
            color: bridge.activeTheme.fgMuted
            font.pixelSize: 12
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: bridge.activeTheme.line }

        RowLayout {
            Layout.fillWidth: true
            Text { text: bridge.t("app.about.developer"); color: bridge.activeTheme.fgMuted; font.pixelSize: 12 }
            Item { Layout.fillWidth: true }
            Text {
                text: "mh3n.com"
                color: bridge.activeTheme.accent
                font.pixelSize: 12
                MouseArea {
                    anchors.fill: parent
                    onClicked: Qt.openUrlExternally("https://mh3n.com")
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Text { text: bridge.t("app.about.sponsoredBy"); color: bridge.activeTheme.fgMuted; font.pixelSize: 12 }
            Item { Layout.fillWidth: true }
            Text {
                text: "Dahgan.com"
                color: bridge.activeTheme.accent
                font.pixelSize: 12
                MouseArea {
                    anchors.fill: parent
                    onClicked: Qt.openUrlExternally("https://dahgan.com")
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Text { text: bridge.t("app.about.logoDesign"); color: bridge.activeTheme.fgMuted; font.pixelSize: 12 }
            Item { Layout.fillWidth: true }
            Text {
                text: "parsegan.com"
                color: bridge.activeTheme.accent
                font.pixelSize: 12
                MouseArea {
                    anchors.fill: parent
                    onClicked: Qt.openUrlExternally("https://parsegan.com")
                }
            }
        }
    }
}
