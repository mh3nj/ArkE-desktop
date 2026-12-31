import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: settingsDlg
    title: "Desktop Preferences & Language"
    modal: true
    anchors.centerIn: parent
    width: 480

    background: Rectangle {
        color: bridge.activeTheme.bg2
        border.color: bridge.activeTheme.line
        radius: 16
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 14

        Text {
            text: "Startup & System Tray"
            color: bridge.activeTheme.fgMuted
            font.pixelSize: 11
            font.letterSpacing: 1.2
        }

        // Option a: Run at startup (mutually exclusive with b)
        CheckBox {
            text: "a. Run at startup"
            checked: bridge.runAtStartup
            onToggled: bridge.setRunAtStartup(checked)
        }

        // Option b: Run at startup in tray (mutually exclusive with a)
        CheckBox {
            text: "b. Run at startup in tray"
            checked: bridge.runAtStartupInTray
            onToggled: bridge.setRunAtStartupInTray(checked)
        }

        // Option c: Close to tray
        CheckBox {
            text: "c. Close to tray"
            checked: bridge.closeToTray
            onToggled: bridge.setCloseToTray(checked)
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: bridge.activeTheme.line }

        Text {
            text: bridge.t("app.language")
            color: bridge.activeTheme.fgMuted
            font.pixelSize: 11
            font.letterSpacing: 1.2
        }

        Flow {
            Layout.fillWidth: true
            spacing: 8
            Repeater {
                model: bridge.languages
                delegate: Button {
                    text: modelData.nativeName
                    onClicked: bridge.setLanguage(modelData.code)
                    background: Rectangle {
                        radius: 8
                        color: bridge.currentLanguage === modelData.code ? bridge.activeTheme.accent : bridge.activeTheme.bg
                        border.color: bridge.activeTheme.line
                    }
                    contentItem: Text {
                        text: parent.text
                        color: bridge.currentLanguage === modelData.code ? "#ffffff" : bridge.activeTheme.fg
                        font.pixelSize: 12
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }
        }
    }
}
