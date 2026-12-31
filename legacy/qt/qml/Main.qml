import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

ApplicationWindow {
    id: root
    width: 1180
    height: 760
    minimumWidth: 860
    minimumHeight: 600
    title: "ARK-E"
    color: bridge.activeTheme.bg

    LayoutMirroring.enabled: bridge.isRtl
    LayoutMirroring.childrenInherit: true

    property var selectedMemory: null
    property string selectedMoodFilter: "all"
    property string searchQuery: ""
    property string viewMode: "timeline"
    property string addPhotoPath: ""
    property string addMood: "quiet-joy"

    function resolveMoodColor(moodVal) {
        var list = bridge.moods
        for (var i = 0; i < list.length; i++) {
            if (list[i].value === moodVal) return list[i].color
        }
        return bridge.activeTheme.accent
    }

    function resolveMoodLabel(moodVal) {
        var list = bridge.moods
        for (var i = 0; i < list.length; i++) {
            if (list[i].value === moodVal) return list[i].emoji + " " + list[i].label
        }
        return moodVal
    }

    function filteredMemories() {
        var out = []
        var q = searchQuery.trim().toLowerCase()
        var list = bridge.memories
        for (var i = 0; i < list.length; i++) {
            var m = list[i]
            var moodOk = (selectedMoodFilter === "all" || m.mood === selectedMoodFilter)
            var qOk = (q === "" || m.story.toLowerCase().indexOf(q) !== -1 || m.locationName.toLowerCase().indexOf(q) !== -1)
            if (moodOk && qOk) out.push(m)
        }
        return out
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // Editorial left sidebar
        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: 260
            color: bridge.activeTheme.bg2
            border.color: bridge.activeTheme.line
            border.width: 1

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 18
                spacing: 14

                RowLayout {
                    spacing: 10
                    Image {
                        source: "qrc:/assets/logo.svg"
                        sourceSize: Qt.size(28, 28)
                        width: 28
                        height: 28
                    }
                    Column {
                        Text {
                            text: "ARK-E"
                            color: bridge.activeTheme.fg
                            font.pixelSize: 15
                            font.bold: true
                            font.letterSpacing: 3
                        }
                        Text {
                            text: bridge.t("app.tagline")
                            color: bridge.activeTheme.fgMuted
                            font.pixelSize: 10
                        }
                    }
                }

                Rectangle { Layout.fillWidth: true; height: 1; color: bridge.activeTheme.line }

                Button {
                    Layout.fillWidth: true
                    text: "+ " + bridge.t("common.addMemory")
                    onClicked: addMemoryDialog.open()
                    background: Rectangle {
                        color: bridge.activeTheme.accent
                        radius: 10
                    }
                    contentItem: Text {
                        text: parent.text
                        color: "#ffffff"
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                TextField {
                    Layout.fillWidth: true
                    placeholderText: bridge.t("common.search")
                    placeholderTextColor: bridge.activeTheme.fgMuted
                    color: bridge.activeTheme.fg
                    onTextChanged: root.searchQuery = text
                    background: Rectangle {
                        color: bridge.activeTheme.bg
                        border.color: bridge.activeTheme.line
                        radius: 10
                    }
                }

                Text {
                    text: bridge.t("addMemoryModal.mood")
                    color: bridge.activeTheme.fgMuted
                    font.pixelSize: 10
                    font.letterSpacing: 1.4
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 6
                    model: [{ value: "all", label: bridge.t("constellation.all"), emoji: "✦", color: bridge.activeTheme.accent }].concat(bridge.moods)
                    delegate: Rectangle {
                        width: ListView.view.width
                        height: 34
                        radius: 8
                        color: root.selectedMoodFilter === modelData.value ? Qt.rgba(0.5, 0.5, 0.5, 0.14) : "transparent"
                        border.color: root.selectedMoodFilter === modelData.value ? modelData.color : "transparent"

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            Text {
                                text: modelData.emoji + " " + modelData.label
                                color: bridge.activeTheme.fg
                                font.pixelSize: 12
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: root.selectedMoodFilter = modelData.value
                        }
                    }
                }

                Rectangle { Layout.fillWidth: true; height: 1; color: bridge.activeTheme.line }

                Button {
                    Layout.fillWidth: true
                    text: bridge.t("app.themeStudio.menuLabel")
                    onClicked: themeStudioDialog.open()
                    background: Rectangle {
                        color: bridge.activeTheme.bg
                        border.color: bridge.activeTheme.line
                        radius: 9
                    }
                    contentItem: Text {
                        text: parent.text
                        color: bridge.activeTheme.fg
                        font.pixelSize: 12
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Button {
                    Layout.fillWidth: true
                    text: "Settings & Tray"
                    onClicked: settingsDialog.open()
                    background: Rectangle {
                        color: bridge.activeTheme.bg
                        border.color: bridge.activeTheme.line
                        radius: 9
                    }
                    contentItem: Text {
                        text: parent.text
                        color: bridge.activeTheme.fg
                        font.pixelSize: 12
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Button {
                    Layout.fillWidth: true
                    text: bridge.t("app.about.menuLabel")
                    onClicked: aboutDialog.open()
                    background: Rectangle {
                        color: bridge.activeTheme.bg
                        border.color: bridge.activeTheme.line
                        radius: 9
                    }
                    contentItem: Text {
                        text: parent.text
                        color: bridge.activeTheme.fg
                        font.pixelSize: 12
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }
        }

        // Main Workspace
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // Top bar
            Rectangle {
                Layout.fillWidth: true
                height: 54
                color: bridge.activeTheme.bg
                border.color: bridge.activeTheme.line

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 20
                    anchors.rightMargin: 20

                    Text {
                        text: selectedMemory ? bridge.t("common.back") : bridge.t("timeline.title")
                        color: selectedMemory ? bridge.activeTheme.accent : bridge.activeTheme.fg
                        font.pixelSize: 13
                        font.bold: true

                        MouseArea {
                            anchors.fill: parent
                            enabled: selectedMemory !== null
                            onClicked: selectedMemory = null
                        }
                    }

                    Item { Layout.fillWidth: true }

                    Button {
                        text: viewMode === "timeline" ? "Orbit View" : "Timeline View"
                        visible: selectedMemory === null
                        onClicked: viewMode = (viewMode === "timeline" ? "constellation" : "timeline")
                        background: Rectangle {
                            color: bridge.activeTheme.bg2
                            border.color: bridge.activeTheme.line
                            radius: 8
                        }
                        contentItem: Text {
                            text: parent.text
                            color: bridge.activeTheme.fg
                            font.pixelSize: 12
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
            }

            // Content Area
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                // Memory Gallery / Constellation
                GridView {
                    id: galleryGrid
                    anchors.fill: parent
                    anchors.margins: 20
                    visible: selectedMemory === null && filteredMemories().length > 0
                    cellWidth: 280
                    cellHeight: 280
                    clip: true
                    model: filteredMemories()

                    delegate: Item {
                        width: 266
                        height: 266
                        Rectangle {
                            anchors.fill: parent
                            radius: 16
                            color: bridge.activeTheme.bg2
                            border.color: bridge.activeTheme.line
                            clip: true

                            ColumnLayout {
                                anchors.fill: parent
                                spacing: 0

                                Image {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 152
                                    fillMode: Image.PreserveAspectCrop
                                    source: modelData.photoPath !== "" ? ("file://" + modelData.photoPath) : ""
                                    visible: modelData.photoPath !== ""
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    Layout.margins: 12
                                    spacing: 6

                                    Text {
                                        text: root.resolveMoodLabel(modelData.mood)
                                        color: root.resolveMoodColor(modelData.mood)
                                        font.pixelSize: 11
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData.story
                                        color: bridge.activeTheme.fg
                                        font.pixelSize: 13
                                        wrapMode: Text.WordWrap
                                        maximumLineCount: 3
                                        elide: Text.ElideRight
                                    }

                                    Item { Layout.fillHeight: true }

                                    Text {
                                        text: modelData.locationName !== "" ? modelData.locationName : modelData.dateAdded.slice(0, 10)
                                        color: bridge.activeTheme.fgMuted
                                        font.pixelSize: 10
                                    }
                                }
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    bridge.incrementViews(modelData.id)
                                    root.selectedMemory = modelData
                                }
                            }
                        }
                    }
                }

                // Empty Horizon State
                Column {
                    anchors.centerIn: parent
                    visible: selectedMemory === null && filteredMemories().length === 0
                    spacing: 12

                    Image {
                        anchors.horizontalCenter: parent.horizontalCenter
                        source: "qrc:/assets/logo.svg"
                        sourceSize: Qt.size(54, 54)
                        width: 54
                        height: 54
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: bridge.t("timeline.noMemories")
                        color: bridge.activeTheme.fg
                        font.pixelSize: 18
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: bridge.t("landing.hint")
                        color: bridge.activeTheme.fgMuted
                        font.pixelSize: 12
                    }
                }

                // Memory Detail & 3-layer replies
                ScrollView {
                    anchors.fill: parent
                    anchors.margins: 24
                    visible: selectedMemory !== null
                    contentWidth: availableWidth

                    ColumnLayout {
                        width: parent.width
                        spacing: 14

                        Image {
                            Layout.fillWidth: true
                            Layout.maximumHeight: 360
                            fillMode: Image.PreserveAspectFit
                            visible: selectedMemory !== null && selectedMemory.photoPath !== ""
                            source: (selectedMemory && selectedMemory.photoPath !== "") ? ("file://" + selectedMemory.photoPath) : ""
                        }

                        Text {
                            Layout.fillWidth: true
                            text: selectedMemory ? selectedMemory.story : ""
                            color: bridge.activeTheme.fg
                            font.pixelSize: 18
                            wrapMode: Text.WordWrap
                        }

                        RowLayout {
                            spacing: 10
                            Text {
                                text: selectedMemory ? root.resolveMoodLabel(selectedMemory.mood) : ""
                                color: selectedMemory ? root.resolveMoodColor(selectedMemory.mood) : bridge.activeTheme.accent
                                font.pixelSize: 12
                            }
                            Item { Layout.fillWidth: true }
                            Button {
                                text: bridge.t("common.delete")
                                onClicked: {
                                    if (selectedMemory) {
                                        bridge.deleteMemory(selectedMemory.id)
                                        selectedMemory = null
                                    }
                                }
                            }
                        }

                        Rectangle { Layout.fillWidth: true; height: 1; color: bridge.activeTheme.line }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            TextField {
                                id: replyInput
                                Layout.fillWidth: true
                                placeholderText: bridge.t("memoryView.writeToYourself")
                                color: bridge.activeTheme.fg
                                background: Rectangle {
                                    color: bridge.activeTheme.bg2
                                    border.color: bridge.activeTheme.line
                                    radius: 10
                                }
                            }
                            Button {
                                text: bridge.t("memoryView.send")
                                onClicked: {
                                    if (selectedMemory && replyInput.text.trim() !== "") {
                                        bridge.addReply(selectedMemory.id, replyInput.text.trim(), "")
                                        replyInput.text = ""
                                        var updated = bridge.memories
                                        for (var k = 0; k < updated.length; k++) {
                                            if (updated[k].id === selectedMemory.id) {
                                                selectedMemory = updated[k]
                                                break
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        Repeater {
                            model: selectedMemory ? selectedMemory.replies : []
                            delegate: Rectangle {
                                Layout.fillWidth: true
                                Layout.leftMargin: modelData.layer * 18
                                implicitHeight: replyText.implicitHeight + 24
                                radius: 10
                                color: bridge.activeTheme.bg2
                                border.color: bridge.activeTheme.line

                                Text {
                                    id: replyText
                                    anchors.fill: parent
                                    anchors.margins: 12
                                    text: modelData.content
                                    color: bridge.activeTheme.fg
                                    wrapMode: Text.WordWrap
                                    font.pixelSize: 13
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    FileDialog {
        id: photoPicker
        nameFilters: ["Images (*.png *.jpg *.jpeg *.webp *.gif)"]
        onAccepted: root.addPhotoPath = selectedFile.toString()
    }

    Dialog {
        id: addMemoryDialog
        title: bridge.t("addMemory.title")
        modal: true
        anchors.centerIn: parent
        width: 460
        standardButtons: Dialog.Save | Dialog.Cancel

        onAccepted: {
            if (storyInput.text.trim() !== "") {
                bridge.addMemory(root.addPhotoPath, storyInput.text.trim(), root.addMood, locationInput.text.trim())
                storyInput.text = ""
                locationInput.text = ""
                root.addPhotoPath = ""
            }
        }

        ColumnLayout {
            width: parent.width
            spacing: 10
            Button {
                text: root.addPhotoPath === "" ? bridge.t("addMemoryModal.tapToChoose") : bridge.t("addMemoryModal.photoReady")
                onClicked: photoPicker.open()
            }
            TextArea {
                id: storyInput
                Layout.fillWidth: true
                Layout.preferredHeight: 90
                placeholderText: bridge.t("addMemory.storyPlaceholder")
            }
            TextField {
                id: locationInput
                Layout.fillWidth: true
                placeholderText: bridge.t("addMemoryModal.locationPlaceholder")
            }
        }
    }

    ThemeStudioDialog { id: themeStudioDialog }
    SettingsDialog { id: settingsDialog }
    AboutDialog { id: aboutDialog }
}
