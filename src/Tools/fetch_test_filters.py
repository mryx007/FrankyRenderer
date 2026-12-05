"""Restore the hash-verified LAV Filters used by the local file playback check.

Tests/test_file_playback.cpp loads LAV Splitter and LAV Video from
src/deps/lavfilters without registering them, so the check works the same
whether LAV Filters is installed or not, and always with the pinned version.
Not needed for building or packaging the renderer.
"""

import hashlib
import io
import json
from pathlib import Path
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parents[1]
DESTINATION = ROOT / "deps" / "lavfilters"


def main():
    for item in json.loads((ROOT / "deps" / "test-filters.lock.json").read_text(encoding="utf-8")):
        url = item["url"]
        if not url.startswith("https://github.com/Nevcairiel/LAVFilters/releases/download/"):
            raise ValueError("Unexpected package origin")
        cache = ROOT / "deps" / "packages" / url.rsplit("/", 1)[1]
        cache.parent.mkdir(parents=True, exist_ok=True)
        if not cache.exists():
            with urllib.request.urlopen(url, timeout=120) as response:
                cache.write_bytes(response.read())
        data = cache.read_bytes()
        if hashlib.sha256(data).hexdigest() != item["sha256"]:
            raise ValueError("SHA256 mismatch: " + cache.name)
        marker = DESTINATION / ".sha256"
        if not marker.exists() or marker.read_text() != item["sha256"]:
            DESTINATION.mkdir(parents=True, exist_ok=True)
            with zipfile.ZipFile(io.BytesIO(data)) as archive:
                for member in archive.infolist():
                    target = (DESTINATION / member.filename).resolve()
                    if not target.is_relative_to(DESTINATION.resolve()):
                        raise ValueError("Unsafe path in archive: " + member.filename)
                archive.extractall(DESTINATION)
            marker.write_text(item["sha256"])
        print("Verified", item["package"], flush=True)


if __name__ == "__main__":
    main()
