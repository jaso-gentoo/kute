# kute

Music player for Linux and Windows, written in C++/Qt6/QML.

## Screenshots

<div align="center">
  <table>
    <tr>
      <td><img src="https://github.com/user-attachments/assets/fe491d22-f864-494a-86bf-2416f7b5cc07" width="300"/></td>
      <td><img src="https://github.com/user-attachments/assets/8e37b8b7-9990-4b83-9232-40836f11c4c4" width="300"/></td>
      <td><img src="https://github.com/user-attachments/assets/2bed1f19-18b1-4fdd-b6f5-137dc9e1dd3c" width="300"/></td>
    </tr>
    <tr>
      <td><img src="https://github.com/user-attachments/assets/5efbdf3a-27de-4174-8ffe-87b174f3f0b7" width="300"/></td>
      <td><img src="https://github.com/user-attachments/assets/2a3f55e5-2948-4dde-bfcb-da7da83e9c2e" width="300"/></td>
      <td><img src="https://github.com/user-attachments/assets/a70dac45-f35d-4327-af42-51b5db78adae" width="300"/></td>
    </tr>
  </table>
</div>

## System requirements

- **Linux**: glibc-based distros with glibc 2.35+ (Ubuntu 22.04+, Fedora 36+, Arch). Musl-based (Alpine, Void) not supported. No dependencies to install.
- **Windows**: Windows 10 or newer. The `.exe` is a portable binary.

## Keyboard shortcuts

### Playback

- `Space` - Play / pause
- `Up arrow ` / `Down arrow` - Previous track / Next track
- `Left arrow` / `Right arrow` - Seek backward / forward 3 seconds
- `Ctrl` + `Left arrow` / `Right arrow` - Increase / decrease volume
- `Ctrl` + `W` - Like / unlike the currently playing track
- `Middle-click` On a track - like / unlike

### Navigation

- `Ctrl` + `O` - Open music folder dialog
- `Ctrl` + `1` - **Home page**
- `Ctrl` + `2` - Browse (Artists / Albums / Playlists)
- `Ctrl` + `F` - Toggle search bar
- `Ctrl` + `Q` - Toggle **Now Playing** side panel
- `Ctrl` + `G` - Full screen track mode
- `Ctrl` + `E` - Toggle **Settings**
- `Ctrl` + `D` - Open **Lyrics** for the current track
- `Ctrl` + `X` - Open **Metadata editor** for the current track
- `Ctrl` + `Shift` + `E` - Toggle edit mode

### Inside windows

> Only active while the **Settings** / **Lyrics** / **Metadata editor** window is open:

- `Ctrl` + `S` - Save current edits (in the **Metadata editor** window)

### Context-sensitive

- `Esc` - To close **Settings** / **Lyrics** / **Metadata editor** window
- `Esc` - To close and clear search bar
- `Esc` - To return to **Browse page** from **Artists** / **Albums** / **Playlists** tabs

### Drag interactions

- Drag a track - **Home page** *(edit mode)* to reorder the library (only custom sorting style)
- Drag a playlist - **Browse page** -> **Playlists** *(edit mode)*. to reorder the playlist list
- Drag a track inside a playlist - **Playlist** *(edit mode)*. to reorder tracks in that playlist
- Click a playlist name - **Browse page** -> **Playlists** *(edit mode)* to Rename

## Configuration and cache

### Settings

- QSettings file — `~/.config/kute/kute.conf`
- **Window opacity** — adjustable slider at **Settings** → **Appearance** → **Window opacity** (30%–100%), stored as `ui/windowOpacity`

### Global

- Lyrics offsets — `~/.config/kute/offsets.json`

### Per-folder

kute stores playlists, liked tracks and custom sort order **per music folder**. Each folder gets its own set of files, named after a SHA-1 hash of the folder's absolute path — so switching between two libraries keeps their data separate.

- Playlists — `~/.config/kute/playlists/<sha1>.json`
- Liked tracks — `~/.config/kute/liked/<sha1>.json`
- Custom track order — `~/.config/kute/playlist_order/<sha1>.json`

### Other

- LRC files — `~/.config/kute/txts/`
- Cover / thumbnail caches — `~/.cache/kute/`
- Playlist cover thumbnails — `~/.cache/kute/kute/playlist_covers/`

### Matugen

Put a JSON file at `~/.config/kute/matugen/kute.json`. The file must exist before Matugen can be enabled in Settings — otherwise the toggle stays disabled.

Keys: `background`, `surface`, `onBackground`, `onSurface`, `primary`, `secondary`, `surfaceVariant`, `outline`.

`kute.json`
```json
{
  "background": "{{colors.background.default.hex}}",
  "surface": "{{colors.surface_container_low.default.hex}}",
  "surfaceVariant": "{{colors.surface_container_high.default.hex}}",
  "onBackground": "{{colors.on_background.default.hex}}",
  "onSurface": "{{colors.on_surface.default.hex}}",
  "onSurfaceVariant": "{{colors.on_surface_variant.default.hex}}",
  "primary": "{{colors.primary.default.hex}}",
  "primaryContainer": "{{colors.primary_container.default.hex}}",
  "secondary": "{{colors.secondary.default.hex}}",
  "secondaryFixedDim": "{{colors.secondary_fixed_dim.default.hex}}",
  "onSecondary": "{{colors.on_secondary.default.hex}}",
  "tertiary": "{{colors.tertiary.default.hex}}",
  "tertiaryContainer": "{{colors.tertiary_container.default.hex}}",
  "error": "{{colors.error.default.hex}}",
  "outline": "{{colors.outline.default.hex}}",
  "primaryFixedDim": "{{colors.primary_fixed_dim.default.hex}}"
}
