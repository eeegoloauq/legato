pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Templates as T
import Legato

// The current song's lyrics (docs/design.md, "Lyrics"), in the side panel and the full-screen
// player. Synced lyrics follow the song: the sung line is bright, earlier lines dimmer than later
// ones, a click on a line seeks there, and "• • •" stands for an instrumental gap. A wheel or drag
// stops the following for a few seconds so the viewer can read ahead.
Item {
    id: root

    property color textColor: Theme.text
    property int lineSize: 20
    property int gap: 14
    // Where the sung line rests, as a share of the height from the top.
    property real anchor: 1 / 3

    readonly property bool empty: Player.lyrics.count === 0
    // The line being sung (worked out in C++, so it changes only with the line).
    readonly property int current: Player.lyricsLine
    property double heldUntil: 0

    function follow(animated) {
        if (!visible || current < 0 || Date.now() < heldUntil)
            return
        const item = list.itemAtIndex(current)
        if (!item) {
            list.positionViewAtIndex(current, ListView.Center)
            return
        }
        const top = list.originY - list.topMargin
        const bottom = Math.max(top, list.originY + list.contentHeight + list.bottomMargin - list.height)
        const target = Math.max(top, Math.min(item.y - list.height * anchor, bottom))
        if (animated && Theme.animationsOn) {
            follower.to = target
            follower.restart()
        } else {
            list.contentY = target
        }
    }

    onCurrentChanged: follow(true)
    onVisibleChanged: if (visible) Qt.callLater(() => follow(false))
    onEmptyChanged: if (!empty) Qt.callLater(() => follow(false))
    Component.onCompleted: if (!empty) Qt.callLater(() => follow(false))

    ListView {
        id: list

        anchors.fill: parent
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        topMargin: 18
        bottomMargin: height * 0.5
        spacing: root.gap
        model: Player.lyrics
        onMovementStarted: {
            follower.stop()
            root.heldUntil = Date.now() + 4000
        }

        delegate: T.Button {
            id: line

            required property real time
            required property real endTime
            required property string lyric
            required property int index
            readonly property bool synced: time >= 0
            readonly property bool instrumental: lyric === ""

            width: list.width
            // Templates controls have no implicit size of their own.
            implicitHeight: implicitContentHeight + topPadding + bottomPadding
            enabled: synced
            focusPolicy: Qt.NoFocus
            hoverEnabled: true
            onClicked: {
                root.heldUntil = 0
                Player.seek(line.time)
            }

            contentItem: Item {
                implicitWidth: line.instrumental ? dots.implicitWidth : lyricText.implicitWidth
                implicitHeight: line.instrumental ? dots.height : lyricText.implicitHeight

                Text {
                    id: lyricText

                    anchors.left: parent.left
                    anchors.right: parent.right
                    visible: !line.instrumental
                    text: line.lyric
                    color: root.textColor
                    font.pixelSize: line.synced ? root.lineSize : Math.round(root.lineSize * 0.85)
                    font.weight: line.synced ? Font.Bold : Font.Medium
                    font.letterSpacing: -0.01 * root.lineSize
                    wrapMode: Text.Wrap
                    opacity: !line.synced ? 0.85
                        : line.index === root.current ? 1
                        : line.hovered ? 0.55
                        : line.index < root.current ? 0.38 : 0.28

                    Behavior on opacity {
                        enabled: root.visible
                        NumberAnimation { duration: Theme.normalMs }
                    }
                }

                // Instrumental break dots (Apple Music style): fill sequentially across the gap
                // with a gentle staggered breath, then swell slightly and collapse cleanly before
                // the next lyric line starts. Zero cost when inactive, paused, or hidden.
                Row {
                    id: dots

                    readonly property bool active: line.synced && line.index === root.current
                    readonly property bool live: active && Player.playing && root.visible && Theme.animationsOn
                    readonly property real gapDuration: line.endTime > line.time ? line.endTime - line.time : 0
                    readonly property real dotSize: Math.max(7, Math.round(root.lineSize * 0.42))
                    // Smooth clock synced to Player.position (+0.15 matches Player::updateLyricsLine).
                    property real clock: 0

                    visible: line.instrumental
                    height: Math.round(dotSize * 2.2)
                    spacing: Math.round(dotSize * 0.85)

                    function syncClock() {
                        clock = Math.max(0, (Player.position + 0.15) - line.time)
                    }

                    function smoothstep(a, b, x) {
                        const t = Math.max(0, Math.min(1, (x - a) / Math.max(0.0001, b - a)))
                        return t * t * (3 - 2 * t)
                    }

                    onActiveChanged: if (active) syncClock()
                    onLiveChanged: if (live) syncClock()

                    Connections {
                        target: dots.active ? Player : null

                        function onSeeked() {
                            dots.syncClock()
                        }

                        function onPositionChanged() {
                            const target = Math.max(0, (Player.position + 0.15) - line.time)
                            if (Math.abs(target - dots.clock) > 0.25)
                                dots.clock = target
                        }
                    }

                    FrameAnimation {
                        running: dots.live
                        onTriggered: {
                            const target = Math.max(0, (Player.position + 0.15) - line.time)
                            dots.clock = Math.min(dots.clock + Math.min(frameTime, 0.1), target + 0.35)
                        }
                    }

                    Repeater {
                        model: 3

                        delegate: Rectangle {
                            id: dot

                            required property int index

                            readonly property real exitDur: dots.gapDuration > 0
                                ? Math.min(0.78, Math.max(0.32, dots.gapDuration * 0.24)) : 0
                            readonly property real mainEnd: dots.gapDuration > 0
                                ? Math.max(0.01, dots.gapDuration - exitDur) : 0
                            readonly property real fill: dots.gapDuration > 0
                                ? dots.smoothstep(index / 3, (index + 1) / 3, dots.clock / mainEnd)
                                : (0.5 + 0.5 * Math.sin(dots.clock * 2.0 - index * 0.7))
                            readonly property real breath: Math.sin(dots.clock * 2.35 - index * 0.55)
                            // Staggered anticipation swell then collapse over the final exitDur seconds.
                            readonly property real exitT: dots.gapDuration > 0 && dots.clock > mainEnd
                                ? Math.max(0, Math.min(1, (dots.clock - mainEnd - index * 0.04) / Math.max(0.15, exitDur - 0.08)))
                                : 0
                            readonly property real exitScale: exitT <= 0 ? 1
                                : exitT < 0.28 ? 1 + 0.22 * dots.smoothstep(0, 0.28, exitT)
                                : 1.22 * (1 - Math.pow((exitT - 0.28) / 0.72, 2.2))
                            readonly property real exitOpacity: exitT <= 0.28 ? 1
                                : 1 - Math.pow((exitT - 0.28) / 0.72, 1.8)

                            anchors.verticalCenter: parent ? parent.verticalCenter : undefined
                            width: dots.dotSize
                            height: dots.dotSize
                            radius: dots.dotSize / 2
                            color: root.textColor
                            opacity: !dots.active
                                ? (line.index < root.current ? 0.22 : (line.hovered ? 0.55 : 0.28))
                                : (0.28 + 0.72 * fill) * exitOpacity
                            scale: !dots.active
                                ? 0.88
                                : (0.94 + 0.08 * fill + 0.06 * breath) * exitScale
                            transform: Translate {
                                y: dots.live ? -1.4 * dot.breath : 0
                            }
                        }
                    }
                }
            }

            background: Item {}

            HoverHandler {
                cursorShape: line.synced ? Qt.PointingHandCursor : Qt.ArrowCursor
            }
        }

        T.ScrollBar.vertical: Scroller { underHeader: false }
    }

    WheelScroll {
        flickable: list
        onMoved: {
            follower.stop()
            root.heldUntil = Date.now() + 4000
        }
    }

    NumberAnimation {
        id: follower

        target: list
        property: "contentY"
        duration: 420
        easing.type: Easing.OutCubic
    }
}
