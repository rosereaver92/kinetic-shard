"""Restore Kinetic Shard's three pinned AMD DLLs from its official Windows archive."""

from __future__ import annotations

import argparse
import hashlib
import json
import shutil
import tempfile
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
URL = "https://github.com/rosereaver92/kinetic-shard/releases/download/v0.1.0/KineticShard-Windows-x64.zip"
NAMES = {
    "amd_fidelityfx_loader_dx12.dll",
    "amd_fidelityfx_framegeneration_dx12.dll",
    "amd_fidelityfx_upscaler_dx12.dll",
}


def restore(source: Path, video: bool) -> None:
    entries = json.loads((ROOT / "docs/amd-runtime.json").read_text(encoding="utf-8"))
    if len(entries) != 3 or {entry["File"] for entry in entries} != NAMES:
        raise ValueError("Expected the three signed AMD providers in the runtime list")
    destination = ROOT / "bin"
    destination.mkdir(exist_ok=True)
    with (
        zipfile.ZipFile(source) as archive,
        tempfile.TemporaryDirectory(dir=destination) as directory,
    ):
        replacements = []
        for entry in entries:
            name = entry["File"]
            expected = entry["Sha256"].lower()
            output = destination / name
            if output.exists():
                if hashlib.sha256(output.read_bytes()).hexdigest() != expected:
                    raise FileExistsError(
                        f"A different {name} already exists. Back it up first."
                    )
                print(f"Already verified {name}")
                continue
            member = archive.getinfo("KineticShard/bin/" + name)
            if member.file_size > 100 * 1024 * 1024:
                raise ValueError(f"Unexpectedly large library {name}")
            data = archive.read(member)
            if hashlib.sha256(data).hexdigest() != expected:
                raise ValueError(f"SHA-256 mismatch for {name}")
            temp = Path(directory) / name
            temp.write_bytes(data)
            replacements.append((temp, output))
        if video:
            name = "KineticShard-Gameplay.mp4"
            output = ROOT / "media" / name
            if not output.exists():
                member = archive.getinfo("KineticShard/media/" + name)
                if member.file_size > 100 * 1024 * 1024:
                    raise ValueError("Unexpected playthrough size")
                clip = archive.read(member)
                if (
                    hashlib.sha256(clip).hexdigest()
                    != "9ed0e50cd3742bfc7ce39d277e1ecda7b7c5cff6acead6b515a2d9af7fe9ea87"
                ):
                    raise ValueError("Video hash mismatch")
                output.parent.mkdir(exist_ok=True)
                temp = Path(directory) / name
                temp.write_bytes(clip)
                replacements.append((temp, output))
        for temp, output in replacements:
            temp.rename(output)
            print(f"Restored and verified {output.name}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "zip",
        type=Path,
        nargs="?",
        help="Local Windows ZIP. Omit to download the release.",
    )
    parser.add_argument(
        "--video",
        action="store_true",
        help="Also restore the offline field guide video.",
    )
    args = parser.parse_args()
    if args.zip:
        restore(args.zip, args.video)
        return
    with tempfile.TemporaryDirectory() as directory:
        source = Path(directory) / "KineticShard-Windows-x64.zip"
        print(f"Downloading {URL}", flush=True)
        with (
            urllib.request.urlopen(URL, timeout=120) as reply,
            source.open("wb") as target,
        ):
            if not reply.geturl().startswith("https://"):
                raise ValueError("Expected an HTTPS download")
            shutil.copyfileobj(reply, target, 1024 * 1024)
        restore(source, args.video)


if __name__ == "__main__":
    main()
