pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Legato

// Internet radio stations configured on the active Subsonic/Navidrome server.
ContentPage {
    id: page

    route: ({ page: "radio" })
    title: qsTr("Radio")
    flickable: list

    Component.onCompleted: Library.loadRadioStations()

    ListView {
        id: list

        anchors.fill: parent
        topMargin: Theme.headerHeight
        bottomMargin: Theme.barHeight + 56
        leftMargin: Theme.sideMargin(width)
        rightMargin: Theme.sideMargin(width)
        boundsBehavior: Flickable.StopAtBounds
        model: Library.radioStations

        header: Column {
            width: list.width - list.leftMargin - list.rightMargin

            PageHeading {
                text: page.title

                PushButton {
                    anchors.verticalCenter: parent.verticalCenter
                    glyph: "refresh"
                    text: qsTr("Refresh")
                    onClicked: Library.loadRadioStations()
                }
            }

            Text {
                width: Math.min(parent.width, 640)
                visible: Library.radioError !== "" || (!Library.radioLoading && Library.radioStations.count === 0)
                text: Library.radioError !== ""
                      ? qsTr("Could not load radio stations: %1").arg(Library.radioError)
                      : qsTr("No radio stations configured yet. Add stations in your server's web interface under Internet Radio.")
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

            width: list.width - list.leftMargin - list.rightMargin
            height: 56

            Rectangle {
                anchors.fill: parent
                radius: Theme.radiusSmall
                color: row.playing || hover.hovered ? Theme.fill : "transparent"
            }

            HoverHandler { id: hover }

            TapHandler {
                onTapped: row.playing ? Player.togglePause() : Library.playRadio(row.stationId)
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 10
                spacing: 14

                Rectangle {
                    Layout.preferredWidth: 36
                    Layout.preferredHeight: 36
                    radius: Theme.radiusSmall
                    color: row.playing ? Theme.tint : Theme.fill2

                    Glyph {
                        anchors.centerIn: parent
                        name: row.playing && Player.playing ? "pause" : "radio"
                        size: 18
                        color: row.playing ? (Theme.dark ? "#101010" : "#ffffff") : Theme.text
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Text {
                        Layout.fillWidth: true
                        text: row.name
                        color: row.playing ? Theme.tint : Theme.text
                        font.pixelSize: Theme.fs
                        font.weight: row.playing ? Font.DemiBold : Font.Medium
                        elide: Text.ElideRight
                    }

                    Text {
                        Layout.fillWidth: true
                        text: row.streamUrl
                        color: Theme.text2
                        font.pixelSize: Theme.fsSmall
                        elide: Text.ElideRight
                    }
                }

                IconButton {
                    visible: row.homePageUrl !== ""
                    glyph: "open_in_full"
                    glyphSize: 16
                    diameter: 30
                    tip: qsTr("Open station website")
                    onClicked: Qt.openUrlExternally(row.homePageUrl)
                }
            }
        }
    }

    WheelScroll {
        flickable: list
    }
}
