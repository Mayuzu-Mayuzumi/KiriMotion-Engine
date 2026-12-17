# v0.4.0 startup candidate
- Preserve v0.3.9 release and existing validated artifacts.
- Reuse the previously Linux-tested standard folder/archive startup selector. No game-specific logic.
- Existing standard XP3 compressed input, TJS bytecode, and UTF-8/CP932/UTF-16 tests were successful on device; do not repeat unchanged tests merely to increase coverage.
- Reject silent decoded-text truncation before execution or compilation: compare the pinned text stream's returned UTF-16 unit count with the string's logical length. The stream calls FixLen() after copying; an embedded NUL can truncate the string before the existing visible-character diagnostic. Only a constant diagnostic is emitted. No script body, keys or protection information.
- Linux: both anchors verified on exact pinned krkr2 with the pinned Shiori script patch and existing diagnostics applied; six synthetic C++ cases passed. Full iOS compile/device test remains outstanding.
- Observed failing commercial game already selects root data.xp3. The alternate project selection improvement does not explain or resolve the observed unsupported script representation. Do not force encodings, strip controls, or bypass protection.
- Screen metrics, movie I/O and alternate loader remain staged separately; they do not address the observed early startup failure.
- Public manual build on this branch only, standard runner, artifact KiriKit-device-next-startup. Existing FFmpeg artifact is currently valid through 2026-12-22 UTC; check again before use. Do not replace the private app pinned engine until the candidate artifact is verified. Combine with display correction only after qualification.
