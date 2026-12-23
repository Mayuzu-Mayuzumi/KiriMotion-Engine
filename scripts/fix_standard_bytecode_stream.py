# SPDX-License-Identifier: MPL-2.0
"""Prepare pinned TJS2 stream reads before compiling the engine."""
from pathlib import Path
import hashlib
import sys

def prepare(raw):
    if hashlib.sha256(raw).hexdigest() != 'c9630c69b4dd15252a230a5d65b8c35b16ef46a317d0c6cf88809cb4723d65e0':
        raise ValueError("Unexpected TJS2 stream revision")
    src = raw.decode()
    def change(old, new):
        nonlocal src
        if src.count(old) != 1:
            raise ValueError(old)
        src = src.replace(old, new)
    change('#include "tjs.h"', '#include "tjs.h"\n#include <spdlog/spdlog.h>\n#include <limits>')
    change('stream->Read(header, tTJSScriptBlock::BYTECODE_FILE_TAG_SIZE);', '''// Mayu Motion: count actual reads before classification. No payload logging.
                auto readExact = [&](tjs_uint8 *dst, tjs_uint length, bool probe) {
                    tjs_uint total = 0;
                    while(total < length) {
                        const auto got = stream->Read(dst + total, length - total);
                        if(probe && !total)
                            spdlog::info("MAYUMOTION_SCRIPT header-first={}", got);
                        if(!got || got > length - total) {
                            spdlog::info("MAYUMOTION_SCRIPT incomplete={}", probe ? "header" : "body");
                            TJS_eTJSError(TVPGetMessageByLocale("err_read_error"));
                        }
                        total += got;
                    }
                    if(probe) spdlog::info("MAYUMOTION_SCRIPT header-total={}", total);
                };
                readExact(header, tTJSScriptBlock::BYTECODE_FILE_TAG_SIZE, true);''')
    change('stream->Seek(0, TJS_BS_SEEK_SET);\n                    buff = new tjs_uint8[static_cast<unsigned int>(streamlen)];',
           '''if(streamlen > std::numeric_limits<tjs_uint>::max() ||
                       streamlen > std::numeric_limits<unsigned int>::max() ||
                       streamlen > std::numeric_limits<size_t>::max())
                        TJS_eTJSError(TVPGetMessageByLocale("err_read_error"));
                    if(stream->Seek(0, TJS_BS_SEEK_SET) != 0)
                        TJS_eTJSError(TJSSeekError);
                    buff = new tjs_uint8[static_cast<unsigned int>(streamlen)];''')
    change('stream->Read(buff, static_cast<tjs_uint>(streamlen));',
           'readExact(buff, static_cast<tjs_uint>(streamlen), false);')
    return src

if __name__ == "__main__":
    path = Path(sys.argv[1]) / "cpp/core/tjs2/tjs.cpp"
    result = prepare(path.read_bytes())
    if "--check" not in sys.argv:
        path.write_text(result)
