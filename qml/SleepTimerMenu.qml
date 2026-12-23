import QtQuick
import QtQuick.Controls.Basic
import Legato

// Sleep timer submenu for the player bar and full-screen player menus.
PopupMenu {
    id: submenu

    readonly property bool active: Player.sleepRemaining > 0 || Player.sleepEndOfSong

    function formatRemaining(seconds) {
        const total = Math.max(0, seconds)
        const h = Math.floor(total / 3600)
        const m = Math.floor((total % 3600) / 60)
        const s = total % 60
        if (h > 0)
            return h + ":" + String(m).padStart(2, "0") + ":" + String(s).padStart(2, "0")
        return m + ":" + String(s).padStart(2, "0")
    }

    title: Player.sleepRemaining > 0
           ? qsTr("Sleep Timer · %1").arg(formatRemaining(Player.sleepRemaining))
           : (Player.sleepEndOfSong ? qsTr("Sleep Timer · End of Song") : qsTr("Sleep Timer"))

    Action {
        text: qsTr("15 minutes")
        onTriggered: Player.setSleepTimer(15)
    }
    Action {
        text: qsTr("30 minutes")
        onTriggered: Player.setSleepTimer(30)
    }
    Action {
        text: qsTr("45 minutes")
        onTriggered: Player.setSleepTimer(45)
    }
    Action {
        text: qsTr("60 minutes")
        onTriggered: Player.setSleepTimer(60)
    }
    Action {
        text: qsTr("End of Song")
        checkable: true
        checked: Player.sleepEndOfSong
        onTriggered: Player.sleepEndOfSong ? Player.cancelSleepTimer() : Player.setSleepEndOfSong()
    }

    MenuDivider {
        visible: submenu.active
        height: visible ? implicitHeight : 0
    }

    Action {
        text: qsTr("Cancel Timer")
        enabled: submenu.active
        onTriggered: Player.cancelSleepTimer()
    }
}
