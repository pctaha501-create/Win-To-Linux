#!/usr/bin/env python3
"""Select a Tumbleweed OSS mirror whose current repomd metadata files exist."""
from urllib.error import HTTPError, URLError
from urllib.request import Request, urlopen
import os
import sys
import xml.etree.ElementTree as ET

MIRRORS = (
    "https://ftp.gwdg.de/pub/opensuse/tumbleweed/repo/oss/",
    "https://ftp.halifax.rwth-aachen.de/opensuse/tumbleweed/repo/oss/",
    "https://mirror.umd.edu/opensuse/tumbleweed/repo/oss/",
    "https://mirror.fcix.net/opensuse/tumbleweed/repo/oss/",
)

def fetch(base: str, relative: str, first_byte_only: bool = False) -> bytes:
    headers = {"User-Agent": "NoEmolaturOS-CI/1.0"}
    if first_byte_only:
        headers["Range"] = "bytes=0-0"
    request = Request(base + relative, headers=headers)
    with urlopen(request, timeout=15) as response:
        if response.status not in (200, 206):
            raise RuntimeError(f"HTTP {response.status} for {relative}")
        return response.read(1) if first_byte_only else response.read()

def probe(base: str) -> None:
    metadata = ET.fromstring(fetch(base, "repodata/repomd.xml"))
    locations = {}
    for item in metadata.findall(".//{*}data"):
        location = item.find("{*}location")
        if location is not None:
            locations[item.attrib.get("type", "")] = location.attrib["href"]
    for required in ("primary", "appdata"):
        href = locations.get(required)
        if not href:
            raise RuntimeError(f"repomd.xml has no {required} metadata")
        fetch(base, href, first_byte_only=True)
    fetch(base, "repodata/repomd.xml.key", first_byte_only=True)

def main() -> int:
    for mirror in MIRRORS:
        try:
            probe(mirror)
        except (HTTPError, URLError, OSError, RuntimeError, ET.ParseError) as error:
            print(f"Mirror unavailable: {mirror} ({error})", file=sys.stderr)
            continue
        output = os.environ.get("GITHUB_OUTPUT")
        if not output:
            print("GITHUB_OUTPUT is not set", file=sys.stderr)
            return 2
        with open(output, "a", encoding="utf-8") as stream:
            stream.write(f"url={mirror}\n")
        print(f"Selected healthy openSUSE OSS mirror: {mirror}")
        return 0
    print("No candidate openSUSE OSS mirror passed the repomd/appdata preflight.", file=sys.stderr)
    return 1

if __name__ == "__main__":
    raise SystemExit(main())
