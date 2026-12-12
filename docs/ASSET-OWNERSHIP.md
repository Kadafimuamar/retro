# Retro 0.1.0 source and art credits

## Interface and library tools

Retro grew out of **Obsidian**, a custom interface developed locally for use with Pegasus Frontend. The project’s development records show individual creation of the QML components and JavaScript, followed by transfer of the local theme into the standalone application and migration to Qt 6. The layout takes visual inspiration from iiSU. Retro uses its own navigation glyphs.

The local tools **pegasus-library** and **pegasus-launchbox** were developed alongside that interface. Retro implements compatible title matching, data formats and display conventions. Neither script ships with Retro. Pegasus Frontend, its Grid theme and the separately installed Clean Covers Desktop theme are separate works. The source review found no code imported from those projects into this distribution.

## Artwork

- The **cartridge** in `desktop/retro.svg` was drawn directly in SVG for the Retro launcher. The design uses the interface’s charcoal tile, blue accent and a stepped cartridge silhouette.
- The **Home and Games** glyphs in `qml/ui/icons/` are custom SVG drawings. The release contains no iiDB sidebar SVGs or Asset Tool drawables.
- Both README screenshots show fictional games with artwork created for the documentation. No games, BIOS images, save data, third-party game covers or catalogue data are bundled. The JSON examples are synthetic.

Development included AI-assisted coding and design. The [MIT licence](../LICENSE) covers Retro’s original contributions. See [third-party notices](THIRD-PARTY-NOTICES.md) for dependency and data-source terms.
