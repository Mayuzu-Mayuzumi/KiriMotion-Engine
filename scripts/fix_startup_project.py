#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Stage the standard startup-project selector on the pinned KiriKit host.
No game data, archive contents, or protection mechanism is accessed.
Preserve the upstream MPL header; this helper is MPL-2.0 as well.
"""
import argparse
from pathlib import Path

OLD = "    // The game opens by its startup archive: data.xp3 when the folder has one, else the folder.\n    std::string project = root;\n    for (const char *name : {\"data.xp3\", \"Data.xp3\", \"DATA.XP3\"}) {\n        if (access((root + name).c_str(), R_OK) == 0) {\n            project = root + name;\n            break;\n        }\n    }\n"
NEW = "    const auto selected = kirimotion::select_startup_project(root);\n    if (selected.error) {\n        hostLog(std::string(\"KIRIMOTION_PROJECT selection failed: \") + selected.error);\n        return SHIORIKRKR_ERROR_ARGUMENTS;\n    }\n    hostLog(std::string(\"KIRIMOTION_PROJECT kind=\") + selected.kind);\n    std::string project = selected.path;\n"
INCLUDE = '#include "shiorikrkr.h"'
NEW_INCLUDE = INCLUDE + '\n#include "kirimotion_startup_project.h"'

def transform(source: str) -> str:
    if source.count(OLD) != 1 or source.count(INCLUDE) != 1:
        raise ValueError("Unexpected or already patched KiriKit host")
    return source.replace(INCLUDE, NEW_INCLUDE, 1).replace(OLD, NEW, 1)

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("engine_root", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    host = args.engine_root / "Engine/shiorikrkr_host.mm"
    dest = host.parent / "kirimotion_startup_project.h"
    helper = Path(__file__).with_name("startup_project.h").read_bytes()
    patched = transform(host.read_text(encoding="utf-8"))
    if dest.exists():
        raise ValueError("Unexpected existing helper")
    if not args.check:
        dest.write_bytes(helper)
        host.write_text(patched, encoding="utf-8")
    print("Startup project selector: pinned source anchor verified")

if __name__ == "__main__":
    main()
