## v1.7-rc2 — 2027-01-01

### Added
- **Starfall** visual effect with animated falling stars
  - Adjustable **Starfall** angle in **Settings** -> **Appearance**
  - Optional star bursts when stars touch the **PlayerBar**
  - Dark stars option for light themes
- **Changelog** page in the modal menu that displays release history directly from GitHub
- Adjusted **Chibi** positioning.
- Smooth **Chibi** animations for position changes, resizing and mirroring
- Crossfade transitions for **Chibi** appearance, disappearance and character changes

### Changed
- Visual effects settings now allow switching between **Snowfall** and **Starfall**
- **Chibi** companion and visual effects settings now smoothly expand and collapse when enabled or disabled
- **Snowfall** now smoothly fade out when disabled or switched

## v1.7-rc1 — 2027-01-01

### Added
- Chibi
  - More chibi characters:
    - Anko (not chibi yet)
    - Agnes
    - Shalltear
    - Frieren
    - Vivian
    - Chomusuke
    - Femme
    - Rize (not chibi yet)
  - Custom chibi upload
  - Chibi height/width
  - Chibi offset X/Y
  - Chibi Mirror X/Y
- Dark snow for light themes

### Changed
- Improved behavior and optimization of falling snow

## v1.7-rc0.1 — 2026-12-31

### Added
- Chibi Albedo on player bar

### Changed
- Now snowfall displays in modals menu opened

## v1.7-rc0 — 2026-12-31

# Happy new year!

### Added
- Track **Trim** ability in **Metadata View**
- Application version now displays in **Discord Rich Presence**
- Fulscreen mode for tracks `Ctrl`+ `G`

## v1.6-rc3 — 2026-12-30

### Added
- Clear cache button in **Settings**
- Youtube Music / Youtube / Both searching buttons in **Settings**
- **Qt.application.version** in **Sidebar**
- Song download cover button in **Discover**

### Fixed
- An issue where the scrollbar would start behaving incorrectly after loading a track/video from **Discover**
- Textfields focus now drops correctly when you clicking on free space to do it

## v1.6-rc2 — 2026-12-29

### Changed
- Youtube songs searching method

## v1.6-rc1 — 2026-12-26

### Changed
- Discord RPC style

### Fixed
- OpenGL render mode

## v1.6-rc0 — 2026-12-10

### Added
- Discover page with YouTube search.
- Ability to delete the currently selected track directly from the metadata editor.

### Fixed
- Fixed an issue where the track drop indicator could become detached from the cursor when dragging tracks from the bottom to the top of the Library list in edit mode.
- Fixed behavior of track/playlist drop indicator.

## v1.5-rc2 — 2026-12-09

### Changed
- Reworked Windows packaging. The application is now extracted only on the first launch or when its files need updating, significantly reducing startup time on subsequent launches.

## v1.5-rc1 — 2026-11-13

### Added
- Hide header toggle in Settings → Appearance.
- Hide navigation bar toggle in Settings → Appearance.

### Changed
- Play/pause overlay icons on track hover in library and playlist views are now filled.
- Play/pause icon in the "NOW PLAYING" chip is now filled.

### Fixed
- Sort menu popup allowed clicks to pass through to the track list.
- Edit mode could be enabled from Browse while the sort field was not custom, and stayed enabled after returning to Home.

## v1.5-rc0 — 2026-11-12

### Added
- InfoPanel, NavBar position choice in settings.
- Visualizer toggle switch in settings.
- Cover shapes in NowPlaying

### Changed
- Discord RPC button was replaced with switch in settings.
- Sort options panel was replaced with hover panel.
- Navigation bar now contains hover button which shows additional options.
- Some UI things...

### Fixed
- Fixed an issue where the last item in a list would get stuck underneath the list.
- The drop indicator did not move along with the list scrolling.

## v1.4-rc0 — 2026-11-09
No changelog entry for v1.4-rc0.

## v1.3-rc2 — 2026-10-08

### Fixed
- The track was not hidden after exiting the Artists / Album tab on Windows
- The visualizer didn't work on Windows
- Renderer selection didn't work correctly on restart stage

## v1.3-rc1 — 2026-10-08

### Added
- Lyrics button (`Ctrl+D`) in Now Playing panel (`Ctrl+Q`)
- Audio visualizer over the volume slider

### Changed
- Browse tab options reordered: Playlists / Albums / Artists
- Disabled mipmap filtering on thumbnails
- Playlist delete button was redesigned

### Fixed
- Playlist cover images were stored in cache and lost on cache cleanup

## v1.3-rc0 — 2026-10-08

### Added
- Renderer backend selection in settings (OpenGL / Vulkan on Linux, Vulkan / D3D11 on Windows)

### Changed
- Performance improvements across library sort, track model, playlist handling
- Redesigned track delete and add-to-playlist buttons

### Fixed
- Track/playlist removal animation was not shown for the last item in the list
- Track metadata was not saving on Windows 11
- Renderer indicator was stuck on "initializing" on Windows
- Renderer button in settings required two clicks

## v1.2-rc0 — 2026-10-06

### Added
- Playlists support

### Fixed
- A lot of things...
