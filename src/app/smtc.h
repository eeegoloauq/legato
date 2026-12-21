// Windows' media controls (docs/architecture.md, "Desktop integration"): the media keys, the media
// flyout and the lock screen reach legato through SystemMediaTransportControls, as MPRIS does on
// Linux. Windows only.
//
// Changes are collected and written once per event loop turn, and only for what changed. The
// position goes out with the timeline when it jumps, plays or pauses, not on every tick: Windows
// runs it on from there while the status says Playing.
#pragma once

#include <QObject>
#include <QString>

#include <memory>

class QWindow;

namespace legato {

class CoverStore;
class Player;

class Smtc : public QObject
{
    Q_OBJECT
public:
    // `window` is the one Windows shows the controls for; it must have a native handle.
    Smtc(Player *player, CoverStore *covers, QWindow *window, QObject *parent = nullptr);
    ~Smtc() override;

    // Whether Windows gave legato its controls.
    bool registered() const;

private:
    struct Native;

    void schedule();
    void flush();
    void updateArt();
    // From the controls, on legato's thread.
    void pressed(int button);
    void seekRequested(double seconds);
    void repeatRequested(int mode);

    Player *m_player;
    CoverStore *m_covers;
    std::unique_ptr<Native> m_native;
    QString m_artFor;
    QString m_artFile;
    bool m_flushQueued = false;
    // The display (title, artist, album, cover) and the timeline need writing.
    bool m_displayDirty = true;
    bool m_timelineDirty = true;
};

} // namespace legato
