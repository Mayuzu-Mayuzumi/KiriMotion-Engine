#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Verify pinned public source and license bytes without cloning full trees."""
import hashlib
import json
import pathlib
import urllib.request

lock = json.loads((pathlib.Path(__file__).resolve().parent.parent / "forks.lock.json").read_text())
assert lock["schema"] == 1 and len(lock["sources"]) == 8
for source in lock["sources"]:
    for path, expected in source["blobs"].items():
        url = "https://raw.githubusercontent.com/{}/{}/{}/{}".format(
            lock["owner"], source["name"], source["revision"], path)
        with urllib.request.urlopen(url, timeout=60) as reply:
            data = reply.read(8*1024*1024 + 1)
        if len(data) > 8*1024*1024:
            raise ValueError(f"Unexpected source size: {path}")
        actual = hashlib.sha1(f"blob {len(data)}\0".encode("ascii") + data).hexdigest()
        if actual != expected:
            raise ValueError(f"Source mismatch: {source['name']} {path}: {actual} != {expected}")
    print("VERIFIED SOURCE", source["name"], source["revision"], source["role"], flush=True)
print("PASS: 8 fork revisions, 16 source/license blobs; source identity is not runtime or license clearance.")
