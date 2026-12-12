# Contributing to Retro

Build from the checkout using the [source build instructions](docs/INSTALL.md#build-from-source). Run the automated suite before opening a pull request.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
git diff --check
```

Use synthetic files and an isolated XDG configuration directory when testing library changes. Add a regression test when a change needs behavior the current suite cannot verify. For interface or controller changes, describe the window size, input device, steps and result. Include a screenshot of synthetic data when it helps explain a visible change.

Keep changes focused and explain the user-visible effect in the pull request. Record the origin and redistribution terms for any new code or asset from outside the project. Keep ROMs, BIOS files, game covers, authentic library exports, credentials and save files out of issues and Git.

Use the private reporting process in [SECURITY.md](SECURITY.md) for suspected vulnerabilities.
