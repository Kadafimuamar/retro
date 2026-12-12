# Release notes

## v1.0.0

Retro’s first stable release for Linux x86-64. Your v0.1.0 progress, favourites, completion marks and chosen covers carry over unchanged.

### New

- **Readable titles.** Scanned games show tidied titles instead of dump-set file names. `Legend of Zelda, The (USA) (Rev 1) [!]` becomes *The Legend of Zelda*, and region, revision and disc tags become the game’s version. Add `"titles": "file"` to a console to keep file names.
- **Releases you can tell apart.** When one console has two releases with the same title, their tiles and Home cards show the version. Home cards also name the console. Search matches versions.
- **Automatic covers and screenshots.** Retro finds artwork beside each game and in `covers/`, `media/covers/`, `boxart/` and libretro `Named_Boxarts/` folders, and screenshots in `screenshots/`, `snaps/` and `Named_Snaps/`. Set `"covers"` or `"screenshots"` on a console to use other folders.
- **`retro --check`.** Reports each console’s folder, game count, covers found and emulator, and flags a missing emulator or core path before you launch anything.
- **A sample library.** Try Retro with a bundled two-console sample that needs no emulator.
- **`--launch` by file name.** When a title is shared, launch one release with its file name. The ambiguity message now lists file names.

### Improved

- Home thumbnails show the game’s initials while artwork is missing, matching the game grid.
- iiDB cover search is now labelled experimental rather than beta. Live use remains unverified.
- New tests cover title cleaning, artwork discovery, configuration checks and ambiguous launches through the installed executable.

### Upgrading

Back up your configuration directory, then extract the new archive to a separate folder. Run `./bin/retro --check` to confirm your setup.

## v0.1.0 public beta · revision 2

- Fixed the favourite shortcut changing a hidden game on Home. Removing the last favourite now returns input to Home, and refreshing the library preserves the Favourites view.
- Updated the application and launcher icon, screenshot gallery, installation guide and [contributor roadmap](ROADMAP.md).
- Added Arch Linux and Debian 13 package checks in clean containers. Use the [revision 2 downloads](https://github.com/arthur-devv/retro/releases/tag/v0.1.0) and `SHA256SUMS-r2`. The original tag is unchanged.

## v0.1.0 · original publication

Retro’s first release targets Linux x86-64. The project’s original work is available under the [MIT licence](LICENSE). It includes the desktop launcher and its interface. Bring your own games, emulators, cores and any required firmware.

### Library and play

- Scan local ROM folders by system and configure each emulator’s executable and arguments.
- Browse recent games, search, filter and track favourites, completion and play time. Compare your library with a local series catalogue.
- Navigate by keyboard, mouse or an SDL-mapped controller. Return to the library when the emulator exits.
- Choose local cover images, keep overrides across restarts and view supported legacy JPEG scans stored under PNG filenames.

### Installation and migration

Use the [original installation guide](https://github.com/arthur-devv/retro/blob/v0.1.0/README.md#build-and-install) or unpack the matching Arch Linux or Debian 13 archive. Check the package with `sha256sum --ignore-missing -c SHA256SUMS` in its own directory. The executable embeds the matching QML interface and uses shared system libraries.

Back up your Retro configuration before upgrading. Existing Pegasus exports open in browsing mode. Use `--library` with `--trust-legacy-launch` only for a reviewed export. Preserve the original IDs to keep progress. Native folder scanning uses separate IDs.

### Known limitation

**iiDB artwork retrieval is in beta.** Live authenticated search, preview and download have not been verified. Tests cover these operations using simulated replies and check that chosen artwork survives restart while the session key does not. Local artwork requires no iiDB account.
