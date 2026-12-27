pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import Legato

// Internet radio stations configured on the active Subsonic/Navidrome server.
ContentPage {
    id: page

    route: ({ page: "radio" })
    title: qsTr("Radio")
    flickable: list

    RadioList {
        id: stations
    }

    RadioStationDialog {
        id: stationDialog
    }

    function displayHost(url: string): string {
        const m = url.match(/^https?:\/\/([^\/:?#]+)/i)
        return m ? m[1].replace(/^www\./i, "") : ""
    }

    ListView {
        id: list

        anchors.fill: parent
        anchors.leftMargin: Theme.sideMargin(parent.width, 12)
        anchors.rightMargin: Theme.sideMargin(parent.width, 12)
        topMargin: Theme.headerHeight
        bottomMargin: Theme.barHeight + 56
        boundsBehavior: Flickable.StopAtBounds
        pixelAligned: true
        model: stations.model

        header: Column {
            x: 12
            width: list.width - 24

            PageHeading {
                text: page.title

                PushButton {
                    anchors.verticalCenter: parent.verticalCenter
                    glyph: "add"
                    text: qsTr("Add Station")
                    onClicked: stationDialog.add()
                }
            }

            Text {
                width: Math.min(parent.width, 640)
                visible: stations.error !== "" || (!stations.loading && stations.model.count === 0)
                text: stations.error !== ""
                      ? qsTr("Could not load radio stations: %1").arg(stations.error)
                      : qsTr("No radio stations yet. Add one with Add Station.")
                color: Theme.text2
                wrapMode: Text.Wrap
                bottomPadding: 16
            }
        }

        delegate: Item {
            id: row

            required property int index
            required property string stationId
            required property string name
            required property string streamUrl
            required property string homePageUrl

            readonly property bool playing: Player.songId === "radio:" + stationId
            readonly property string subtitle: {
                if (playing && Player.title !== "" && Player.title !== name)
                    return qsTr("LIVE · %1").arg(Player.title)
                return page.displayHost(homePageUrl !== "" ? homePageUrl : streamUrl)
            }

            function openMenu(item, x, y) {
                menuLoader.active = true
                const popup = menuLoader.item as PopupMenu
                if (item)
                    popup.openAt(item, x, y)
                else
                    popup.openFrom(more, 2, true)
            }

            width: list.width
            height: 60

            Rectangle {
                anchors.fill: parent
                radius: Theme.radiusArt
                color: row.playing || hover.hovered ? Theme.fill : "transparent"
            }

            Rectangle {
                x: 12
                width: parent.width - 24
                height: 1
                anchors.bottom: parent.bottom
                visible: !row.playing && !hover.hovered
                color: Theme.line
            }

            HoverHandler {
                id: hover
                cursorShape: Qt.PointingHandCursor
            }

            TapHandler {
                acceptedButtons: Qt.LeftButton
                onTapped: row.playing ? Player.togglePause()
                                      : Library.playRadio(row.stationId, row.name, row.streamUrl)
            }

            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: eventPoint => row.openMenu(row, eventPoint.position.x, eventPoint.position.y)
            }

            Rectangle {
                id: cover

                x: 10
                anchors.verticalCenter: parent.verticalCenter
                width: 44
                height: 44
                radius: 6
                color: Theme.fill2

                Glyph {
                    anchors.centerIn: parent
                    visible: !row.playing
                    name: "music_note"
                    size: 20
                    color: Theme.text2
                }
            }

            Loader {
                anchors.centerIn: cover
                active: row.playing

                sourceComponent: LevelMeter {
                    color: Theme.tint
                }
            }

            Column {
                anchors.left: cover.right
                anchors.leftMargin: 12
                anchors.right: more.left
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2

                Text {
                    width: parent.width
                    text: row.name
                    color: row.playing ? Theme.tint : Theme.text
                    font.pixelSize: Theme.fs
                    font.weight: row.playing ? Font.DemiBold : Font.Medium
                    elide: Text.ElideRight
                }

                Text {
                    width: parent.width
                    visible: text !== ""
                    text: row.subtitle
                    color: Theme.text2
                    font.pixelSize: Theme.fsSmall
                    elide: Text.ElideRight
                }
            }

            IconButton {
                id: more

                anchors.right: parent.right
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                diameter: 30
                glyph: "more_horiz"
                tone: Theme.text2
                tip: qsTr("More")
                opacity: hover.hovered || menuLoader.active ? 1 : 0
                onClicked: row.openMenu(null)
            }

            Loader {
                id: menuLoader

                active: false
                sourceComponent: PopupMenu {
                    onClosed: menuLoader.active = false

                    Action {
                        text: row.playing && Player.playing ? qsTr("Pause") : qsTr("Play")
                        onTriggered: row.playing ? Player.togglePause()
                                                 : Library.playRadio(row.stationId, row.name, row.streamUrl)
                    }
                    Action {
                        text: qsTr("Open Website")
                        enabled: row.homePageUrl !== ""
                        onTriggered: Qt.openUrlExternally(row.homePageUrl)
                    }

                    MenuDivider {}

                    Action {
                        text: qsTr("Edit…")
                        onTriggered: stationDialog.edit(row.stationId, row.name, row.streamUrl, row.homePageUrl)
                    }
                    Action {
                        text: qsTr("Delete…")
                        onTriggered: {
                            const id = row.stationId
                            const name = row.name
                            Navigation.confirm(qsTr("Delete “%1”?").arg(name),
                                               qsTr("The station will be removed from the server."),
                                               qsTr("Delete"),
                                               () => Library.deleteRadioStation(id))
                        }
                    }
                }
            }
        }
    }

    WheelScroll {
        flickable: list
    }
}
