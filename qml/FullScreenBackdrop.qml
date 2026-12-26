pragma ComponentBehavior: Bound

import QtQuick
import Legato

// Full-screen blurred artwork backdrop (docs/design.md, "Full-screen player").
// Requests a small pre-blurred cover from CoverProvider (?blur, reusing the 300px cache bucket)
// and composes four slowly drifting, rotating layers in one shader pass.
Item {
    id: root

    property string coverArt
    property int crossfadeMs: Theme.normalMs * 2
    property bool playing: false

    readonly property string wanted: coverArt !== "" && visible ? "image://cover/" + coverArt + "?blur" : ""
    readonly property bool ready: layers.ready
    readonly property bool hasTexture: layers.hasTexture
    readonly property bool fullyOpaque: layers.fullyOpaque

    property real phase: 0

    // Stops when hidden, paused, or with reduced motion: zero frames idle.
    FrameAnimation {
        running: root.visible && root.playing && root.hasTexture && Theme.animationsOn
        onTriggered: {
            const step = Math.min(frameTime, 0.1) * (2 * Math.PI / (Theme.backdropMs / 1000.0))
            root.phase = (root.phase + step) % (2 * Math.PI)
        }
    }

    CrossfadeLayers {
        id: layers

        anchors.fill: parent
        wanted: root.wanted
        crossfade: true
        crossfadeMs: root.crossfadeMs
        instantMs: 60
        fadeInMs: Theme.normalMs
        fadeEasing: Easing.InOutQuad

        layerComponent: Item {
            id: layer

            property alias source: image.source
            readonly property bool ready: image.status === Image.Ready

            function holds(url: string): bool {
                return String(image.source) === url
            }

            anchors.fill: parent
            opacity: 0
            visible: opacity > 0

            onReadyChanged: if (ready) Qt.callLater(layers.settle)

            Image {
                id: image

                anchors.fill: parent
                visible: false
                asynchronous: true
                retainWhileLoading: true
                smooth: true
                sourceSize: Qt.size(128, 128)
            }

            ShaderEffect {
                readonly property Image source: image
                readonly property size itemSize: Qt.size(width, height)
                readonly property size texSize: image.implicitWidth > 0 && image.implicitHeight > 0
                                                ? Qt.size(image.implicitWidth, image.implicitHeight)
                                                : Qt.size(128, 128)
                readonly property real phase: root.phase

                anchors.fill: parent
                fragmentShader: "qrc:/qt/qml/Legato/shaders/backdrop.frag.qsb"
            }
        }
    }
}
