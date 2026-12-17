# v0.4.0 startup candidate
- Preserve v0.3.9 release and existing validated artifacts.
- Reuse the previously Linux-tested standard folder/archive startup selector. No game-specific logic.
- Existing standard XP3 compressed input, TJS bytecode, and UTF-8/CP932/UTF-16 tests were successful on device; do not repeat unchanged tests merely to increase coverage.
- Reject silent decoded-text truncation before execution or compilation: compare the pinned text stream's returned UTF-16 unit count with the string's logical length. The stream calls FixLen() after copying; an embedded NUL can truncate the string before the existing visible-character diagnostic. Only a constant diagnostic is emitted. No script body, keys or protection information.
- Linux: both anchors verified on exact pinned krkr2 with the pinned Shiori script patch and existing diagnostics applied; six synthetic C++ cases passed. Full iOS compile/device test remains outstanding.
- Observed failing commercial game already selects root data.xp3. The alternate project selection improvement does not explain or resolve the observed unsupported script representation. Do not force encodings, strip controls, or bypass protection.
- Screen metrics, movie I/O and alternate loader remain staged separately; they do not address the observed early startup failure.
- Public manual build on this branch only, standard runner, artifact KiriKit-device-next-startup. Existing FFmpeg artifact is currently valid through 2026-12-22 UTC; check again before use. Do not replace the private app pinned engine until the candidate artifact is verified. Combine with display correction only after qualification.

## v0.4.1 plain-text detector consistency
- For BOM-less data, a detector result of ASCII with any byte above 0x7f is inconsistent. Route only this inconsistent result through the existing strict UTF-8/CP932 conversion; retain other detector labels and all protection handling unchanged.
- New synthetic assertions cover ASCII classification consistency, including high bytes in UTF-8/CP932 and invalid input; preserve explicit non-ASCII detector labels. Local pinned-source transform tests and isolated native encoding tests pass; full iOS runtime remains unverified.
- This is a generic plain-text correction, not a fix for the observed archive script with embedded NUL or another script that fails strict conversion. Do not force an encoding or alter archived data to make those cases execute.
