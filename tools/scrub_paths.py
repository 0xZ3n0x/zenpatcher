#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Takes the folders of the machine that built an elf out of it.

usage: scrub_paths.py <file.elf>

The SDK's prebuilt libc++abi and libunwind carry the temporary folder they were
built in inside their assertion messages, and a build can leave a home folder
behind. Each such folder is overwritten in place by "/build___/" of the same
length, so nothing in the file moves. Exits with an error when the file still
holds this machine's home folder, its user name between slashes, this
repository's folder or "/tmp/".
"""
import getpass
import os
import re
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Folder prefixes, each up to and including its last slash.
FOLDERS = [
    rb"/tmp/(?:[^/\0\s]+/)*?tmp\.[A-Za-z0-9]+/",
    rb"/home/[^/\0\s]+/",
    rb"/Users/[^/\0\s]+/",
]


def same_length(match):
    n = len(match.group(0))
    return (b"/build" + b"_" * n)[: n - 1] + b"/"


def leftovers(data):
    marks = {os.path.expanduser("~").encode(), REPO.encode(), b"/" + getpass.getuser().encode() + b"/", b"/tmp/"}
    return sorted(m.decode() for m in marks if len(m) > 1 and m in data)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    path = sys.argv[1]
    with open(path, "rb") as f:
        data = f.read()
    replaced = 0
    for folder in FOLDERS:
        data, n = re.subn(folder, same_length, data)
        replaced += n
    with open(path, "wb") as f:
        f.write(data)
    print(f"{path}: {replaced} folder(s) replaced")
    left = leftovers(data)
    if left:
        sys.exit(f"{path}: still holds {left}")


if __name__ == "__main__":
    main()
