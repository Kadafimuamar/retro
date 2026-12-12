"""Publish only ordinary files and directories with anonymous tar headers."""

import gzip
from pathlib import Path
import sys
import tarfile

archive = Path(sys.argv[1])
output = archive.with_suffix(".tmp")
with tarfile.open(archive, "r:gz") as source, output.open("xb") as raw:
    with gzip.GzipFile(filename="", fileobj=raw, mode="wb", mtime=0) as stream:
        with tarfile.open(fileobj=stream, mode="w", format=tarfile.USTAR_FORMAT) as dest:
            for entry in source:
                path = Path(entry.name)
                if path.is_absolute() or ".." in path.parts or not (entry.isfile() or entry.isdir()):
                    raise ValueError(entry.name)
                clean = tarfile.TarInfo(entry.name)
                clean.type = entry.type
                clean.mode = entry.mode & 0o777
                clean.size = entry.size
                dest.addfile(clean, source.extractfile(entry) if entry.isfile() else None)
output.replace(archive)
