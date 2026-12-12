# Retro roadmap

The public beta focuses on reliable local libraries and launching games on Linux x86-64. These priorities are open for feedback. They are not release dates or promises.

## Now · Make the first library easier to set up

- [Document two consoles without emulators](https://github.com/arthur-devv/retro/issues/1). A newcomer should be able to browse sample files without installing a core.
- [Test duplicate titles](https://github.com/arthur-devv/retro/issues/2). The launcher should always let users distinguish releases on different consoles.

## Next · Verify real hardware and services

- [Test iiDB end to end](https://github.com/arthur-devv/retro/issues/3). Keep the beta label until authenticated search, previews, download and restart have been checked with the live service.
- [Test controller handoff](https://github.com/arthur-devv/retro/issues/4). Record physical controller results on Wayland and X11, including reconnects and return from an emulator.

## Before expanding platform support

Keep fresh-install tests passing on Arch Linux and Debian 13. Review reproducible beta reports, especially lost progress, launch failures and artwork regressions. A new platform needs a repeatable build, an installation test and a maintainer willing to verify updates.

Start with the [contribution guide](CONTRIBUTING.md), [choose an issue](https://github.com/arthur-devv/retro/issues) or [discuss priorities](https://github.com/arthur-devv/retro/discussions).
