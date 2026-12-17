# Standard XP3 stream preflight (v0.4.1 development)
This isolated regression harness compiles the original, pinned upstream
XP3 stream read/seek/segment-opening methods and zlib segment decompressor
against an in-memory read-only synthetic stream. It preserves upstream
attribution in the transient translation unit and does not change the engine
or any protection handling.

Five cases passed on Linux with undefined-behavior sanitizer enabled:
raw-only, zlib-only, two mixed orderings, and a segment above 1 MiB.
Each exercises non-contiguous physical offsets, sequential reads, backward
and relative seeks, segment crossing and EOF. Live archive parsing, real
filesystem I/O, cache behavior and iOS runtime remain untested by this harness.

The v0.4.0 device log reported equal file and segment counts, and a rejected
startup script representation. This does not establish a multi-segment
fault or a cause for the script rejection. Do not force an encoding, drop
control characters or attempt to bypass protection. No game material is
used. The existing successful iOS engine artifact and private IPA are unchanged.
Run this Linux-only preflight before considering any changes to the engine.

## Standard index bounds preflight
The separate index harness runs the original parser methods with bounds checks on generated raw, compressed and continued indices, including field-length validation and the continuation cleanup path. Three valid variants and nine malformed variants passed locally under address and undefined-behavior sanitizers (local leak detection disabled because of executor tracing). The harness also passes with the pinned Shiori patch applied, with SHIORIKRKR-specific branches excluded. Index header discovery, filesystem/archive cache, those branches and iOS runtime are not tested. The engine workflow applies the checked patch before compilation. This prevents unsafe reads and a continuation double-free; it does not explain the previously rejected script encoding or change protection policy, filters or archived data.
