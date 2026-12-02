#!/usr/bin/env python3
"""Fetch the 1998 release of Stunt Racer 2000 and unpack it with RISC OS
file type suffixes (",ffb" and so on), as the port's tools expect.

Usage: python3 -I tools/fetch.py [DEST]   (DEST defaults to orig/SR2000-1998)

It needs curl(1) and either unzip(1) or 7-Zip: the archive is imploded, which
Python's zipfile cannot decompress. The file types come from the SparkFS extra
field (ID 0x4341: "ARC0", load address, exec address) of each entry. Text
files (&FFF) get no suffix, as on HostFS.
"""

import hashlib
import os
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
TOP = "!Sr2000/"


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


def main():
    dest = sys.argv[1] if len(sys.argv) > 1 else "orig/SR2000-1998"
    if os.path.exists(dest):
        sys.exit(f"{dest} already exists")

    with tempfile.TemporaryDirectory() as tmp:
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
