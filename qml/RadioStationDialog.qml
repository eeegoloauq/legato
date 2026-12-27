pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import Legato

// Minimal dialog for adding or editing an internet radio station, matching AskDialog.
Popup {
    id: dialog

    property string stationId
    property string heading
    property string actionText

    function add() {
        stationId = ""
        heading = qsTr("Add Radio Station")
        actionText = qsTr("Add")
        nameField.text = ""
        streamField.text = ""
        homeField.text = ""
        open()
    }

    function edit(id: string, name: string, streamUrl: string, homePageUrl: string) {
        stationId = id
        heading = qsTr("Edit Radio Station")
        actionText = qsTr("Save")
        nameField.text = name
        streamField.text = streamUrl
        homeField.text = homePageUrl
        open()
    }

    readonly property bool valid: nameField.text.trim() !== ""
        && /^https?:\/\/.+/.test(streamField.text.trim())

    function accept() {
        if (!valid)
            return
        const id = stationId
        const name = nameField.text.trim()
        const stream = streamField.text.trim()
        const home = homeField.text.trim()
        close()
        if (id === "")
            Library.createRadioStation(name, stream, home)
        else
            Library.updateRadioStation(id, name, stream, home)
    }

    parent: Overlay.overlay
    x: Math.round((parent.width - width) / 2)
    y: Math.round((parent.height - height) / 2)
    width: Math.min(420, parent.width - 32)
    padding: 20
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    onOpened: nameField.focusInput()

    Overlay.modal: Rectangle {
        color: Theme.dark ? Qt.rgba(0, 0, 0, 0.4) : Qt.rgba(0, 0, 0, 0.18)
    }

    enter: Transition {
        enabled: Theme.animationsOn
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fastMs; easing.type: Easing.OutCubic }
        NumberAnimation { property: "scale"; from: 0.98; to: 1; duration: Theme.fastMs; easing.type: Easing.OutCubic }
    }
    exit: Transition {
        enabled: Theme.animationsOn
        NumberAnimation { property: "opacity"; to: 0; duration: Theme.hoverMs }
    }

    background: Item {
        Shadow {
            anchors.fill: parent
            visible: Theme.shadowsOn
            radius: Theme.radiusCard
            offset.y: 16
            blur: 48
            color: Theme.shadow
        }

        Rectangle {
            anchors.fill: parent
            radius: Theme.radiusCard
            color: Theme.raised
            border.width: Theme.dark ? 1 : 0
            border.color: Theme.line
        }
    }

    component Field: Column {
        id: fieldCol

        property alias label: lbl.text
        property alias text: input.text
        property alias placeholderText: input.placeholderText
        signal accepted()

        function focusInput() {
            input.forceActiveFocus()
            input.selectAll()
        }

        width: parent.width
        spacing: 5

        Text {
            id: lbl
            color: Theme.text2
            font.pixelSize: Theme.fsSmall
        }

        TextField {
            id: input

            width: parent.width
            implicitHeight: 34
            leftPadding: 10
            rightPadding: 10
            color: Theme.text
            placeholderTextColor: Theme.text3
            selectionColor: Theme.accent
            selectedTextColor: Theme.textOnAccent
            font.pixelSize: Theme.fs
            Accessible.name: lbl.text
            onAccepted: fieldCol.accepted()

            background: Rectangle {
                radius: 8
                color: Theme.fill
                border.width: input.activeFocus ? 2 : 1
                border.color: input.activeFocus ? Theme.accent : Theme.line
            }
        }
    }

    contentItem: Column {
        spacing: 14

        Text {
            width: parent.width
            text: dialog.heading
            color: Theme.text
            font.pixelSize: Theme.fs + 2
            font.weight: Font.DemiBold
            wrapMode: Text.Wrap
        }

        Field {
            id: nameField
            label: qsTr("Name")
            placeholderText: qsTr("dublab")
            onAccepted: streamField.focusInput()
        }

        Field {
            id: streamField
            label: qsTr("Stream URL")
            placeholderText: "https://…"
            onAccepted: dialog.accept()
        }

        Field {
            id: homeField
            label: qsTr("Website (optional)")
            placeholderText: "https://…"
            onAccepted: dialog.accept()
        }

        Row {
            anchors.right: parent.right
            topPadding: 4
            spacing: 8

            PushButton {
                text: qsTr("Cancel")
                onClicked: dialog.close()
            }

            PushButton {
                primary: true
                text: dialog.actionText
                enabled: dialog.valid
                tone: Theme.textOnAccent
                onClicked: dialog.accept()
            }
        }
    }
}
