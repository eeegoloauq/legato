# Roadmap

## Next

- A web demo to try in the browser
- Window snapping and shadow on Windows (SMTC media keys wired)
- An endless Instant Mix
- Streaming quality setting for slow connections
- Flatpak on Flathub
- macOS
- Android (shared `src/core`, `libmpv-android`, Foreground Service + MediaSession, touch shell)

## Later

- Beat-matched crossfade and DJ-style cue points
- Optional Replay / listening milestones via companion `music-bot` `/api/rewind` JSON API (same-origin behind reverse proxy with Bearer token; visual scope — full Replay view vs milestones — TBD)

## Not planned

- Offline downloads, equalizer, visualizer, tray icon
- Merged libraries, transcoding
- Volume leveling: gain tags are too often wrong
- Song change notifications: media controls already show the song

Details behind these plans: [design notes](design.md#planned-work).
