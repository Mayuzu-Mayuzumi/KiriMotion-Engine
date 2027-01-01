#!/usr/bin/env python3
"""Verify exact Git blob identities without cloning huge reference repositories."""
import hashlib
import json
from pathlib import Path
import re
import sys
import time
import urllib.request

root = Path(__file__).resolve().parents[1]
lock = json.loads((root / "forks.lock.json").read_text())
assert lock["schema"] == 1 and len(lock["forks"]) == 8
dest = Path(sys.argv[1])
dest.mkdir(parents=True, exist_ok=True)
rows = []
for item in lock["forks"]:
    repo, rev = item["repository"], item["revision"]
    assert re.fullmatch(r"Mayuzu-Mayuzumi/[A-Za-z0-9_-]+", repo)
    assert re.fullmatch(r"[0-9a-f]{40}", rev)
    for path, expected in item["files"].items():
        assert not Path(path).is_absolute() and ".." not in Path(path).parts
        assert re.fullmatch(r"[0-9a-f]{40}", expected)
        url = f"https://raw.githubusercontent.com/{repo}/{rev}/{path}"
        for attempt in range(3):
            try:
                req = urllib.request.Request(url, headers={"User-Agent": "fork-source-preflight"})
                with urllib.request.urlopen(req, timeout=45) as response:
                    data = response.read(4 * 1024 * 1024 + 1)
                break
            except OSError:
                if attempt == 2:
                    raise
                time.sleep(2)
        assert len(data) <= 4 * 1024 * 1024, path
        actual = hashlib.sha1(f"blob {len(data)}\0".encode() + data).hexdigest()
        if actual != expected:
            raise SystemExit(f"Blob mismatch: {repo} {path}: {actual} != {expected}")
        if path.endswith("shiorikrkr.h"):
            assert b"#define SHIORIKRKR_API_VERSION 4" in data
        rows.append({"repository": repo, "revision": rev, "path": path,
                     "git_blob": actual, "sha256": hashlib.sha256(data).hexdigest()})
        print(f"PASS {repo}@{rev[:12]} {path}")
(dest / "source-report.json").write_text(json.dumps(rows, indent=2) + "\n")
