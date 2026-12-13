# Contributing to Retro

[Starter tasks](https://github.com/arthur-devv/retro/labels/good%20first%20issue) · [Roadmap](ROADMAP.md) · [Discussions](https://github.com/arthur-devv/retro/discussions)

Use Discussions for setup questions, proposals and hardware reports. [File a bug](https://github.com/arthur-devv/retro/issues/new/choose) with the package filename or commit, distribution, steps, expected result and actual result. For suspected vulnerabilities use [private reporting](SECURITY.md).

## Pick an issue

New to Retro? Start with a [good first issue](https://github.com/arthur-devv/retro/labels/good%20first%20issue). Each one lists the relevant files and acceptance criteria. Larger tasks are labelled [help wanted](https://github.com/arthur-devv/retro/labels/help%20wanted).

Comment on the issue before you start so others know it is taken. Ask questions there too. The suggested approach in an issue is a starting point. If you see a simpler or better solution, describe it in the issue or your pull request.

## Build and test

Fork the repository, clone your fork and create a topic branch. Install the [runtime and build dependencies](docs/INSTALL.md#build-from-source). Arch Linux and Debian 13 are tested in CI. Other distributions usually work with Qt 6.6+, SDL 2.24+ and CMake 3.21+. Run these commands from the checkout.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
git diff --check
```

For an isolated UI session, use a temporary profile and a placeholder file. No emulator or game download is needed.

```sh
sample=$(mktemp -d)
mkdir "$sample/games"
touch "$sample/games/Example.demo"
echo '{"systems":[{"id":"demo","name":"Demo","directory":"games","extensions":["demo"]}]}' > "$sample/library.json"
XDG_CONFIG_HOME="$sample/config" XDG_DATA_HOME="$sample/data" XDG_CACHE_HOME="$sample/cache" \
  build/retro --config "$sample/library.json" --qml "$PWD/qml"
```

`--qml` loads the interface from your checkout, so QML changes need only a restart, not a rebuild. `./run` rebuilds and then starts Retro this way, and passes any further options through. To capture the interface without opening a window, add `--window-size 960x540 --shot /tmp/retro.png` to the command above. Prefix it with `QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software` on a headless machine.

You can also try the bundled two-console sample with `build/retro --config examples/sample/library.json --qml "$PWD/qml"`.

## Where to work

| Area | Starting point | Test |
| --- | --- | --- |
| Scanning, titles, artwork discovery, imports and launch arguments | `src/Scanner.cpp`, `src/Titles.cpp`, `src/Library.cpp`, `src/Launcher.cpp`, `src/Check.cpp` | `library_tests` |
| Progress, collections and artwork | `src/Api.cpp`, `src/Catalogue.cpp`, `src/Covers.cpp`, `src/IiDB.cpp` | `metadata_tests` |
| Navigation and controller input | `qml/Shell.qml`, `qml/ui/`, `src/Gamepad.cpp` | `ui_tests`, `gamepad_tests` |
| Installed files and startup | `CMakeLists.txt`, `tests/installed_smoke.py` | `installed_smoke` |

Run one suite with `ctest --test-dir build -R ui_tests --output-on-failure`. Disconnect physical pads for the isolated SDL virtual controller tests. Keep network tests offline with simulated replies.

## Pull requests

- Keep changes focused. Link the issue, explain the user-visible change and list the checks you ran. Add a regression test for new behaviour.
- Follow the style of the surrounding code. Start commit subjects with a type, as in the history: `fix:`, `feat:`, `docs:` or `test:`.
- Update `docs/GUIDE.md` when you change a control, option or configuration field.
- For interface or controller changes, describe window size, display session, input device and results. Include a screenshot with synthetic data when helpful.
- Record the origin and redistribution terms of outside contributions. Keep ROMs, BIOS files, game covers, personal library exports, credentials, private paths and saves out of issues and Git.
