# Contributing to Retro

[Starter tasks](https://github.com/arthur-devv/retro/labels/good%20first%20issue) · [Roadmap](ROADMAP.md) · [Discussions](https://github.com/arthur-devv/retro/discussions)

Use Discussions for setup questions, proposals and hardware reports. [File a bug](https://github.com/arthur-devv/retro/issues/new/choose) with the package filename or commit, distribution, steps, expected result and actual result. For suspected vulnerabilities use [private reporting](SECURITY.md).

## Build and test

Fork the repository, clone your fork and create a topic branch. Install the [runtime and build dependencies](docs/INSTALL.md#build-from-source). Run these commands from the checkout.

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
- For interface or controller changes, describe window size, display session, input device and results. Include a screenshot with synthetic data when helpful.
- Record the origin and redistribution terms of outside contributions. Keep ROMs, BIOS files, game covers, personal library exports, credentials, private paths and saves out of issues and Git.
