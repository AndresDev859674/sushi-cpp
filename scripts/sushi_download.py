#!/usr/bin/env python3
"""Shared downloader for the original ATI Sushi demos.

Retrieves an installer from the Wayback Machine, extracts it with 7z (or
cabextract), and copies Sushi.ati plus the demo's audio/logo assets into the
chosen data directory.

The original files are ATI's (and the music its composers'); nothing downloaded
is committed. Retrieval does not imply redistribution.
"""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
import tempfile
import urllib.request
from dataclasses import dataclass, field
from pathlib import Path


@dataclass(frozen=True)
class Demo:
    name: str
    installer: str
    url: str
    assets: list[str] = field(default_factory=list)
    # Search recursively for these names; copied beside Sushi.ati.
    optional: list[str] = field(default_factory=list)


WAYBACK = "https://web.archive.org/web/20140612021633id_/http://www2.ati.com/misc/demos/"

DEMOS: dict[str, Demo] = {
    "double-cross": Demo(
        name="double-cross",
        installer="ATI-Demo-DoubleCross-v1.4.exe",
        url=WAYBACK + "ATI-Demo-DoubleCross-v1.4.exe",
        assets=["Sushi.ati", "Logo2.tga", "Audio/SceneIntro.mp3"],
        optional=["Logo2.tga"],
    ),
    "pipedream": Demo(
        name="pipedream",
        installer="ATI-9700-PipeDream-Demo-v1.1.exe",
        url=WAYBACK + "ATI-9700-PipeDream-Demo-v1.1.exe",
        assets=["Sushi.ati", "Audio/AnimusicIntro.mp3"],
    ),
    "toy-shop": Demo(
        name="toy-shop",
        installer="ati-demo-toyshop-v1.2.exe",
        url=WAYBACK + "ati-demo-toyshop-v1.2.exe",
        assets=["Sushi.ati", "Audio/SceneIntro.wav"],
    ),
    "subsurface-scattering": Demo(
        name="subsurface-scattering",
        installer="ATI-Demo-SubsurfaceScattering-v1.4.exe",
        url="https://web.archive.org/web/20140612021859id_/http://www2.ati.com/misc/demos/ATI-Demo-SubsurfaceScattering-v1.4.exe",
        assets=["Sushi.ati", "Audio/SceneIntro.wav", "Audio/SceneLoop.wav"],
    ),
    "dangerous-curves": Demo(
        name="dangerous-curves",
        installer="ATI-Demo-DangerousCurves-v1.3.exe",
        url=WAYBACK + "ATI-Demo-DangerousCurves-v1.3.exe",
        assets=["Sushi.ati", "Audio/SceneLoop.wav"],
    ),
    "bacteria": Demo(
        name="bacteria",
        installer="ATI-9700-Bacteria-SS-v1.1.exe",
        url=WAYBACK + "ATI-9700-Bacteria-SS-v1.1.exe",
        assets=["Sushi.ati"],
    ),
}


def _find(root: Path, name: str) -> Path | None:
    """Case-insensitive recursive lookup by basename or relative path."""
    wanted = Path(name)
    for path in root.rglob("*"):
        if not path.is_file():
            continue
        rel = path.relative_to(root)
        if str(rel).lower() == str(wanted).lower() or path.name.lower() == wanted.name.lower():
            return path
    return None


def _extract(installer: Path, into: Path) -> None:
    into.mkdir(parents=True, exist_ok=True)
    if shutil.which("7z"):
        subprocess.run(["7z", "x", f"-o{into}", str(installer)], check=True, stdout=subprocess.DEVNULL)
    elif shutil.which("cabextract"):
        subprocess.run(["cabextract", "-d", str(into), str(installer)], check=False)
    else:
        raise SystemExit("need 7z (or cabextract) to unpack the installer")


def _download(url: str, out: Path) -> None:
    print(f"downloading {url}", flush=True)
    with urllib.request.urlopen(url) as response, open(out, "wb") as f:
        shutil.copyfileobj(response, f)


def run(demo_name: str, argv: list[str] | None = None) -> int:
    demo = DEMOS[demo_name]
    ap = argparse.ArgumentParser(description=f"Download the original ATI {demo.name.replace(chr(45), chr(32)).title()} demo assets")
    ap.add_argument("output", nargs="?", default=f"data/{demo.name}", help="output directory (default: data/%s)" % demo.name)
    ap.add_argument("--installer", help="use an already downloaded installer instead of fetching it")
    args = ap.parse_args(argv)

    out_dir = Path(args.output)
    out_dir.mkdir(parents=True, exist_ok=True)

    local = args.installer or os.environ.get("SKIP_DOWNLOAD_INSTALLER") or os.environ.get("LOCAL_INSTALLER")
    with tempfile.TemporaryDirectory(prefix=f"sushi-{demo.name}-") as tmp:
        tmp_path = Path(tmp)
        installer = Path(local) if local else tmp_path / demo.installer
        if local:
            print(f"using local installer {installer}", flush=True)
        else:
            _download(demo.url, installer)

        print("extracting", flush=True)
        extracted = tmp_path / "x"
        _extract(installer, extracted)

        ati = _find(extracted, "Sushi.ati")
        if ati is None:
            raise SystemExit(f"Sushi.ati not found after extracting {installer}")
        demo_dir = ati.parent
        shutil.copyfile(ati, out_dir / "Sushi.ati")

        for asset in demo.assets:
            if asset == "Sushi.ati":
                continue
            found = _find(demo_dir, asset)
            if found is None:
                print(f"warning: {asset} not found; continuing without it", file=sys.stderr)
                continue
            target = out_dir / Path(asset)
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(found, target)

    print(f"assets ready in {out_dir}")
    for path in sorted(out_dir.rglob("*")):
        if path.is_file():
            print(f"  {path} {path.stat().st_size} bytes")
    return 0


def main(demo_name: str) -> int:
    return run(demo_name, sys.argv[1:])
