#include "smtc.h"

#include "coverstore.h"
#include "player.h"

#include <QCoreApplication>
#include <QFile>
#include <QPointer>
#include <QWindow>

#include <algorithm>
#include <atomic>
#include <functional>

#include <windows.h>
#include <inspectable.h>
#include <objbase.h>
#include <roapi.h>
#include <shcore.h>
#include <winstring.h>

using namespace Qt::Literals::StringLiterals;

namespace legato {

namespace {

struct TimeSpan
{
    INT64 duration; // in 100 ns
};

struct Token
{
    INT64 value;
};

constexpr GUID IID_Interop{0xddb0472d, 0xc911, 0x4a1f, {0x86, 0xd9, 0xdc, 0x3d, 0x71, 0xa9, 0x5f, 0x5a}};
constexpr GUID IID_Controls{0x99fa3ff4, 0x1742, 0x42a6, {0x90, 0x2e, 0x08, 0x7d, 0x41, 0xf9, 0x65, 0xec}};
constexpr GUID IID_Controls2{0xea98d2f6, 0x7f3c, 0x4af2, {0xa5, 0x86, 0x72, 0x88, 0x98, 0x08, 0xef, 0xb1}};
constexpr GUID IID_MusicProperties2{0x00368462, 0x97d3, 0x44b9, {0xb0, 0x0f, 0x00, 0x8a, 0xfc, 0xef, 0xaf, 0x18}};
constexpr GUID IID_ButtonArgs{0xb7f47116, 0xa56f, 0x4dc8, {0x9e, 0x11, 0x92, 0x03, 0x1f, 0x4a, 0x87, 0xc2}};
constexpr GUID IID_PositionArgs{0xb4493f88, 0xeb28, 0x4961, {0x9c, 0x14, 0x33, 0x5e, 0x44, 0xf3, 0xe1, 0x25}};
constexpr GUID IID_ShuffleArgs{0x49b593fe, 0x4fd0, 0x4666, {0xa3, 0x14, 0xc0, 0xe0, 0x19, 0x40, 0xd3, 0x02}};
constexpr GUID IID_RepeatArgs{0xea137efa, 0xd852, 0x438e, {0x88, 0x2c, 0xc9, 0x90, 0x10, 0x9a, 0x78, 0xf4}};
constexpr GUID IID_Timeline{0x5125316a, 0xc3a2, 0x475b, {0x85, 0x07, 0x93, 0x53, 0x4d, 0xc8, 0x8f, 0x15}};
constexpr GUID IID_StreamReferenceStatics{0x857309dc, 0x3fbf, 0x4e7d, {0x98, 0x6f, 0xef, 0x3b, 0x1a, 0x07, 0xa9, 0x64}};
constexpr GUID IID_RandomAccessStream{0x905a0fe1, 0xbc53, 0x11df, {0x8c, 0x49, 0x00, 0x1e, 0x4f, 0xc6, 0x86, 0xda}};
constexpr GUID IID_Agile{0x94ea2b94, 0xe9cc, 0x49e0, {0xc0, 0xff, 0xee, 0x64, 0xca, 0x8f, 0x5b, 0x90}};
// TypedEventHandler<SystemMediaTransportControls, ...>: parameterized interfaces, whose ids are
// worked out from their type signature (UUID v5 in the WinRT namespace), as MIDL does.
constexpr GUID IID_ButtonHandler{0x0557e996, 0x7b23, 0x5bae, {0xaa, 0x81, 0xea, 0x0d, 0x67, 0x11, 0x43, 0xa4}};
constexpr GUID IID_PositionHandler{0x44e34f15, 0xbdc0, 0x50a7, {0xac, 0xe4, 0x39, 0xe9, 0x1f, 0xb7, 0x53, 0xf1}};
constexpr GUID IID_ShuffleHandler{0x17ecea80, 0x27e4, 0x5dae, {0xab, 0xb4, 0xc8, 0x58, 0xad, 0x1c, 0x53, 0x07}};
constexpr GUID IID_RepeatHandler{0xa6214bde, 0x02d5, 0x55b3, {0xab, 0x0d, 0xc6, 0x03, 0x1b, 0xe7, 0x0d, 0xa1}};

// Windows.Media enums.
enum Status { Closed = 0, Stopped = 2, Playing = 3, Paused = 4 };
enum Button { PlayButton = 0, PauseButton = 1, StopButton = 2, NextButton = 6, PreviousButton = 7 };
enum RepeatMode { RepeatNone = 0, RepeatTrack = 1, RepeatList = 2 };
constexpr int MusicType = 1;

} // namespace

// The Windows.Media interfaces legato uses, as the Windows metadata lays them out: MinGW's headers
// (mingw-w64 11, Qt's MinGW 13.1) do not have them. Each interface lists its methods in order up to
// the last one called; a method declared out of order calls the wrong one. Parameters legato never
// passes are void pointers.
//
// Not in the anonymous namespace: with internal linkage GCC assumes no class can implement these
// pure virtual methods, devirtualizes calls to __cxa_pure_virtual and MinGW's PE linker turns the
// unresolved call into 0x100000000, which crashes on startup.

struct IInterop : IInspectable
{
    virtual HRESULT STDMETHODCALLTYPE GetForWindow(HWND window, REFIID riid, void **controls) = 0;
};

struct IMusicProperties : IInspectable
{
    virtual HRESULT STDMETHODCALLTYPE get_Title(HSTRING *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Title(HSTRING) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_AlbumArtist(HSTRING *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_AlbumArtist(HSTRING) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Artist(HSTRING *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Artist(HSTRING) = 0;
};

struct IMusicProperties2 : IInspectable
{
    virtual HRESULT STDMETHODCALLTYPE get_AlbumTitle(HSTRING *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_AlbumTitle(HSTRING) = 0;
};

struct IDisplayUpdater : IInspectable
{
    virtual HRESULT STDMETHODCALLTYPE get_Type(int *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Type(int) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_AppMediaId(HSTRING *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_AppMediaId(HSTRING) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Thumbnail(IUnknown **) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Thumbnail(IUnknown *) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_MusicProperties(IMusicProperties **) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_VideoProperties(void **) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_ImageProperties(void **) = 0;
    virtual HRESULT STDMETHODCALLTYPE CopyFromFileAsync(int, void *, void **) = 0;
    virtual HRESULT STDMETHODCALLTYPE ClearAll() = 0;
    virtual HRESULT STDMETHODCALLTYPE Update() = 0;
};

struct IControls : IInspectable
{
    virtual HRESULT STDMETHODCALLTYPE get_PlaybackStatus(int *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_PlaybackStatus(int) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_DisplayUpdater(IDisplayUpdater **) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_SoundLevel(int *) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsEnabled(boolean *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsEnabled(boolean) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsPlayEnabled(boolean *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsPlayEnabled(boolean) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsStopEnabled(boolean *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsStopEnabled(boolean) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsPauseEnabled(boolean *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsPauseEnabled(boolean) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsRecordEnabled(boolean *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsRecordEnabled(boolean) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsFastForwardEnabled(boolean *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsFastForwardEnabled(boolean) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsRewindEnabled(boolean *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsRewindEnabled(boolean) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsPreviousEnabled(boolean *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsPreviousEnabled(boolean) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsNextEnabled(boolean *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsNextEnabled(boolean) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsChannelUpEnabled(boolean *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsChannelUpEnabled(boolean) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsChannelDownEnabled(boolean *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsChannelDownEnabled(boolean) = 0;
    virtual HRESULT STDMETHODCALLTYPE add_ButtonPressed(IUnknown *handler, Token *token) = 0;
    virtual HRESULT STDMETHODCALLTYPE remove_ButtonPressed(Token token) = 0;
};

struct ITimeline : IInspectable
{
    virtual HRESULT STDMETHODCALLTYPE get_StartTime(TimeSpan *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_StartTime(TimeSpan) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_EndTime(TimeSpan *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_EndTime(TimeSpan) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_MinSeekTime(TimeSpan *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_MinSeekTime(TimeSpan) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_MaxSeekTime(TimeSpan *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_MaxSeekTime(TimeSpan) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Position(TimeSpan *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Position(TimeSpan) = 0;
};

struct IControls2 : IInspectable
{
    virtual HRESULT STDMETHODCALLTYPE get_AutoRepeatMode(int *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_AutoRepeatMode(int) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_ShuffleEnabled(boolean *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_ShuffleEnabled(boolean) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_PlaybackRate(double *) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_PlaybackRate(double) = 0;
    virtual HRESULT STDMETHODCALLTYPE UpdateTimelineProperties(ITimeline *) = 0;
    virtual HRESULT STDMETHODCALLTYPE add_PlaybackPositionChangeRequested(IUnknown *, Token *) = 0;
    virtual HRESULT STDMETHODCALLTYPE remove_PlaybackPositionChangeRequested(Token) = 0;
    virtual HRESULT STDMETHODCALLTYPE add_PlaybackRateChangeRequested(IUnknown *, Token *) = 0;
    virtual HRESULT STDMETHODCALLTYPE remove_PlaybackRateChangeRequested(Token) = 0;
    virtual HRESULT STDMETHODCALLTYPE add_ShuffleEnabledChangeRequested(IUnknown *, Token *) = 0;
    virtual HRESULT STDMETHODCALLTYPE remove_ShuffleEnabledChangeRequested(Token) = 0;
    virtual HRESULT STDMETHODCALLTYPE add_AutoRepeatModeChangeRequested(IUnknown *, Token *) = 0;
    virtual HRESULT STDMETHODCALLTYPE remove_AutoRepeatModeChangeRequested(Token) = 0;
};

struct IButtonArgs : IInspectable
{
    virtual HRESULT STDMETHODCALLTYPE get_Button(int *) = 0;
};

struct IPositionArgs : IInspectable
{
    virtual HRESULT STDMETHODCALLTYPE get_RequestedPlaybackPosition(TimeSpan *) = 0;
};

struct IShuffleArgs : IInspectable
{
    virtual HRESULT STDMETHODCALLTYPE get_RequestedShuffleEnabled(boolean *) = 0;
};

struct IRepeatArgs : IInspectable
{
    virtual HRESULT STDMETHODCALLTYPE get_RequestedAutoRepeatMode(int *) = 0;
};

struct IStreamReferenceStatics : IInspectable
{
    virtual HRESULT STDMETHODCALLTYPE CreateFromFile(void *, IUnknown **) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateFromUri(void *, IUnknown **) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateFromStream(IUnknown *stream, IUnknown **reference) = 0;
};

namespace {

// An owned COM reference.
template <typename T>
class Com
{
public:
    Com() = default;
    Com(const Com &) = delete;
    Com &operator=(const Com &) = delete;
    ~Com() { reset(); }

    T *get() const { return m_p; }
    T *operator->() const { return m_p; }
    explicit operator bool() const { return m_p != nullptr; }
    T **put()
    {
        reset();
        return &m_p;
    }
    void **putVoid() { return reinterpret_cast<void **>(put()); }
    void reset()
    {
        if (m_p)
            m_p->Release();
        m_p = nullptr;
    }

private:
    T *m_p = nullptr;
};

class HString
{
public:
    explicit HString(const QString &text)
    {
        WindowsCreateString(reinterpret_cast<LPCWSTR>(text.utf16()), UINT32(text.size()), &m_h);
    }
    HString(const HString &) = delete;
    HString &operator=(const HString &) = delete;
    ~HString() { WindowsDeleteString(m_h); }
    operator HSTRING() const { return m_h; }

private:
    HSTRING m_h = nullptr;
};

// A TypedEventHandler: IUnknown and Invoke, called on a thread of Windows' pool. Agile, so Windows
// calls it from there rather than marshalling to the thread that made it.
class Handler final : public IUnknown
{
public:
    using Invoke = std::function<void(IInspectable *args)>;

    Handler(const GUID &iid, Invoke invoke)
        : m_iid(iid)
        , m_invoke(std::move(invoke))
    {
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **out) override
    {
        if (IsEqualGUID(riid, IID_IUnknown) || IsEqualGUID(riid, m_iid) || IsEqualGUID(riid, IID_Agile)) {
            AddRef();
            *out = this;
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++m_refs; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG left = --m_refs;
        if (left == 0)
            delete this;
        return left;
    }
    // The fourth slot, after IUnknown's: no virtual destructor may come before it.
    virtual HRESULT STDMETHODCALLTYPE invoke(IInspectable *, IInspectable *args)
    {
        m_invoke(args);
        return S_OK;
    }

private:
    ~Handler() = default;

    std::atomic<ULONG> m_refs{1};
    GUID m_iid;
    Invoke m_invoke;
};

INT64 ticks(double seconds)
{
    return INT64(std::max(0.0, seconds) * 1e7);
}

template <typename T>
bool activationFactory(const wchar_t *name, const GUID &iid, Com<T> &out)
{
    const HString id(QString::fromWCharArray(name));
    return SUCCEEDED(RoGetActivationFactory(id, iid, out.putVoid()));
}

// The cover as a stream Windows reads when it shows it, from memory: the cached file may be trimmed.
bool thumbnail(const QString &file, IStreamReferenceStatics *statics, Com<IUnknown> &out)
{
    QFile in(file);
    if (!in.open(QIODevice::ReadOnly))
        return false;
    const QByteArray data = in.readAll();
    if (data.isEmpty())
        return false;
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, SIZE_T(data.size()));
    if (!memory)
        return false;
    if (void *bytes = GlobalLock(memory)) {
        memcpy(bytes, data.constData(), size_t(data.size()));
        GlobalUnlock(memory);
    }
    Com<IStream> stream;
    // The stream frees the memory with itself.
    if (FAILED(CreateStreamOnHGlobal(memory, TRUE, stream.put()))) {
        GlobalFree(memory);
        return false;
    }
    Com<IUnknown> randomAccess;
    if (FAILED(CreateRandomAccessStreamOverStream(stream.get(), BSOS_DEFAULT, IID_RandomAccessStream,
                                                  randomAccess.putVoid())))
        return false;
    return SUCCEEDED(statics->CreateFromStream(randomAccess.get(), out.put()));
}

// The size Player loads for its palette, so the file is usually there already, as for MPRIS.
constexpr int ArtSize = 300;

} // namespace

struct Smtc::Native
{
    Com<IControls> controls;
    Com<IControls2> controls2;
    Com<IDisplayUpdater> display;
    Com<IStreamReferenceStatics> streams;
    Token button{}, position{}, shuffle{}, repeat{};
    // What the controls were last told, to write only what changed.
    int status = -1;
    int buttons = -1;
    int repeatMode = -1;
    int shuffleOn = -1;
};

Smtc::Smtc(Player *player, CoverStore *covers, QWindow *window, QObject *parent)
    : QObject(parent)
    , m_player(player)
    , m_covers(covers)
    , m_native(std::make_unique<Native>())
{
    Native &n = *m_native;
    Com<IInterop> interop;
    if (!window || !activationFactory(L"Windows.Media.SystemMediaTransportControls", IID_Interop, interop)
        || FAILED(interop->GetForWindow(reinterpret_cast<HWND>(window->winId()), IID_Controls,
                                        n.controls.putVoid()))) {
        qWarning("smtc: Windows gave no media controls for the window");
        n.controls.reset();
        return;
    }
    n.controls->QueryInterface(IID_Controls2, n.controls2.putVoid());
    n.controls->get_DisplayUpdater(n.display.put());
    activationFactory(L"Windows.Storage.Streams.RandomAccessStreamReference", IID_StreamReferenceStatics,
                      n.streams);

    // Handlers run on Windows' threads: they read what they need there, while the arguments live,
    // and hand it to legato's thread. A Smtc gone by then gets nothing.
    QPointer<Smtc> self(this);
    auto post = [self](std::function<void(Smtc *)> call) {
        QMetaObject::invokeMethod(QCoreApplication::instance(), [self, call] {
            if (self)
                call(self);
        }, Qt::QueuedConnection);
    };
    auto add = [](const GUID &iid, Handler::Invoke invoke, auto adder) {
        auto *handler = new Handler(iid, std::move(invoke));
        adder(handler);
        handler->Release();
    };
    add(IID_ButtonHandler, [post](IInspectable *args) {
        Com<IButtonArgs> pressed;
        int button = -1;
        if (SUCCEEDED(args->QueryInterface(IID_ButtonArgs, pressed.putVoid())) && SUCCEEDED(pressed->get_Button(&button)))
            post([button](Smtc *smtc) { smtc->pressed(button); });
    }, [&n](IUnknown *h) { n.controls->add_ButtonPressed(h, &n.button); });
    if (n.controls2) {
        add(IID_PositionHandler, [post](IInspectable *args) {
            Com<IPositionArgs> request;
            TimeSpan at{};
            if (SUCCEEDED(args->QueryInterface(IID_PositionArgs, request.putVoid()))
                && SUCCEEDED(request->get_RequestedPlaybackPosition(&at)))
                post([at](Smtc *smtc) { smtc->seekRequested(at.duration / 1e7); });
        }, [&n](IUnknown *h) { n.controls2->add_PlaybackPositionChangeRequested(h, &n.position); });
        add(IID_ShuffleHandler, [post](IInspectable *args) {
            Com<IShuffleArgs> request;
            boolean on = 0;
            if (SUCCEEDED(args->QueryInterface(IID_ShuffleArgs, request.putVoid()))
                && SUCCEEDED(request->get_RequestedShuffleEnabled(&on)))
                post([on](Smtc *smtc) { smtc->m_player->setShuffle(on); });
        }, [&n](IUnknown *h) { n.controls2->add_ShuffleEnabledChangeRequested(h, &n.shuffle); });
        add(IID_RepeatHandler, [post](IInspectable *args) {
            Com<IRepeatArgs> request;
            int mode = 0;
            if (SUCCEEDED(args->QueryInterface(IID_RepeatArgs, request.putVoid()))
                && SUCCEEDED(request->get_RequestedAutoRepeatMode(&mode)))
                post([mode](Smtc *smtc) { smtc->repeatRequested(mode); });
        }, [&n](IUnknown *h) { n.controls2->add_AutoRepeatModeChangeRequested(h, &n.repeat); });
    }

    for (auto signal : {&Player::playingChanged, &Player::shuffleChanged, &Player::repeatChanged})
        connect(player, signal, this, &Smtc::schedule);
    for (auto signal : {&Player::playingChanged, &Player::seeked}) {
        connect(player, signal, this, [this] {
            m_timelineDirty = true;
            schedule();
        });
    }
    connect(player, &Player::songChanged, this, [this] {
        updateArt();
        m_displayDirty = true;
        m_timelineDirty = true;
        schedule();
    });
    updateArt();
    flush();
}

Smtc::~Smtc()
{
    Native &n = *m_native;
    if (!n.controls)
        return;
    n.controls->remove_ButtonPressed(n.button);
    if (n.controls2) {
        n.controls2->remove_PlaybackPositionChangeRequested(n.position);
        n.controls2->remove_ShuffleEnabledChangeRequested(n.shuffle);
        n.controls2->remove_AutoRepeatModeChangeRequested(n.repeat);
    }
    // The flyout goes with legato rather than showing a song nothing plays.
    if (n.display)
        n.display->ClearAll();
    n.controls->put_IsEnabled(false);
}

bool Smtc::registered() const
{
    return bool(m_native->controls);
}

void Smtc::updateArt()
{
    const QString cover = m_player->coverArt();
    if (cover == m_artFor)
        return;
    m_artFor = cover;
    m_artFile.clear();
    if (cover.isEmpty() || !m_covers)
        return;
    m_artFile = m_covers->cachedFile(cover, ArtSize);
    if (!m_artFile.isEmpty())
        return;
    // Not on disk yet: the song goes out without a picture, which follows when it arrives.
    QPointer<Smtc> self(this);
    m_covers->load(cover, ArtSize, nullptr, [self, cover](const QByteArray &, const QString &error) {
        if (!error.isEmpty() || !self)
            return;
        QMetaObject::invokeMethod(self, [self, cover] {
            if (!self || self->m_artFor != cover)
                return;
            self->m_artFile = self->m_covers->cachedFile(cover, ArtSize);
            if (!self->m_artFile.isEmpty()) {
                self->m_displayDirty = true;
                self->schedule();
            }
        }, Qt::QueuedConnection);
    });
}

void Smtc::schedule()
{
    if (m_flushQueued || !registered())
        return;
    m_flushQueued = true;
    QMetaObject::invokeMethod(this, &Smtc::flush, Qt::QueuedConnection);
}

void Smtc::flush()
{
    m_flushQueued = false;
    Native &n = *m_native;
    if (!n.controls)
        return;
    const bool hasSong = m_player->hasSong();

    const int status = !hasSong ? Closed : m_player->playing() ? Playing : Paused;
    if (status != n.status) {
        n.status = status;
        n.controls->put_PlaybackStatus(status);
    }
    if (int(hasSong) != n.buttons) {
        n.buttons = hasSong;
        // Without a song the controls go: there is nothing to play.
        n.controls->put_IsEnabled(hasSong);
        n.controls->put_IsPlayEnabled(hasSong);
        n.controls->put_IsPauseEnabled(hasSong);
        n.controls->put_IsStopEnabled(hasSong);
        n.controls->put_IsNextEnabled(hasSong);
        n.controls->put_IsPreviousEnabled(hasSong);
    }

    if (n.controls2) {
        const int repeat = m_player->repeat() == 1 ? RepeatList : m_player->repeat() == 2 ? RepeatTrack : RepeatNone;
        if (repeat != n.repeatMode) {
            n.repeatMode = repeat;
            n.controls2->put_AutoRepeatMode(repeat);
        }
        if (int(m_player->shuffle()) != n.shuffleOn) {
            n.shuffleOn = m_player->shuffle();
            n.controls2->put_ShuffleEnabled(m_player->shuffle());
        }
    }

    if (m_displayDirty && n.display) {
        m_displayDirty = false;
        if (!hasSong) {
            n.display->ClearAll();
        } else {
            n.display->put_Type(MusicType);
            Com<IMusicProperties> music;
            if (SUCCEEDED(n.display->get_MusicProperties(music.put())) && music) {
                QStringList artists;
                for (const QVariant &artist : m_player->artists())
                    artists.append(artist.toMap().value(u"name"_s).toString());
                const QString artist = artists.isEmpty() ? m_player->artist() : artists.join(u", "_s);
                music->put_Title(HString(m_player->title()));
                music->put_Artist(HString(artist));
                Com<IMusicProperties2> music2;
                if (SUCCEEDED(music->QueryInterface(IID_MusicProperties2, music2.putVoid())))
                    music2->put_AlbumTitle(HString(m_player->album()));
            }
            Com<IUnknown> art;
            if (!m_artFile.isEmpty() && n.streams && thumbnail(m_artFile, n.streams.get(), art))
                n.display->put_Thumbnail(art.get());
            else
                n.display->put_Thumbnail(nullptr);
        }
        n.display->Update();
    }

    if (m_timelineDirty && n.controls2 && hasSong) {
        m_timelineDirty = false;
        Com<IInspectable> instance;
        Com<ITimeline> timeline;
        const HString id(u"Windows.Media.SystemMediaTransportControlsTimelineProperties"_s);
        if (SUCCEEDED(RoActivateInstance(id, instance.put()))
            && SUCCEEDED(instance->QueryInterface(IID_Timeline, timeline.putVoid()))) {
            const INT64 end = ticks(m_player->duration());
            timeline->put_StartTime({0});
            timeline->put_EndTime({end});
            timeline->put_MinSeekTime({0});
            timeline->put_MaxSeekTime({end});
            timeline->put_Position({std::min(ticks(m_player->position()), end)});
            n.controls2->UpdateTimelineProperties(timeline.get());
        }
    }
}

// As MPRIS's: legato has no stopped state with a song, so Stop pauses and goes back to the start.
void Smtc::pressed(int button)
{
    switch (button) {
    case PlayButton:
        if (!m_player->playing())
            m_player->togglePause();
        break;
    case PauseButton:
        if (m_player->playing())
            m_player->togglePause();
        break;
    case StopButton:
        if (m_player->playing())
            m_player->togglePause();
        m_player->seek(0);
        break;
    case NextButton:
        m_player->next();
        break;
    case PreviousButton:
        m_player->previous();
        break;
    default:
        break;
    }
}

void Smtc::seekRequested(double seconds)
{
    if (!m_player->hasSong() || seconds < 0 || seconds > m_player->duration())
        return;
    m_player->seek(seconds);
}

void Smtc::repeatRequested(int mode)
{
    m_player->setRepeat(mode == RepeatList ? 1 : mode == RepeatTrack ? 2 : 0);
}

} // namespace legato
