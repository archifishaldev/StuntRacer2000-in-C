#!/usr/bin/env python3
"""Extract an ADFS image using riscos-conv's ADFS reader directly."""

import os
import sys

try:
    from riscosconv.adfslib import ADFSdisc
except ImportError as exc:
    sys.exit(f"ADFS extraction needs riscos-conv installed: {exc}")


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: unpack_adf.py IMAGE.adf OUTDIR")

    image, out = sys.argv[1:]
    os.makedirs(out)
    with open(image, "rb") as stream:
        disc = ADFSdisc(stream)
        disc.extract_files(out, filetypes=True, separator=",")

    # HostFS represents text (&FFF) files without a type suffix.
    for root, _, files in os.walk(out):
        for name in files:
            if name.lower().endswith(",fff"):
                path = os.path.join(root, name)
                os.rename(path, path[:-4])


if __name__ == "__main__":
    main()
