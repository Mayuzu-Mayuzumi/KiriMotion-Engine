# SPDX-License-Identifier: MPL-2.0
"""Generate the two synthetic archives and build the pinned native XP3 implementation."""
from pathlib import Path
import struct
import zlib
from fix_standard_xp3_index import transform

def chunk(name, data):
    return name + struct.pack("<Q",len(data)) + data

def fixture(script, compressed_index):
    out = bytearray(b"XP3\r\n \n\x1a\x8bg\x01" + bytes(8))
    index = bytearray()
    entries = [("Startup.tjs", script),
               ("system/Initialize.tjs", b"global.kmResult *= 7;".ljust(27180))]
    entries += [("assets/%04d.dat" % i,struct.pack("<I",i)) for i in range(3218)]
    for name, source in entries:
        packed = zlib.compress(source)
        info = struct.pack("<IQQH",0,len(source),len(packed),len(name)) + name.encode("utf-16-le")
        segm = struct.pack("<IQQQ",1,len(out),len(source),len(packed))
        adlr = struct.pack("<I",zlib.adler32(source))
        index += chunk(b"File",chunk(b"info",info)+chunk(b"segm",segm)+chunk(b"adlr",adlr))
        out += packed
    struct.pack_into("<Q",out,11,len(out))
    if compressed_index:
        packed = zlib.compress(index)
        return out + struct.pack("<BQQ",1,len(packed),len(index)) + packed
    return out + struct.pack("<BQ",0,len(index)) + index

def prepare(src, work):
    storage = (src/"StorageIntf.cpp").read_text()
    util = (src/"UtilStreams.cpp").read_text()
    def block(s, start, end):
        a = s.index(start)
        return s[a:s.index(end,a)]
    # Link the corresponding native base methods, not the UI or filesystem.
    (work/"archive_bases.inc").write_text(
        storage[:storage.index('#include "tjsCommHead.h"')] +
        block(storage,"ttstr TVPStringFromBMPUnicode(", "\n}")+"\n}\n"+
        block(storage,"void tTVPArchive::NormalizeInArchiveStorageName(", "tjs_int tTVPArchive::GetFirstIndexStartsWith(")+
        block(util,"tTVPMemoryStream::tTVPMemoryStream()", "tTVPPartialStream::tTVPPartialStream("))
    for h in ("XP3Archive.h","UtilStreams.h","StorageIntf.h"):
        (work/h).write_bytes((src/h).read_bytes())
    for h in ("MsgIntf.h","DebugIntf.h","EventIntf.h","SysInitIntf.h"):
        (work/h).write_text("// Test platform services in test_xp3_mount.cpp\n")
    (work/"XP3Archive.cpp").write_text(transform((src/"XP3Archive.cpp").read_text()))
    text = """static std::vector<uint8_t> expand(const std::vector<uint8_t>& bytes, unsigned long count) {
    std::vector<uint8_t> result(count);
    unsigned long length=count;
    assert(uncompress(result.data(),&length,bytes.data(),bytes.size())==Z_OK && length==count);
    return result;
}
"""
    for i, label in enumerate(("old","new")):
        script = b'global.kmResult = %d; Scripts.execStorage("system/initialize.tjs"); global.kmResult += 1;' % (5+i)
        script = script.ljust(1300)
        for kind, data in (("Script",script),("Archive",fixture(script, i))):
            packed = zlib.compress(data)
            text += ("const auto "+label+kind+" = expand({"+",".join(map(str,packed))+
                     "},"+str(len(data))+");\n")
    (work/"generated_mounts.inc").write_text(text)


def compile_mounts(src, work, tjs, libraries, verified):
    from bind_xp3_streams import bind
    import os
    import shlex
    import subprocess
    for mode in (["baseline", "isolated", "signed"] if verified else ["baseline", "isolated"]):
        dest = work / mode
        dest.mkdir()
        prepare(src, dest)
        header, source = dest/"XP3Archive.h", dest/"XP3Archive.cpp"
        flags = ["-DKM_BASELINE"] if mode == "baseline" else []
        if mode != "baseline":
            h,cpp = bind(header.read_text(),source.read_text(),mode=="signed")
            header.write_text(h)
            source.write_text(cpp)
        if mode == "signed":
            flags.append("-DKM_TEST_MOUNT_SIGNED")
        flags += shlex.split(os.environ.get("VM_CPPFLAGS",""))
        cmd = ["c++","-std=c++17","-O0","-pthread","-DTJS_TEXT_OUT_CRLF",
               "-D__STDC_CONSTANT_MACROS","-DUSE_UNICODE_FSTRING",
               "-I"+str(dest),"-I"+str(tjs),"-Iarchive/Sources",*flags,
               str(Path(__file__).with_suffix(".cpp"))]
        subprocess.run([*cmd,*libraries,"-lz","-o",str(dest/"test")],check=True)
        subprocess.run([str(dest/"test")],check=True,timeout=45)
