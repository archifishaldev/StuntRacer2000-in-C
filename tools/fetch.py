#!/usr/bin/env python3
"""Fetch a Stunt Racer 2000 release and unpack it with RISC OS file type
suffixes (",ffb" and so on), as the port's tools expect.

Usage: python3 -I tools/fetch.py [--1994] [DEST]
       (defaults to the 1998 Zappo ZIP in orig/SR2000-1998)

The 1998 ZIP needs curl(1) and either unzip(1) or 7-Zip. The 1994 ADFS image
needs curl(1) and riscos-conv. The ZIP's file types come from the SparkFS extra
field (ID 0x4341: "ARC0", load address, exec address). Text files (&FFF) get
no suffix, as on HostFS.
"""

import argparse
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile

URL = ("https://arcarc.nl/archive/Games/S/Stunt%20Racer%202000/"
       "Stunt%20Racer%202000%20%28%29%28Fourth%20Dimension%29"
       "%28Zappo%20Crack%29.zip")
SHA256 = "ce65bc83c236cf0026673795913592e1561101e7d15e8903596195e1ab8b1252"
ADFS_SHA256 = "54c81dd3d50a247a9d11c99a8de553fdee61dd3f4ea5b3360188377af4638818"
TOP = "!Sr2000/"
ADFS_URL = ("https://arcarc.nl/archive/Games/S/Stunt%20Racer%202000/"
            "Stunt%20Racer%202000%20%281994%29%28Fourth%20Dimension%29"
            "%28RPC%20compatible%29.adf")


def filetype(extra):
    """Return the RISC OS file type in a zip extra field, or None."""
    while len(extra) >= 4:
        hid, size = struct.unpack_from("<HH", extra)
        data = extra[4:4 + size]
        if hid == 0x4341 and data[:4] == b"ARC0" and len(data) >= 8:
            load, = struct.unpack_from("<I", data, 4)
            if load >> 20 == 0xFFF:
                return (load >> 8) & 0xFFF
        extra = extra[4 + size:]
    return None


def child_named(path, name):
    """Find a child path without depending on the archive's letter case."""
    wanted = name.casefold()
    for entry in os.listdir(path):
        if entry.casefold() == wanted:
            return os.path.join(path, entry)
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--1994", action="store_true", dest="release_1994",
                        help="fetch and unpack the 1994 ADFS disc image")
    parser.add_argument("dest", nargs="?", help="destination directory")
    args = parser.parse_args()
    repo_root = Path(__file__).resolve().parent.parent
    dest = args.dest or str(repo_root / ("orig/SR2000-1994" if args.release_1994
                                         else "orig/SR2000-1998"))
    if os.path.exists(dest):
        sys.exit(f"{dest} already exists")

    with tempfile.TemporaryDirectory() as tmp:
        if args.release_1994:
            adf = os.path.join(tmp, "sr2000-1994.adf")
            out = os.path.join(tmp, "out")
            # argv is not shell-interpreted; the URL is fixed and adf is temporary.
            subprocess.run(["curl", "-fsSL", "-o", adf, ADFS_URL],
                           check=True, shell=False)
            if os.path.getsize(adf) != 1600 * 1024:
                sys.exit("downloaded ADFS image is not 1600K")
            with open(adf, "rb") as f:
                if hashlib.sha256(f.read()).hexdigest() != ADFS_SHA256:
                    sys.exit("ADFS image checksum mismatch")
            # Do not pass -I here: it hides user-site packages installed by pip.
            subprocess.run([sys.executable, Path(__file__).parent / "unpack_adf.py",
                            adf, out], check=True, shell=False)
            application = child_named(out, "!SR2000")
            extras = child_named(out, "Extras1")
            if application is None or extras is None:
                sys.exit("ADFS image is missing !SR2000 or Extras1")
            extras_application = child_named(extras, "!SR2000")
            tracks_s2 = (child_named(extras_application, "Tracks-S2")
                         if extras_application is not None else None)
            if tracks_s2 is None:
                sys.exit("ADFS Extras1 is missing !SR2000/Tracks-S2")

            dest_path = os.path.abspath(dest)
            dest_parent = os.path.dirname(dest_path)
            os.makedirs(dest_parent, exist_ok=True)
            stage = tempfile.mkdtemp(prefix=".SR2000-1994-", dir=dest_parent)
            try:
                for name in os.listdir(application):
                    shutil.move(os.path.join(application, name), stage)
                shutil.move(tracks_s2, os.path.join(stage, "Tracks-S2"))
                if os.path.exists(dest_path):
                    sys.exit(f"{dest} already exists")
                os.rename(stage, dest_path)
            finally:
                shutil.rmtree(stage, ignore_errors=True)
            print(f"unpacked to {dest}")
            return

        zpath = os.path.join(tmp, "sr2000.zip")
        out = os.path.join(tmp, "out")
        subprocess.run(["curl", "-fsSL", "-o", zpath, URL], check=True, shell=False)
        with open(zpath, "rb") as f:
            if hashlib.sha256(f.read()).hexdigest() != SHA256:
                sys.exit("archive checksum mismatch")

        if shutil.which("unzip"):
            subprocess.run(["unzip", "-q", zpath, "-d", out], check=True, shell=False)
        elif shutil.which("7z"):
            subprocess.run(["7z", "x", "-y", f"-o{out}", zpath], check=True, shell=False)
        elif shutil.which("7za"):
            subprocess.run(["7za", "x", "-y", f"-o{out}", zpath], check=True, shell=False)
        else:
            sys.exit("archive extraction needs unzip or 7-Zip (7z) on PATH")

        for info in zipfile.ZipFile(zpath).infolist():
            if info.is_dir() or not info.filename.startswith(TOP):
                continue
            ft = filetype(info.extra)
            if ft is not None and ft != 0xFFF:
                path = os.path.join(out, info.filename)
                os.rename(path, f"{path},{ft:03x}")

        os.makedirs(os.path.dirname(os.path.abspath(dest)), exist_ok=True)
        shutil.move(os.path.join(out, TOP), dest)
    print(f"unpacked to {dest}")


if __name__ == "__main__":
    main()
