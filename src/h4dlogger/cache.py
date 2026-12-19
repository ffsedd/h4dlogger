"""Local copies of router logs. Only files listed by the source are loaded."""

from __future__ import annotations

import os
import shutil
from pathlib import Path
from tempfile import NamedTemporaryFile


def _signature(path: Path) -> tuple[int, int]:
    stat = path.stat()
    return stat.st_size, stat.st_mtime_ns


def cached_log(source: Path, directory: Path) -> Path:
    """Use a dedicated cache directory for each source directory."""
    original = _signature(source)
    target = directory / source.name
    try:
        try:
            if _signature(target) == original:
                return target
        except FileNotFoundError:
            pass

        # Publish only complete copies, including when two CLI runs overlap.
        with NamedTemporaryFile(dir=directory, delete=False) as out:
            tmp = Path(out.name)
        try:
            shutil.copyfile(source, tmp)
            if _signature(source) != original or tmp.stat().st_size != original[0]:
                return source  # The logger appended during the copy.
            os.utime(tmp, ns=(original[1], original[1]))
            tmp.replace(target)
        finally:
            tmp.unlink(missing_ok=True)
        return target
    except OSError:
        # A full or unwritable cache should not prevent reading the logs.
        return source
