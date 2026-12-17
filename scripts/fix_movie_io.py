#!/usr/bin/env python3
# Target: OWCramer/KiriKit c1393f79f669cbe801c71af08ff6e8ed8ab5e72d.
# Source changes to MPL-2.0 movie implementation; retain upstream notice.
import argparse
from pathlib import Path

REPLACEMENTS = [
  [
    "#include <condition_variable>\n",
    "#include <condition_variable>\n#include <cstdint>\n#include <cerrno>\n"
  ],
  [
    "        stream_ = stream;\n        name_ = name.AsStdString();\n        unsigned char *buffer = static_cast<unsigned char *>(av_malloc(1 << 16));\n        io_ = avio_alloc_context(buffer, 1 << 16, 0, this, &MovieCore::readPacket, nullptr, &MovieCore::seekStream);\n        format_ = avformat_alloc_context();\n        format_->pb = io_;",
    "        stream_ = stream;\n        name_ = name.AsStdString();\n        if (!stream_) return fail(\"couldn't open movie storage\");\n        unsigned char *buffer = static_cast<unsigned char *>(av_malloc(1 << 16));\n        if (!buffer) return fail(\"couldn't allocate movie buffer\");\n        io_ = avio_alloc_context(buffer, 1 << 16, 0, this, &MovieCore::readPacket, nullptr, &MovieCore::seekStream);\n        if (!io_) {\n            av_free(buffer);\n            return fail(\"couldn't allocate movie I/O\");\n        }\n        format_ = avformat_alloc_context();\n        if (!format_) return fail(\"couldn't allocate movie context\");\n        format_->pb = io_;"
  ],
  [
    "    static int readPacket(void *opaque, uint8_t *buffer, int size) {\n        auto *self = static_cast<MovieCore *>(opaque);\n        const tjs_uint read = self->stream_->Read(buffer, tjs_uint(size));\n        return read == 0 ? AVERROR_EOF : int(read);\n    }\n\n    static int64_t seekStream(void *opaque, int64_t offset, int whence) {\n        auto *self = static_cast<MovieCore *>(opaque);\n        if (whence & AVSEEK_SIZE) return int64_t(self->stream_->GetSize());\n        whence &= ~AVSEEK_FORCE;\n        int origin = TJS_BS_SEEK_SET;\n        if (whence == SEEK_CUR) origin = TJS_BS_SEEK_CUR;\n        else if (whence == SEEK_END) origin = TJS_BS_SEEK_END;\n        return int64_t(self->stream_->Seek(offset, origin));\n    }\n\n",
    "    static int readPacket(void *opaque, uint8_t *buffer, int size) {\n        auto *self = static_cast<MovieCore *>(opaque);\n        if (!self || !self->stream_ || !buffer || size <= 0) return AVERROR(EINVAL);\n        try {\n            const tjs_uint read = self->stream_->Read(buffer, tjs_uint(size));\n            // A local-file read error can arrive as unsigned -1.\n            if (read > tjs_uint(size)) return AVERROR(EIO);\n            return read == 0 ? AVERROR_EOF : int(read);\n        } catch (...) {\n            return AVERROR(EIO);\n        }\n    }\n\n    static int64_t seekStream(void *opaque, int64_t offset, int whence) {\n        auto *self = static_cast<MovieCore *>(opaque);\n        if (!self || !self->stream_) return AVERROR(EINVAL);\n        whence &= ~AVSEEK_FORCE;\n        try {\n            uint64_t result;\n            if (whence == AVSEEK_SIZE) {\n                result = self->stream_->GetSize();\n            } else {\n                int origin;\n                switch (whence) {\n                case SEEK_SET: origin = TJS_BS_SEEK_SET; break;\n                case SEEK_CUR: origin = TJS_BS_SEEK_CUR; break;\n                case SEEK_END: origin = TJS_BS_SEEK_END; break;\n                default: return AVERROR(EINVAL);\n                }\n                result = self->stream_->Seek(offset, origin);\n            }\n            // The storage API is unsigned, including its error sentinel.\n            if (result > uint64_t(INT64_MAX)) return AVERROR(EIO);\n            return int64_t(result);\n        } catch (...) {\n            return AVERROR(EIO);\n        }\n    }\n\n"
  ],
  [
    "    auto *player = new Player(owner, layer);\n    if (!player->open(ttstr(name))) {\n        player->Release();\n        TVPThrowExceptionMessage((ttstr(TJS_W(\"ShioriKrkr can't play this movie: \")) + name).c_str());\n    }\n    return player;",
    "    auto player = std::make_unique<Player>(owner, layer);\n    if (!player->open(ttstr(name))) {\n        TVPThrowExceptionMessage((ttstr(TJS_W(\"ShioriKrkr can't play this movie: \")) + name).c_str());\n        return nullptr;\n    }\n    return player.release();"
  ]
]

def transform(source):
    for old, new in REPLACEMENTS:
        if source.count(old) == 1 and source.count(new) == 0:
            source = source.replace(old, new, 1)
        elif source.count(new) == 1:
            continue
        else:
            raise ValueError("Unexpected upstream movie source: " + old.splitlines()[0])
    return source

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("root", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    path = args.root / "Engine/shiorikrkr_movie.cpp"
    source = path.read_text()
    changed = transform(source)
    if not args.check and changed != source:
        path.write_text(changed)
    print("Movie I/O source check OK" if args.check else "Movie I/O patch ready")

if __name__ == "__main__":
    main()
