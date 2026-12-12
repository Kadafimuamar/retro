<p align="center"><img src="desktop/retro.svg" width="80" height="80" alt="Retro logo"></p>

<h1 align="center">Retro</h1>

<p align="center"><strong>A shelf for your games.</strong><br>
Browse your ROM collection by console, pick up an unfinished game, or see which releases are missing from a favourite series.</p>

![Retro Home showing Super Mario 64 in progress, recent games and completion across nine consoles.](docs/images/home.png)

Screenshots demonstrate Retro with a sample library. Game titles, trademarks and artwork belong to their respective owners. Retro is independent and is neither affiliated with nor endorsed by the featured publishers. No games or standalone game artwork are bundled with the application. Third-party artwork is excluded from Retro’s MIT licence. [Artwork credits and sources](docs/ASSET-OWNERSHIP.md#artwork)

## On the shelf

- **Browse your library.** Scan folders by console, search titles, change the sort order and mark favourites. Imported libraries can supply genres, dates and other metadata for richer filters.
- **Pick up where you left off.** Home keeps recently played games in reach. Retro records play time and stores completion flags and time-to-beat estimates.
- **See what’s missing.** Load a local release catalogue to compare it with your library. The Collections and Missing Games pages let you correct matches and keep a wishlist.
- **Choose a cover.** Pick a local image on the game page. Optional iiDB search is in beta and requires your own API key.
- **Play with a controller.** Browse the shelf, open a game and hand it over to your emulator. Retro returns when the emulator exits.

## Build and install

Retro dynamically links to Qt 6. Qt and its use here are covered by the [GNU LGPL v3](docs/licenses/LGPL-3.0-only.txt). See the [GNU GPL v3](docs/licenses/GPL-3.0-only.txt) and [third-party notices](docs/THIRD-PARTY-NOTICES.md) for licence terms and how to replace Qt.

Retro targets Linux on x86-64. It needs a Wayland or X11 session, Qt 6.6 or later, and SDL 2.24 or later with an SDL-mapped controller if you want pad input. Use GCC or Clang with C++17, CMake 3.21+, Ninja and pkg-config to build. Qt Quick supports software rendering for systems that need it.

| Distribution | Build dependencies |
| --- | --- |
| Arch Linux | `base-devel cmake ninja pkgconf qt6-base qt6-declarative qt6-5compat qt6-svg sdl2-compat`. Install `qt6-wayland` for a native Wayland session. |
| Debian 13 | `build-essential cmake ninja-build pkg-config qt6-base-dev qt6-declarative-dev qml6-module-qt5compat-graphicaleffects qt6-svg-plugins libsdl2-dev`. Install `qt6-wayland` for a native Wayland session. |

For WebP covers, install [`qt6-imageformats` on Arch](https://archlinux.org/packages/extra/x86_64/qt6-imageformats/) or [`qt6-image-formats-plugins` on Debian](https://packages.debian.org/trixie/qt6-image-formats-plugins).

Use your distribution’s package manager to install the prerequisites. The test suite also requires Python 3.9+ and Qt Test from the Qt base development package. Linux on other architectures and macOS and Windows have no verified builds.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix "$HOME/.local"
"$HOME/.local/bin/retro" --version
```

Add `~/.local/bin` to your desktop session’s `PATH` to launch Retro from the application menu. For development, `./run` builds Retro and loads the checkout’s QML so interface edits can be tested without rebuilding the executable.

### Tarball

Packaging requires Python 3.9+ to remove local account metadata. Build the archive with `cpack --config build/CPackConfig.cmake -B dist`. The GitHub Actions build targets Debian 13 x86-64 and needs that distribution’s Qt Quick, Qt 5 Compatibility graphical effects, FolderListModel, SVG and SDL runtime packages. Verify the archive alongside its `SHA256SUMS`, unpack it, then run `bin/retro` from the extracted directory. The archive uses shared system libraries.

### Update or uninstall

For a source installation, build the newer checkout and repeat `cmake --install` using the same prefix. For a tarball, unpack to a new directory and use the new executable after checking `--version`.

To remove a per-user source installation, remove the following application files from your chosen install prefix. For a tarball, remove its extracted application directory. Your configuration, covers, ROMs and emulator saves live outside these paths.

- `~/.local/bin/retro`
- `~/.local/share/applications/retro.desktop`
- `~/.local/share/icons/hicolor/scalable/apps/retro.svg`
- `~/.local/share/doc/Retro/`

## Set up your library

1. Copy [examples/library.json](examples/library.json) to `"${XDG_CONFIG_HOME:-$HOME/.config}/retro/retro/library.json"`.
2. Set each system’s `directory` to your ROM folder. Relative folders resolve from the configuration file. Set the allowed `extensions` for the files your emulator can open.
3. Set the emulator program to an executable on `PATH` or an absolute executable path. Supply any emulator options as individual strings. Retro replaces `{file.path}` with the full path of the selected game and passes the argument array directly to the program. Omitting `emulator` allows browsing a system with launch disabled.
4. Run `retro`. Use **Refresh library** or **F5** after adding games or editing the configuration.

Retro scans configured directories at startup and on refresh. It walks subdirectories, uses file names as titles, and skips symlink entries. Each matching file becomes a library entry. For multi-file games, list only the extensions of the entry files your emulator expects. For an archive, the emulator handles opening it. Retro uses the system ID and ROM path relative to its folder for identity. Keep both stable to retain progress when moving the entire folder.

| Command | Use |
| --- | --- |
| `retro --config /path/to/library.json` | Use an alternative folder configuration |
| `retro --fullscreen` | Open fullscreen |
| `retro --window-size 1280x720` | Set the initial window size |
| `retro --pad-test` | Show available input names and mappings |
| `retro --launch "Game title"` | Run a uniquely named game and report the exit status |

### Existing Pegasus libraries

Open a trusted Pegasus JSON export with `retro --library /path/to/library.json`. If the native configuration is absent, Retro checks `${XDG_DATA_HOME:-$HOME/.local/share}/pegasus-launcher/library.json`. The source export is read-only. Regenerate it with your existing tools and click **Refresh library** to read the new file.

Legacy launches are disabled by default. Enable them for an export you created and inspected with `retro --library /path/to/library.json --trust-legacy-launch`. Retro reads a quoted executable and arguments, then launches the program with your user permissions. Shell operators, variable expansion and pipelines are unsupported. Use native configuration or a trusted wrapper script for complex emulator setups. Keep imported game IDs stable to retain your history. Folder scanning uses its own IDs, so progress from the export stays with the legacy entries.

## Metadata, covers and data

- **Catalogue.** Put a local `catalogue.json` beside the native configuration or legacy export. See [the catalogue example](examples/catalogue.json). Entries match by system ID and normalised title. Right-click an entry to mark it wanted or adjust ownership and completion rules.
- **Covers.** Open game details, then select a local raster image such as PNG, JPEG or WebP that you have permission to use. Retro stores your selected cover under its configuration directory and continues to read supported raster artwork in legacy exports.
- **iiDB (beta).** Live authenticated search and artwork downloads are unverified in v0.1.0. Automated tests use simulated service responses. Local covers work without an account. To try online retrieval, open the iiDB tab in the cover picker and enter your individual API key for the current session. Click **Search**, choose a matching title and select the artwork you want. iiDB receives the query and requests for the selected title and images. Retro keeps your key in memory until you quit. [iiDB developer guide](https://iisu.network/wiki/iidb-developers/getting-started)
- **Backups.** Back up `${XDG_CONFIG_HOME:-$HOME/.config}/retro/retro/` for progress, preferences, controller mappings and covers. Emulator saves are managed separately by your emulator.

## Controls

| Action | Keyboard | Controller default |
| --- | --- | --- |
| Move between cards or games | Arrow keys | D-pad or left stick |
| Open the selection, then play | Enter | A |
| Go back | Esc | B |
| Toggle favourite on the game grid | F | X |
| Open filters | T | Y |
| Previous or next console | Q / E | Left / right shoulder |
| Page up or down | Page Up / Page Down | Left / right trigger |

Press `/` to search. In the game grid, click to open details or right-click to play. On the Home game cards, click to resume or right-click for details. Click the time-to-beat estimate on a game page to enter a value such as `8h 30m`, `90m` or `2.5h`.

![Retro’s Games page with 40 games, console navigation, favourites and completion markers.](docs/images/library.png)

<details>
<summary>View Collections, Missing Games and game details</summary>

Check your progress in each series on the **Collections** page.

![Collections showing progress across 16 series, including Castlevania, Kirby and The Legend of Zelda.](docs/images/collections.png)

Find releases missing from your library on the **Missing Games** page. A gold star marks a wishlist entry.

![Missing Games sorted by release year, with filters for console, series and decade.](docs/images/missing.png)

Open **Game details** to see the description, play history and time-to-beat estimate.

![Tobu Tobu Girl Deluxe on Game Boy Color with play time, completion controls and four gameplay images.](docs/images/details.png)

</details>

If A and B feel reversed, use `--pad-test` to identify the SDL names. Edit `pad.json` in the configuration directory and restart Retro. For example, set `"a": "escape"` and `"b": "return"` to swap them. Use an empty string to unbind a button.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| Covers are black after a source update | Check the desktop entry’s executable with `--version`. Rebuild and reinstall the same checkout so Retro uses its matching embedded interface. Restart the app. Keep the existing artwork and configuration folders. |
| An imported game is blocked | Check its details. Use the explicit trusted export command above only for a reviewed file. For missing emulators, cores or firmware, fix the external setup and regenerate the export before refreshing. |
| The shelf is empty | Check the configuration path in Home, the folder permissions and the allowed extensions. Use **Refresh library** after correcting them. |
| A game fails to launch | Run the emulator with the same arguments in a terminal. Check the executable path, core path, file permissions and emulator-specific BIOS setup. |
| Retro reports a missing Qt module | Install the matching Qt Quick, Qt 5 Compatibility and FolderListModel packages. Use a consistent Qt installation across those modules. |
| The window opens with a rendering error | Try `QT_QUICK_BACKEND=software retro` and check whether your Qt platform plugin matches the desktop session. |
| A pad is present but inactive | Check `retro --pad-test`, then focus the Retro window. The first SDL-mapped controller controls Retro. |
| iiDB replies with an authentication error | Re-enter your individual key in the cover picker and confirm it is active. |
| A state or preference file is invalid | Back up your Retro configuration directory before editing or restoring any JSON file. Retro preserves malformed state files so they can be recovered. |

## Development and credits

The C++ backend in `src/` reads library sources, owns models and settings, and launches emulators. The QML interface in `qml/` renders and navigates those models. See [CONTRIBUTING](CONTRIBUTING.md), [SECURITY](SECURITY.md) and the [changelog](CHANGELOG.md).

Retro’s original code, documentation and artwork are available under the [MIT licence](LICENSE). Dependencies and external artwork retain their own terms. See [asset provenance](docs/ASSET-OWNERSHIP.md) and [third-party notices](docs/THIRD-PARTY-NOTICES.md).
