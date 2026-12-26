pragma ComponentBehavior: Bound

import QtQuick
import Legato

// Three-layer crossfade state machine shared by RoundedImage and FullScreenBackdrop.
// `layerComponent` must instantiate an Item with:
//   property url source
//   readonly property bool ready
//   function holds(url: string): bool
Item {
    id: root

    property string wanted
    property bool crossfade: false
    property int crossfadeMs: Theme.normalMs
    // Ready within this many ms of requesting shows immediately without a fade-in.
    property int instantMs: 40
    property int fadeInMs: Theme.fastMs
    property int fadeEasing: Easing.Linear
    required property Component layerComponent

    readonly property bool ready: front !== null && front.ready && front.holds(wanted)
    readonly property bool hasTexture: (front !== null && front.opacity > 0)
                                       || (back !== null && back.opacity > 0)
                                       || (frozen !== null && frozen.opacity > 0)
    readonly property bool fullyOpaque: front !== null && front.opacity >= 1

    property double asked: 0
    property var front: null
    property var frozen: null
    readonly property var back: {
        const layers = [first.item, second.item, third.item]
        for (let i = 0; i < layers.length; ++i) {
            if (layers[i] && layers[i] !== front && layers[i] !== frozen)
                return layers[i]
        }
        return null
    }

    function release(layer) {
        if (!layer)
            return
        layer.opacity = 0
        layer.source = ""
    }

    function settle() {
        if (!front)
            return
        if (wanted === "") {
            fade.stop()
            release(front)
            release(back)
            release(frozen)
            frozen = null
            return
        }
        if (!crossfade || front.opacity === 0) {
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
                if (Date.now() - asked < instantMs)
                    front.opacity = 1
                else
                    show(front, fadeInMs)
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

    Loader {
        id: third

        anchors.fill: parent
        z: item ? (item as Item).z : 0
        active: root.crossfade
        sourceComponent: root.layerComponent
    }

    Loader {
        id: first

        anchors.fill: parent
        z: item ? (item as Item).z : 0
        active: true
        sourceComponent: root.layerComponent
        onLoaded: {
            root.front = item
            Qt.callLater(root.settle)
        }
    }

    Loader {
        id: second

        anchors.fill: parent
        z: item ? (item as Item).z : 0
        active: root.crossfade
        sourceComponent: root.layerComponent
    }

    NumberAnimation {
        id: fade

        property: "opacity"
        from: 0
        to: 1
        easing.type: root.fadeEasing

        onFinished: {
            const layer = target as Item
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
