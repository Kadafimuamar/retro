# Third-party notices

## Runtime dependencies

- **Qt 6**, copyright The Qt Company Ltd. and contributors. Retro uses system copies of Qt Core, Concurrent, GUI, Network, QML, Quick, FolderListModel, Qt 5 Compatibility graphical effects and Qt SVG image support. The open-source builds of these components are available under LGPL v3 among other options. See the [Qt licensing overview](https://doc.qt.io/qt-6/licensing.html), [LGPL v3](licenses/LGPL-3.0-only.txt), [GPL v3](licenses/GPL-3.0-only.txt) and [Qt source repositories](https://code.qt.io/cgit/qt/).
- **SDL 2**, copyright Sam Lantinga and contributors, is used for controller input. System distributions may supply SDL 2 through SDL2-compat, backed by SDL 3. These libraries use the zlib license. See the [SDL 2 license](https://github.com/libsdl-org/SDL/blob/SDL2/LICENSE.txt), [SDL2-compat license](https://github.com/libsdl-org/sdl2-compat/blob/main/LICENSE.txt) and [SDL 3 license](https://github.com/libsdl-org/SDL/blob/main/LICENSE.txt).
- **Inter and Inter Display** and **JetBrains Mono** are optional system fonts offered under SIL Open Font License 1.1. See the [Inter license](https://github.com/rsms/inter/blob/master/LICENSE.txt) and [JetBrains Mono license](https://github.com/JetBrains/JetBrainsMono/blob/master/OFL.txt).

Retro links to shared system libraries. Users can replace Qt with a compatible build through their system package manager or run Retro with a compatible private copy of Qt on its library and plugin search paths. If a future distribution bundles Qt libraries or plugins, include the exact versions’ copyright and license notices and provide corresponding source under the applicable terms. [Qt’s LGPL obligations](https://www.qt.io/development/open-source-lgpl-obligations)

## External game data and artwork

- **iiDB** is an optional source of cover art. Catalog data from iiDB is adapted from the Libretro Database and licensed under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/). Images are subject to the rights of their respective owners. The provider documents the applicable terms for requests and private caching. [iiDB](https://iidb.iisu.network/) · [Licensing and copyright](https://iisu.network/license) · [Terms of service](https://iisu.network/terms)
- **LaunchBox Games Database** is the historical source for locally supplied catalogues produced by external tooling. Use catalogue data and any accompanying artwork according to their own terms and permissions. [LaunchBox Games Database](https://gamesdb.launchbox-app.com/)
- **Pegasus Frontend** is a separate GPL-3.0-or-later project. The legacy import reads a JSON export produced by separate tools. The Pegasus application is supplied separately. [Pegasus source and license](https://github.com/mmatyas/pegasus-frontend/blob/master/LICENSE.md)
