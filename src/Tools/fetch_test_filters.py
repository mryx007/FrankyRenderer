"""Restore the hash-verified filters used by the local playback checks.

Tests/test_file_playback.cpp loads LAV Splitter and LAV Video from
src/deps/lavfilters without registering them, so the check works the same
whether LAV Filters is installed or not, and always with the pinned version.
Tests/compare_renderers.py loads MPC Video Renderer from src/deps/mpcvr.
Not needed for building or packaging the renderer.
"""

import hashlib
import io
import json
from pathlib import Path
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parents[1]
ORIGINS = (
    "https://github.com/Nevcairiel/LAVFilters/releases/download/",
    "https://github.com/Aleksoid1978/VideoRenderer/releases/download/",
)


def main():
    for item in json.loads((ROOT / "deps" / "test-filters.lock.json").read_text(encoding="utf-8")):
        url = item["url"]
        if not url.startswith(ORIGINS):
            raise ValueError("Unexpected package origin")
        destination = ROOT / "deps" / item["folder"]
        cache = ROOT / "deps" / "packages" / url.rsplit("/", 1)[1]
        cache.parent.mkdir(parents=True, exist_ok=True)
        if not cache.exists():
            with urllib.request.urlopen(url, timeout=120) as response:
                cache.write_bytes(response.read())
        data = cache.read_bytes()
        if hashlib.sha256(data).hexdigest() != item["sha256"]:
            raise ValueError("SHA256 mismatch: " + cache.name)
        marker = destination / ".sha256"
        if not marker.exists() or marker.read_text() != item["sha256"]:
            destination.mkdir(parents=True, exist_ok=True)
            with zipfile.ZipFile(io.BytesIO(data)) as archive:
                for member in archive.infolist():
                    target = (destination / member.filename).resolve()
                    if not target.is_relative_to(destination.resolve()):
                        raise ValueError("Unsafe path in archive: " + member.filename)
                archive.extractall(destination)
            marker.write_text(item["sha256"])
        print("Verified", item["package"], flush=True)


if __name__ == "__main__":
    main()
