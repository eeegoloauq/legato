import QtQuick
import QtQuick.Controls.Basic
import Legato

// Context menu for the currently playing track, shared by PlayerBar and FullScreenPlayer.
PopupMenu {
    id: menu

    property bool showFavorite: false
    property bool showLyrics: false
    property string panel

    signal togglePanel(string which)

    readonly property Action favoriteAction: Action {
        text: Player.starred ? qsTr("Remove from Favorites") : qsTr("Add to Favorites")
        enabled: !Player.radio
        onTriggered: Library.toggleFavorite()
    }
    readonly property Action lyricsAction: Action {
        text: menu.panel === "lyrics" ? qsTr("Hide Lyrics") : qsTr("Show Lyrics")
        onTriggered: menu.togglePanel("lyrics")
    }

    Component.onCompleted: {
        if (showFavorite)
            insertAction(0, favoriteAction)
        if (showLyrics)
            insertAction(showFavorite ? 3 : 2, lyricsAction)
    }

    Action {
        text: qsTr("Instant Mix")
        enabled: Player.artists.length > 0
        onTriggered: Library.instantMixFromPlaying()
    }
    PlaylistSubmenu {
        kind: "song"
        itemId: Player.radio ? "" : Player.songId
        suggestion: Player.title
    }
    SleepTimerMenu {}

    MenuDivider {}

    Action {
        text: qsTr("Go to Album")
        enabled: Player.albumId !== ""
        onTriggered: Navigation.album(Player.albumId)
    }
    Action {
        text: qsTr("Go to Artist")
        enabled: Player.artists.length > 0
        onTriggered: Navigation.artist(Player.artists[0].id)
    }

    MenuDivider {}

    Action {
        text: qsTr("Get Info")
        enabled: !Player.radio
        onTriggered: Navigation.info("song", Player.songId)
    }
    Action {
        text: qsTr("Search on Spotify")
        onTriggered: Qt.openUrlExternally("https://open.spotify.com/search/"
                                          + encodeURIComponent(Player.artist + " " + Player.title))
    }
}
