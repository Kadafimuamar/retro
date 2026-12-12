<p align="center">
  <img src="desktop/retro.svg" width="80" height="80" alt="Retro logo">
</p>

<h1 align="center">Retro</h1>

<p align="center">A controller-friendly game library and emulator launcher for Linux.</p>

<p align="center">
  <strong><a href="https://github.com/arthur-devv/retro/releases/tag/v1.0.0">Download</a></strong> ·
  <a href="docs/GUIDE.md">Docs</a> ·
  <a href="https://github.com/arthur-devv/retro/issues/new/choose">Report an issue</a>
</p>

![Retro’s game library with console filters, favourites and completion marks across 40 games.](docs/images/library.png)

Browse games from all your ROM folders in one place. Retro opens each game in your chosen emulator and returns to your library when you quit.

## Features

- **Browse by console.** Search, filter and favourite games across systems.
- **Readable titles and automatic covers.** Retro tidies dump-set file names and finds artwork already in your ROM folders.
- **Track progress.** Find recent titles on Home and track play time and completion.
- **Complete a series.** Compare your games with a local catalogue and keep a wishlist.
- **Choose your covers.** Use local images or try optional iiDB search.
- **Controller support.** Browse and launch games with a gamepad, keyboard or mouse.

## Installation

**v1.0.0 · Linux x86-64.**

| Platform | Installation method |
| --- | --- |
| Arch Linux | [Download for Arch](https://github.com/arthur-devv/retro/releases/download/v1.0.0/retro-1.0.0-arch-linux-x86_64.tar.gz) |
| Debian 13 | [Download for Debian 13](https://github.com/arthur-devv/retro/releases/download/v1.0.0/retro-1.0.0-debian13-x86_64.tar.gz) |
| Other Linux distributions | [Build from source](docs/INSTALL.md#build-from-source) (untested) |

Install the [runtime dependencies](docs/INSTALL.md#runtime-dependencies), verify the [checksum](docs/INSTALL.md#verify-and-extract) and extract the archive. Run `./bin/retro` inside the extracted folder.

Other CPU architectures, Windows and macOS are untested and have no official builds.

## Getting started

Bring your own games, emulators, cores and any required firmware.

To look around first, open the bundled sample. It needs no emulator.

```sh
./bin/retro --config share/doc/Retro/examples/sample/library.json
```

1. Copy [the example configuration](examples/library.json) to `~/.config/retro/retro/library.json`.
2. Set each console’s ROM folder, file extensions and [emulator command](docs/GUIDE.md#library-setup).
3. Run `retro --check` to confirm each folder and emulator, then open Retro. Press **F5** to rescan after adding games.

**iiDB cover search is experimental.** Live authenticated search, previews and downloads are unverified. Local covers work without an account.

## Documentation

- [Installation, updates and removal](docs/INSTALL.md)
- [Library setup, controls and Pegasus imports](docs/GUIDE.md)
- [Collections, artwork and screenshots](docs/GUIDE.md#collections-and-covers)
- [Troubleshooting](docs/GUIDE.md#troubleshooting) · [Changelog](CHANGELOG.md)

## Contributing

Explore the [roadmap](ROADMAP.md), [starter issues](https://github.com/arthur-devv/retro/labels/good%20first%20issue) and [Discussions](https://github.com/arthur-devv/retro/discussions).

Read the [contribution guide](CONTRIBUTING.md) before submitting a pull request. [Report security vulnerabilities privately](SECURITY.md).

## Licence, artwork and branding

Retro’s original code, documentation and artwork, including the blue R logo, are [MIT licensed](LICENSE). Dependencies retain their [own licences](docs/THIRD-PARTY-NOTICES.md).

Screenshots show a sample library. Game titles, trademarks and artwork belong to their respective owners. **Third-party artwork is excluded from Retro’s MIT licence.**

Retro is independent and is neither affiliated with nor endorsed by the featured publishers. No games or standalone game artwork are bundled.

[Logo, screenshot credits and artwork licences](docs/ASSET-OWNERSHIP.md#artwork)
