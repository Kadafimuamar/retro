"""Exercise the installed executable from outside the build and source trees."""

import argparse
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile


def run(command, *, directory, environment, expected=0):
    result = subprocess.run(command, cwd=directory, env=environment,
                            capture_output=True, text=True, timeout=15)
    if result.returncode != expected:
        raise AssertionError(f"{command}: exit {result.returncode}, expected {expected}\n"
                             f"{result.stdout}{result.stderr}")
    return result


def screenshot(run_retro, work, size, *args):
    image = work / f"screen-{size}.png"
    result = run_retro(*args, "--window-size", size, "--shot", str(image))
    for problem in ("ReferenceError", "TypeError", "Binding loop", "Unable to assign",
                    "Cannot assign", "Unable to load", "Cannot open", "is not a type",
                    "Error decoding"):
        assert problem not in result.stderr, result.stderr
    data = image.read_bytes()
    assert data.startswith(b"\x89PNG\r\n\x1a\n") and len(data) > 5000
    assert struct.unpack(">II", data[16:24]) == tuple(map(int, size.split("x")))


def check(args, root):
    work = root / "working directory"
    work.mkdir()
    prefix = root / "installation with spaces"
    runtime = root / "runtime"
    runtime.mkdir(mode=0o700)
    environment = {
        "HOME": str(root / "home"),
        "LANG": "C.UTF-8",
        "XDG_CONFIG_HOME": str(root / "config"),
        "XDG_DATA_HOME": str(root / "data"),
        "XDG_CACHE_HOME": str(root / "cache"),
        "XDG_RUNTIME_DIR": str(runtime),
        "QT_QPA_PLATFORM": "offscreen",
        "QT_QUICK_BACKEND": "software",
        "QT_SCALE_FACTOR": "1",
        "PATH": os.defpath,
    }

    def install():
        run([args.cmake, "--install", args.build, "--prefix", str(prefix)],
            directory=work, environment=environment)

    exe = prefix / args.bin

    def run_retro(*flags, expected=0):
        return run([str(exe), *flags], directory=work,
                   environment=environment, expected=expected)

    install()
    assert run_retro("--version").stdout.strip().endswith(args.version)

    desktop = prefix / args.data / "applications/retro.desktop"
    assert "\nExec=retro\n" in desktop.read_text()
    source = Path(__file__).resolve().parents[1]
    icon = prefix / args.data / "icons/hicolor/scalable/apps/retro.svg"
    assert icon.read_bytes() == (source / "desktop/retro.svg").read_bytes()
    assert "\nIcon=retro\n" in desktop.read_text()
    documentation = prefix / args.docs
    required = ["README.md", "docs/GUIDE.md", "docs/INSTALL.md", "ROADMAP.md", "docs/THIRD-PARTY-NOTICES.md", "docs/ASSET-OWNERSHIP.md",
                "docs/licenses/GPL-3.0-only.txt", "docs/licenses/LGPL-3.0-only.txt",
                "desktop/retro.svg", "docs/images/home.png", "docs/images/library.png",
                "docs/images/collections.png", "docs/images/missing.png", "docs/images/details.png"]
    if (source / "LICENSE").exists():
        required.append("LICENSE")
    for name in required:
        assert (documentation / name).read_bytes() == (source / name).read_bytes(), name
    for name in ("docs/MIT-DRAFT.txt", "docs/RELEASE.md"):
        assert not (documentation / name).exists(), name
    screenshot(run_retro, work, "960x540")

    # The bundled sample opens without an emulator, from a read-only copy.
    sample = documentation / "examples/sample/library.json"
    for path in sample.parent.rglob("*"):
        assert (source / "examples/sample" / path.relative_to(sample.parent)).exists(), path
    checked = run_retro("--config", str(sample), "--check").stdout
    assert "Ready: 2 consoles, 6 games." in checked, checked
    assert "Covers     3 of 4 found automatically" in checked, checked
    screenshot(run_retro, work, "1280x720", "--config", str(sample))

    roms = work / "ROMs"
    roms.mkdir()
    title = "Paper Comet #1"
    game = roms / (title + ".demo")
    rom_data = b"synthetic test data"
    game.write_bytes(rom_data)
    output = work / "emulator-arguments.json"
    emulator = work / "test-emulator.py"
    emulator.write_text(
        "import json, pathlib, sys\n"
        "pathlib.Path(sys.argv[1]).write_text(json.dumps(sys.argv[2:]))\n"
    )

    # An unreadable configuration must report the problem without launching.
    broken = work / "invalid.json"
    broken.write_text("{")
    result = run_retro("--config", str(broken), "--launch", title, expected=1)
    assert str(broken) in result.stderr and not output.exists()

    # Auto-discovered imports never gain launch permission implicitly.
    legacy = root / "data/pegasus-launcher/library.json"
    legacy.parent.mkdir(parents=True, exist_ok=True)
    legacy.write_text(json.dumps({"collections": [], "games": [{
        "id": "legacy", "title": title, "file": str(game),
        "launch": f'"{sys.executable}" "{emulator}" "{output}" "{{file.path}}"',
    }]}))
    run_retro("--launch", title, expected=1)
    run_retro("--trust-legacy-launch", "--launch", title, expected=2)
    assert not output.exists()
    run_retro("--library", str(legacy), "--trust-legacy-launch", "--launch", title)
    assert json.loads(output.read_text()) == [str(game)]
    output.unlink()

    config = root / "config/retro/retro/library.json"
    config.parent.mkdir(parents=True, exist_ok=True)
    config.write_text(json.dumps({"systems": [{
        "id": "demo",
        "name": "Demo Console",
        "directory": str(roms),
        "extensions": ["demo"],
        "emulator": {
            "program": sys.executable,
            "arguments": [str(emulator), str(output), "{file.path}"],
        },
    }]}))

    for size in ("1280x720", "1920x1080"):
        screenshot(run_retro, work, size)
    run_retro("--launch", title)
    assert json.loads(output.read_text()) == [str(game)]
    run_retro("--launch", "Unknown title", expected=1)
    assert "Ready: 1 console, 1 game." in run_retro("--check").stdout

    # Two releases of one game share a clean title. Naming only the title
    # must list both and launch neither; the file name picks one exactly.
    output.unlink()
    twins = ["Twin Comet (USA).demo", "Twin Comet (Japan) (Rev 1).demo"]
    for name in twins:
        (roms / name).write_bytes(rom_data)
    result = run_retro("--launch", "Twin Comet", expected=1)
    assert all(name in result.stderr for name in twins), result.stderr
    assert not output.exists()
    run_retro("--launch", "Twin Comet (Japan) (Rev 1)")
    assert json.loads(output.read_text()) == [str(roms / twins[1])]
    output.unlink()
    run_retro("--launch", twins[0])
    assert json.loads(output.read_text()) == [str(roms / twins[0])]
    output.unlink()
    for name in twins:
        (roms / name).unlink()

    # Installing the same release over itself exercises the update path.
    configure_before = config.read_bytes()
    install()
    assert config.read_bytes() == configure_before
    run_retro("--launch", title)
    assert game.read_bytes() == rom_data

    # Exercise removal of only the files under the installation prefix.
    for path in prefix.rglob("*"):
        if path.is_file():
            path.unlink()
    assert not exe.exists()
    assert config.read_bytes() == configure_before and game.read_bytes() == rom_data


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--cmake", required=True)
    parser.add_argument("--build", required=True)
    parser.add_argument("--bin", required=True)
    parser.add_argument("--data", required=True)
    parser.add_argument("--docs", required=True)
    parser.add_argument("--version", required=True)
    with tempfile.TemporaryDirectory(prefix="retro-install-") as temporary:
        check(parser.parse_args(), Path(temporary))
