# Retro user guide

[Installation](INSTALL.md) · [Controls](#controls) · [Pegasus imports](#existing-pegasus-libraries) · [Collections and covers](#collections-and-covers) · [Troubleshooting](#troubleshooting)

## Library setup

Retro uses `$XDG_CONFIG_HOME/retro/retro/library.json` or, by default, `~/.config/retro/retro/library.json`. To create a configuration from the extracted Linux archive, run these commands from the folder containing `bin` and `share`. The copy prompts before overwriting an existing file.

```sh
config="${XDG_CONFIG_HOME:-$HOME/.config}/retro/retro"
mkdir -p "$config"
cp -i share/doc/Retro/examples/library.json "$config/library.json"
```

For a source checkout, copy [examples/library.json](../examples/library.json) instead.

1. Set `directory` to your ROM folder. Relative paths start at the configuration file’s directory.
2. Set `extensions` to the file types your emulator accepts. For multi-file games, list only the entry file type. Your emulator handles archives.
3. Set `emulator.program` to an executable on `PATH` or an absolute path. Put each option in a separate `arguments` string. Retro replaces `{file.path}` with the selected game’s full path. If you use the RetroArch example, replace the sample core path too. Omit `emulator` to browse without launching games.
4. Start `./bin/retro` from the archive or `retro` after a source installation. Select **Refresh library** or press **F5** after adding games or editing the configuration.

Retro scans subdirectories, skips symlinks and uses file names as titles. Each matching file becomes a game. Keep the system ID and relative ROM path stable when moving a library to preserve progress.

![Retro Home showing Super Mario 64 in progress, recent games and completion across nine consoles.](images/home.png)

## Controls

| Action | Keyboard | Controller default |
| --- | --- | --- |
| Move between cards or games | Arrow keys | D-pad or left stick |
| Open the selection, then play | Enter | A |
| Go back | Esc | B |
| Toggle favourite on the game grid | F | X |
| Toggle wishlist on Missing Games | F | X |
| Open filters | T | Y |
| Previous or next console | Q / E | Left / right shoulder |
| Page up or down | Page Up / Page Down | Left / right trigger |

Press `/` to search. In the game grid, click to open details or right-click to play. On the Home game cards, click to resume or right-click for details. Click the time-to-beat estimate on a game page to enter a value such as `8h 30m`, `90m` or `2.5h`.

If A and B feel reversed, use `--pad-test` to identify the SDL names. Edit `pad.json` in the configuration directory and restart Retro. For example, set `"a": "escape"` and `"b": "return"` to swap them. Use an empty string to unbind a button.

## Command line

Use `./bin/retro` in place of `retro` when running from the extracted archive.

| Command | Use |
| --- | --- |
| `retro --config /path/to/library.json` | Use an alternative folder configuration |
| `retro --fullscreen` | Open fullscreen |
| `retro --window-size 1280x720` | Set the initial window size |
| `retro --pad-test` | Show available input names and mappings |
| `retro --launch "Game title"` | Run a uniquely named game and report the exit status |

## Existing Pegasus libraries

Open a trusted Pegasus JSON export with `retro --library /path/to/library.json`. If the native configuration is absent, Retro checks `${XDG_DATA_HOME:-$HOME/.local/share}/pegasus-launcher/library.json`. The source export is read-only. Regenerate it with your existing tools and click **Refresh library** to read the new file.

Legacy launches are disabled by default. Enable them for an export you created and inspected with `retro --library /path/to/library.json --trust-legacy-launch`. Retro reads a quoted executable and arguments, then launches the program with your user permissions. Shell operators, variable expansion and pipelines are unsupported. Use native configuration or a trusted wrapper script for complex emulator setups. Keep imported game IDs stable to retain your history. Folder scanning uses its own IDs, so progress from the export stays with the legacy entries.

## Collections and covers

Place `catalogue.json` beside your configuration or Pegasus export. The [example catalogue](../examples/catalogue.json) shows how to group releases by series. Retro matches system IDs and normalised titles.

![Collections showing progress across 16 series, including Castlevania, Kirby and The Legend of Zelda.](images/collections.png)

Find releases missing from your library on the **Missing Games** page. A gold star marks a wishlist entry.

![Missing Games sorted by release year, with filters for console, series and decade.](images/missing.png)

Right-click a catalogue entry to update your wishlist, correct ownership or change whether it counts towards completion.

### Local artwork

Open game details and select a PNG, JPEG or WebP image you have permission to use. Retro stores your choice in its configuration directory. Imported libraries can also provide supported raster artwork.

![Tobu Tobu Girl Deluxe on Game Boy Color with play time, completion controls and four gameplay images.](images/details.png)

*Tobu Tobu Girl Deluxe* graphics by Lukas Erritsø Hansen for Tangram Games, scaled for display under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). See [artwork sources and credits](ASSET-OWNERSHIP.md#artwork). Screenshots use sample data. Third-party artwork remains the property of its owners and is excluded from Retro’s MIT licence. No affiliation or endorsement is implied.

### iiDB beta

**Live authenticated search, previews and downloads are unverified in v0.1.0.** Tests use simulated replies. Local covers require no account.

Open the iiDB tab in the cover picker, enter your individual API key and click **Search**. Choose a matching title and select an image. iiDB receives your query and requests for the title and images. Retro keeps the key in memory only until you quit. [iiDB developer guide](https://iisu.network/wiki/iidb-developers/getting-started)

## Play history

Retro records a session after the emulator exits successfully and has run for at least five seconds. Failed or shorter launches do not add play time. Completion is set manually on the game page.

## Backups

Back up `${XDG_CONFIG_HOME:-$HOME/.config}/retro/retro/` for progress, preferences, controller mappings and covers. Back up your emulator saves separately.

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
