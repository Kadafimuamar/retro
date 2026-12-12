# Release notes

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
