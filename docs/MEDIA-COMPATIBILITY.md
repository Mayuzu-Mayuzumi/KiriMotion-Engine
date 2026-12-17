# Audio/video compatibility review (next release, not v0.3.9)
 
## Pinned upstream sources
- KiriKit [c1393f7](https://github.com/OWCramer/KiriKit/tree/c1393f79f669cbe801c71af08ff6e8ed8ab5e72d): Engine/CMakeLists.txt, Engine/environ/shiori_audio.mm, Engine/shiorikrkr_movie.cpp, Engine/plugins/shiori_wavefilters.cpp, Engine/shiori_plugin_links.cpp and Scripts/krkr2/patches/krkr2/shiori.patch.
- krkr2 [3ac366c](https://github.com/2468785842/krkr2/tree/3ac366c439a142f1712ed3059cb80184cb102dbf): cpp/core/sound/WaveIntf.cpp, VorbisWaveDecoder.cpp, FFWaveDecoder.cpp, base/impl/StorageImpl.cpp.
- Shiori [d337d85](https://github.com/OWCramer/shiori/tree/d337d85d874b2dd7ad420707001b76da06843757): Scripts/ffmpeg/build-ios-ffmpeg.sh, fetch-ffmpeg.sh (FFmpeg n8.0.3).
- FFmpeg [avio.h](https://github.com/FFmpeg/FFmpeg/blob/n8.0.3/libavformat/avio.h).

## Findings
- Audio: WAV PCM/float, Ogg Vorbis, Opus (native core decoders) and existing waveform filters; Core Audio output and interruption/route handling already supplied by KiriKit. Plugin link aliases for wuvorbis/wuopus are intentional. iOS audible playback remains untested.
- Standalone MP3/WMA/AAC: not supported by the WaveSoundBuffer FFmpeg decoder in this pinned configuration. KiriKit explicitly excludes FFWaveDecoder (the old implementation uses removed FFmpeg APIs). Movie MP2/MP3/WMA decoders do not imply standalone audio support. Re-enabling old decoder is not a safe one-line change.
- Movies: custom storage-backed AVIO, overlay/layer presentation, built-in AlphaMovie. FFmpeg demuxers ASF/MPEG-PS/MPEG video; WMV1/2/3/VC1, MPEG1/2 video and WMA1/2/Pro/Lossless, MP2/3 audio decoders. Actual presentation is limited to YUV420P and selected PCM sample layouts; no MP4/H.264/AAC or AVI demuxing in this build. LayerExMovie (Kodi lineage) omitted by upstream. No additional codecs or external frameworks adopted without observed need.
- A confirmed boundary defect: local storage Read and Seek return unsigned values, but underlying POSIX failures can return -1. Existing movie AVIO read could return a raw negative sentinel and let exceptions escape the C callback; seek treated unknown origins as SET. Movie initialization also dereferenced unchecked FFmpeg allocation results and leaked Player on exceptions during open.
- Proposed patch guards invalid/oversized reads, unsigned error positions, unknown seek origins, exceptions, null allocation and storage. RAII for Player creation. Keeps same permitted formats and no network, no changes to game files, no exceptions suppressed as successful reads.
 
## Apply / verify
In a checkout of the exact pinned KiriKit source, from this repo:
```sh
python3 scripts/fix_movie_io.py /path/to/KiriKit --check
python3 scripts/test_movie_io.py /path/to/KiriKit
python3 scripts/fix_movie_io.py /path/to/KiriKit
git -C /path/to/KiriKit diff --check
```
Linux: exact-source transformation, check-mode unchanged, repeat application idempotent, 18 isolated callback assertions compiled with C++17 warnings-as-errors. Mock storage, not actual FFmpeg or iOS. Allocation/ownership edits reviewed but not independently runtime-tested. These changes are staged alongside previous next-release candidates; integrate in the next public engine workflow when needed, not wired into the current build workflow to avoid retriggering old text validation. No private workflow or paid runner.
 
## Licensing and next runtime decisions
No added dependency. KiriKit MPL-2.0 upstream notices remain; distribute the corresponding modified source as required. Shiori's FFmpeg configuration is LGPL-2.1-or-later with static linking; before distribution verify notices, corresponding sources and practical relinking mechanism for combined binaries, including upstream dependencies. Do not assume all obligations satisfied by a license text alone. Prioritize v0.3.9 device logs first; do not expand codecs just from a filename. Test with authorized or generated samples; no game-specific workaround or protection changes.
