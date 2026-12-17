# Next version: standard startup project selection

This branch is intentionally separate from the verified v0.3.9 engine artifact and main branch. Do not build or merge it automatically. No private application source or game assets are included.

## Scope
The host currently tests three spellings of data.xp3 with access(R_OK) and falls back to the registered folder. Windows KiriKiri Z has broader automatic project selection. This implementation uses the standard C++17 filesystem API and the existing KiriKit host interface (no new dependencies). It selects, in order: content-data with a readable direct startup.tjs, a readable regular data.xp3, data with a readable direct startup.tjs, then the registered root. Names are compared case-insensitively for the ASCII candidate names only; existing staged symlinks can be followed for file type checks. A collision among eligible candidate names is rejected, not resolved arbitrarily. Asset-only folders do not override a registered root. A directory named data.xp3 is not treated as an archive. No executable, encrypted archive, script payload, or key is opened or transformed. Existing storage restrictions are unchanged.

This is deliberately a conservative subset of the ordinary Windows startup order, not full Windows emulation. No automatic data.exe or executable selection. Explicit project selection UI and nested archive search are out of scope. Selection of a subfolder may require further iOS validation of the existing host's root-relative behavior. The selector logs just its category or static error message.

## Linux test and host patch
Run from this branch:
```sh
tmp="$(mktemp -d)"
c++ -std=c++17 -Wall -Wextra -Werror scripts/test_startup_project.cpp -o "$tmp/test"
mkdir "$tmp/fixtures"
"$tmp/test" "$tmp/fixtures"
rm -rf "$tmp"
```
The test was run locally with 16 passing cases: root fallback, four archive spellings, incorrect type, content-data layout and priority, mixed-case loose layout, data layout, archive priority, asset-only folder, two ambiguity cases, existing staging symlink and missing root. Fixtures are synthetic names and data, not validated XP3 payloads.

For the next device build, after fetching the exact KiriKit commit c1393f79f669cbe801c71af08ff6e8ed8ab5e72d and before compiling, the existing workflows will need to invoke:
```sh
python3 scripts/fix_startup_project.py engine --check
python3 scripts/fix_startup_project.py engine
git -C engine diff --check
```
The transform was exercised locally against the exact pinned host source. Check mode did not modify it; apply mode staged the helper and replaced the single old selector; a second patch attempt was rejected. Neither GitHub Actions nor Codemagic workflow is changed yet, to avoid unnecessary existing preflight runs and accidental use of the candidate. **Do not run the existing engine workflow on this branch expecting the new selector until this step is integrated.** Full iOS compile and device launch remain unverified.

Sources: [KiriKit pinned host](https://github.com/OWCramer/KiriKit/blob/c1393f79f669cbe801c71af08ff6e8ed8ab5e72d/Engine/shiorikrkr_host.mm), [KiriKiri Z ordinary Windows startup selection](https://github.com/krkrz/krkrz/blob/fd5c4baa6a2ef5978db1bd043634351f48667daf/base/win32/SysInitImpl.cpp). Existing source headers are retained; new helper/test/transform are MPL-2.0. No third-party code added beyond the existing host integration.
