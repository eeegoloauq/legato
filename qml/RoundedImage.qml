pragma ComponentBehavior: Bound

import QtQuick
import Legato

// A cover with rounded corners over a placeholder color. The image is decoded off the GUI thread at
// the size shown, in size steps; a new size keeps the old picture until the new one is decoded, so
// resizing the window never blanks a cover.
Item {
    id: root

    property string coverArt
    property real radius: Theme.radiusArt
    property color placeholder: Theme.fill2
    property bool crossfade: false
    // How long a crossfade takes; read when it starts.
    property int crossfadeMs: Theme.normalMs

    // Hidden, it lets go of its cover (a page parked in the history, a closed popup): Qt keeps
    // the decoded copy and the texture for as long as an Image holds them.
    readonly property string wanted: coverArt !== "" && visible ? "image://cover/" + coverArt : ""
    readonly property bool ready: layers.ready
    readonly property int step: 50

    Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: root.placeholder
        visible: !layers.fullyOpaque && (!layers.back || layers.back.opacity < 1)
    }

    CrossfadeLayers {
        id: layers

        anchors.fill: parent
        wanted: root.wanted
        crossfade: root.crossfade
        crossfadeMs: root.crossfadeMs
        instantMs: 40
        fadeInMs: Theme.fastMs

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
                sourceSize: {
                    const px = Math.ceil(Math.max(width, height) * Screen.devicePixelRatio / root.step) * root.step
                    return Qt.size(px, px)
                }
            }

            ShaderEffect {
                readonly property Image source: image
                readonly property size itemSize: Qt.size(width, height)
                readonly property real radius: root.radius
                readonly property real dpr: Screen.devicePixelRatio

                anchors.fill: parent
                fragmentShader: "qrc:/qt/qml/Legato/shaders/rounded.frag.qsb"
            }
        }
    }
}
