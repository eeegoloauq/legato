pragma ComponentBehavior: Bound

import QtQuick
import Legato

// Full-screen blurred artwork backdrop (docs/design.md, "Full-screen player").
// Requests a small pre-blurred cover from CoverProvider (?blur, reusing the 300px cache bucket)
// and composes four slowly drifting, rotating layers in one shader pass. Crossfades between
// songs smoothly with the same front/back/frozen pattern as RoundedImage, and releases textures
// and stops its animation whenever hidden or paused.
Item {
    id: root

    property string coverArt
    property int crossfadeMs: Theme.normalMs * 2
    property bool playing: false

    readonly property string wanted: coverArt !== "" && visible ? "image://cover/" + coverArt + "?blur" : ""
    readonly property bool ready: front.ready && front.holds(wanted)
    readonly property bool hasTexture: front.opacity > 0
                                       || (back !== null && back.opacity > 0)
                                       || (frozen !== null && frozen.opacity > 0)
    readonly property bool fullyOpaque: front.opacity >= 1

    property real phase: 0
    property double asked: 0
    property Layer front: first
    property Layer frozen: null
    readonly property Layer back: [first, second.item as Layer, third.item as Layer].find(layer => layer && layer !== front && layer !== frozen) ?? null

    function release(layer) {
        if (!layer)
            return
        layer.opacity = 0
        layer.source = ""
    }

    function settle() {
        if (wanted === "") {
            fade.stop()
            release(front)
            release(back)
            release(frozen)
            frozen = null
            return
        }
        if (front.opacity === 0) {
            release(frozen)
            frozen = null
            if (back && !back.holds(""))
                release(back)
            if (!front.holds(wanted)) {
                fade.stop()
                front.opacity = 0
                asked = Date.now()
                front.source = wanted
            }
            if (front.ready && front.opacity === 0) {
                if (Date.now() - asked < 60)
                    front.opacity = 1
                else
                    show(front, Theme.normalMs)
            }
            return
        }
        if (front.holds(wanted)) {
            if (fade.target === back)
                fade.stop()
            release(back)
            release(frozen)
            frozen = null
            return
        }
        if (!back)
            return
        if (!back.holds(wanted)) {
            if (fade.target === back)
                fade.stop()
            if (back.opacity > 0 && third.item) {
                release(frozen)
                frozen = back
                frozen.z = 1
            }
            back.opacity = 0
            back.source = wanted
        }
        if (back.ready && back.opacity === 0) {
            back.z = 2
            front.z = 0
            show(back, crossfadeMs)
        }
    }

    function show(layer, duration) {
        fade.stop()
        fade.target = layer
        fade.duration = duration
        if (Theme.animationsOn) {
            fade.restart()
        } else {
            layer.opacity = 1
            fade.finished()
        }
    }

    onWantedChanged: Qt.callLater(settle)
    Component.onCompleted: settle()

    // Stops when hidden, paused, or with reduced motion: zero frames idle.
    FrameAnimation {
        running: root.visible && root.playing && root.hasTexture && Theme.animationsOn
        onTriggered: {
            const step = Math.min(frameTime, 0.1) * (2 * Math.PI / (Theme.backdropMs / 1000.0))
            root.phase = (root.phase + step) % (2 * Math.PI)
        }
    }

    component Layer: Item {
        id: layer

        property alias source: image.source
        readonly property bool ready: image.status === Image.Ready

        function holds(url: string): bool {
            return String(image.source) === url
        }

        anchors.fill: parent
        opacity: 0
        visible: opacity > 0

        onReadyChanged: if (ready) Qt.callLater(root.settle)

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

    Loader {
        id: third

        anchors.fill: parent
        z: item ? (item as Item).z : 0
        active: true
        sourceComponent: Layer {}
    }

    Layer {
        id: first
    }

    Loader {
        id: second

        anchors.fill: parent
        z: item ? (item as Item).z : 0
        active: true
        sourceComponent: Layer {}
    }

    NumberAnimation {
        id: fade

        property: "opacity"
        from: 0
        to: 1
        easing.type: Easing.InOutQuad

        onFinished: {
            const layer = target as Layer
            if (layer && layer !== root.front) {
                const old = root.front
                const frozen = root.frozen
                root.frozen = null
                root.front = layer
                root.release(old)
                root.release(frozen)
            }
        }
    }
}
