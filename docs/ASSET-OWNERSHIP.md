# Retro source and art credits

## Interface and library tools

Retro grew out of **Obsidian**, a custom interface developed locally for use with Pegasus Frontend. The project’s development records show individual creation of the QML components and JavaScript, followed by transfer of the local theme into the standalone application and migration to Qt 6. The layout takes visual inspiration from iiSU. Retro uses its own navigation glyphs.

The local tools **pegasus-library** and **pegasus-launchbox** were developed alongside that interface. Retro implements compatible title matching, data formats and display conventions. Neither script ships with Retro. Pegasus Frontend, its Grid theme and the separately installed Clean Covers Desktop theme are separate works. The source review found no code imported from those projects into this distribution.

## Artwork

- The **Retro logo** in [`desktop/retro.svg`](../desktop/retro.svg) is an original blue R with a play symbol cut out of the letter and a stepped leg. The application, desktop launcher and README share this SVG.
- The **sample library** covers in `examples/sample/` are original drawings generated for Retro. The sample games are fictional placeholder files.
- The **Home and Games** glyphs in `qml/ui/icons/` are custom SVG drawings. The release contains no iiDB sidebar SVGs or Asset Tool drawables.

### README screenshots

The screenshots show Retro running with an isolated sample catalogue and simulated play history, completion and wishlist data. The catalogue illustrates the interface and does not list every release in each series.

- **Commercial covers** appear as thumbnails in the interface. They come from locally cached [iiDB](https://iidb.iisu.network/) iiSU Box Art entries. These may include community artwork and platform frames. The [iiDB catalogue licence](https://iisu.network/license) does not cover these images. Copyright remains with the respective rights holders.
- **Tobu Tobu Girl Deluxe** by Tangram Games uses graphics by Lukas Erritsø Hansen. The [title screen and gameplay images](https://tangramgames.dk/tobutobugirldx/press/) are shown scaled to fit Retro’s cover and media views. Tangram Games [licenses the game assets](https://tangramgames.itch.io/tobu-tobu-girl-deluxe) under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).

Retro’s MIT licence excludes third-party artwork visible in the screenshots. The screenshots do not imply publisher affiliation or endorsement. No standalone game artwork, ROMs, BIOS files or saves are included.

Development included AI-assisted coding and design. The [MIT licence](../LICENSE) covers Retro’s original contributions. See [third-party notices](THIRD-PARTY-NOTICES.md) for dependency and data-source terms.
