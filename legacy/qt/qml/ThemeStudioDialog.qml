import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: studio
    title: bridge.t("app.themeStudio.title")
    modal: true
    anchors.centerIn: parent
    width: 780
    height: 580

    property var draft: bridge.activeTheme
    property string variantFilter: "all"
    property string searchText: ""

    function filteredThemes() {
        var out = []
        var list = bridge.allThemes
        var q = searchText.trim().toLowerCase()
        for (var i = 0; i < list.length; i++) {
            var th = list[i]
            if (variantFilter === "dark" && th.variant !== "dark") continue
            if (variantFilter === "light" && th.variant !== "light") continue
            if (variantFilter === "custom" && !th.isCustom) continue
            if (q !== "" && th.name.toLowerCase().indexOf(q) === -1 && th.family.toLowerCase().indexOf(q) === -1) continue
            out.push(th)
        }
        return out
    }

    background: Rectangle {
        color: bridge.activeTheme.bg2
        border.color: bridge.activeTheme.line
        radius: 16
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            TextField {
                Layout.fillWidth: true
                placeholderText: bridge.t("app.themeStudio.searchPlaceholder")
                color: bridge.activeTheme.fg
                onTextChanged: studio.searchText = text
            }
            Button {
                text: "+ " + bridge.t("app.themeStudio.newTheme")
                onClicked: studio.draft = bridge.createCustomTheme("Custom Theme", studio.draft.variant, studio.draft)
            }
        }

        RowLayout {
            spacing: 8
            Repeater {
                model: ["all", "dark", "light", "custom"]
                delegate: Button {
                    text: bridge.t("app.themeStudio.filters." + modelData)
                    onClicked: studio.variantFilter = modelData
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 14

            ListView {
                Layout.preferredWidth: 260
                Layout.fillHeight: true
                clip: true
                spacing: 6
                model: studio.filteredThemes()
                delegate: Rectangle {
                    width: ListView.view.width
                    height: 44
                    radius: 8
                    color: modelData.bg
                    border.color: studio.draft.id === modelData.id ? modelData.accent : modelData.line
                    border.width: studio.draft.id === modelData.id ? 2 : 1

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 6
                        Rectangle { width: 12; height: 12; radius: 6; color: modelData.accent }
                        Text {
                            Layout.fillWidth: true
                            text: modelData.name
                            color: modelData.fg
                            font.pixelSize: 12
                            elide: Text.ElideRight
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: studio.draft = Object.assign({}, modelData)
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 8

                TextField {
                    Layout.fillWidth: true
                    text: studio.draft.name
                    color: bridge.activeTheme.fg
                    onTextEdited: {
                        var copy = Object.assign({}, studio.draft)
                        copy.name = text
                        studio.draft = copy
                    }
                }

                Repeater {
                    model: [
                        { key: "bg", label: "app.themeStudio.tokens.bg" },
                        { key: "bg2", label: "app.themeStudio.tokens.bg2" },
                        { key: "fg", label: "app.themeStudio.tokens.fg" },
                        { key: "fgMuted", label: "app.themeStudio.tokens.fgMuted" },
                        { key: "accent", label: "app.themeStudio.tokens.accent" },
                        { key: "line", label: "app.themeStudio.tokens.line" }
                    ]
                    delegate: RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Rectangle {
                            width: 24
                            height: 24
                            radius: 6
                            color: studio.draft[modelData.key]
                            border.color: bridge.activeTheme.line
                        }
                        Text {
                            Layout.preferredWidth: 130
                            text: bridge.t(modelData.label)
                            color: bridge.activeTheme.fgMuted
                            font.pixelSize: 12
                        }
                        TextField {
                            Layout.fillWidth: true
                            text: studio.draft[modelData.key]
                            color: bridge.activeTheme.fg
                            onTextEdited: {
                                var copy = Object.assign({}, studio.draft)
                                copy[modelData.key] = text
                                studio.draft = copy
                            }
                        }
                    }
                }

                Item { Layout.fillHeight: true }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Button {
                        text: bridge.t("app.themeStudio.apply")
                        onClicked: bridge.applyThemePreview(studio.draft)
                    }
                    Button {
                        text: bridge.t("common.save")
                        onClicked: bridge.saveTheme(studio.draft)
                    }
                    Button {
                        text: bridge.t("app.themeStudio.applyAndSave")
                        onClicked: bridge.applyAndSaveTheme(studio.draft)
                    }
                    Button {
                        text: bridge.t("app.themeStudio.duplicate")
                        onClicked: studio.draft = bridge.duplicateTheme(studio.draft)
                    }
                    Button {
                        visible: studio.draft.isCustom || studio.draft.isEdited
                        text: studio.draft.isCustom ? bridge.t("common.delete") : bridge.t("app.themeStudio.resetDefault")
                        onClicked: {
                            if (studio.draft.isCustom) {
                                bridge.deleteCustomTheme(studio.draft.id)
                            } else {
                                bridge.resetPresetTheme(studio.draft.id)
                            }
                            studio.draft = bridge.activeTheme
                        }
                    }
                }
            }
        }
    }
}
