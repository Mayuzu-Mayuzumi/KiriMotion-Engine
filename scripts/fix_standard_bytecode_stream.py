"""Fail closed on short reads and oversized standard TJS bytecode streams."""
import argparse
from pathlib import Path

def patch(source):
    start = source.index("bool tTJS::LoadByteCode(class tTJSBinaryStream")
    end = source.index("bool tTJS::LoadBinaryDictionayArray", start)
    block = source[start:end]
    replacements = [
        ("stream->Read(header, tTJSScriptBlock::BYTECODE_FILE_TAG_SIZE);",
         "stream->ReadBuffer(header, tTJSScriptBlock::BYTECODE_FILE_TAG_SIZE);"),
        ("stream->Seek(0, TJS_BS_SEEK_SET);",
         """if(streamlen > std::numeric_limits<tjs_uint>::max() ||
                       streamlen > std::numeric_limits<unsigned int>::max() ||
                       streamlen > std::numeric_limits<size_t>::max())
                        TJS_eTJSError(TVPGetMessageByLocale("err_read_error"));
                    stream->Seek(0, TJS_BS_SEEK_SET);"""),
        ("stream->Read(buff, static_cast<tjs_uint>(streamlen));",
         "stream->ReadBuffer(buff, static_cast<tjs_uint>(streamlen));"),
    ]
    for old, new in replacements:
        if block.count(old) != 1:
            raise ValueError("Unexpected upstream bytecode loader: " + old)
        block = block.replace(old, new, 1)
    result = source[:start] + block + source[end:]
    if "#include <limits>" not in result:
        if result.count("#include <cassert>") != 1:
            raise ValueError("Unexpected include layout")
        result = result.replace("#include <cassert>", "#include <cassert>\n#include <limits>", 1)
    return result

def patch_startup(source):
    # TVPExecuteStorage probes bytecode and opens text only on a miss.
    # A speculative text open here can reject valid binary startup scripts.
    probe = """            iTJSTextReadStream *stream = TVPCreateTextStreamForRead(place, "");
            stream->Destruct();
"""
    dispatch = "            TVPExecuteStorage(TVPStartupScriptName);"
    if source.count(probe + dispatch) != 1:
        raise ValueError("Unexpected startup dispatch")
    return source.replace(probe + dispatch, dispatch, 1)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("root", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    path = args.root / "cpp/core/tjs2/tjs.cpp"
    result = patch(path.read_text())
    startup = args.root / "cpp/core/base/ScriptMgnIntf.cpp"
    startup_result = patch_startup(startup.read_text())
    if not args.check:
        path.write_text(result)
        startup.write_text(startup_result)
