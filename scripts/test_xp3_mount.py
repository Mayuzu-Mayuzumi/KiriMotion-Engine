# SPDX-License-Identifier: MPL-2.0
"""Generate synthetic archives and build the pinned native XP3 implementation."""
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

def padded_script(prefix, length, target):
    """Adjust only inert ASCII comments to hit a specified zlib member size."""
    import random
    assert 0 < target < length <= 32768
    for seed in range(8):
        rng = random.Random(seed)
        letters = b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"
        noise = bytes(rng.choice(letters) for _ in range(length))
        start = prefix + b"\n//"
        lo, hi = 0, length-len(start)-1
        while lo <= hi:
            mid = (hi+lo)//2
            script = (start+noise[:mid]).ljust(length-1)+b"\n"
            size = len(zlib.compress(script))
            if size == target:
                return script
            if size < target:
                lo = mid+1
            else:
                hi = mid-1
    raise ValueError("Could not generate the requested standard zlib fixture")


def linked_fixture(script, init):
    # Empty continued index, then a zlib index. The first unrelated member's
    # declared size differs from its segment. Never open it as a script.
    data = bytearray(b"XP3\r\n \n\x1a\x8bg\x01"+struct.pack("<QBQQ",19,128,0,0))
    index = bytearray()
    entries = [("assets/inconsistent.bin",b"test"),("startup.tjs",script),
               ("system/initialize.tjs",init),
               ("story/start.ks",b"start"), ("story/title.ks",b"title")]
    # Short scripts with a non-ASCII literal can look like a legacy western
    # code page to a statistical detector. Check the VM value, not just length.
    template = 'global.kmLabel = "{}"; global.kmResult = 6; Scripts.execStorage("system/initialize.tjs"); global.kmResult += 1;'
    for charset, word in (("utf-8","空"),("cp932","北"),("utf-16le","駅"),("utf-16be","朝")):
        bom = {"utf-16le":b"\xff\xfe", "utf-16be":b"\xfe\xff"}.get(charset,b"")
        entries.append(("cases/"+charset+".tjs",bom+template.format(word).encode(charset)))
    bad = b'global.kmPartial = 1;'.ljust(604) + b"\0"
    entries.append(("cases/startup.tjs",bad.ljust(1300)))
    entries.extend(("assets/%04d.bin"%i,struct.pack("<I",i)) for i in range(3220-len(entries)))
    for i,(name,source) in enumerate(entries):
        packed = zlib.compress(source)
        extra = int(i == 0)
        info = struct.pack("<IQQH",0,len(source)+extra,len(packed)+extra,len(name))
        info += name.encode("utf-16-le")
        # Two unprotected metadata variants that the conservative external
        # inspector skips. The native parser must still read the correct file.
        if name == "startup.tjs":
            info += bytes(2)
        note = chunk(b"note",b"fixture") if name == "system/initialize.tjs" else b""
        segment = struct.pack("<IQQQ",1,len(data),len(source),len(packed))
        index += chunk(b"File",chunk(b"info",info)+note+chunk(b"segm",segment)+
                       chunk(b"adlr",struct.pack("<I",zlib.adler32(source))))
        data += packed
    struct.pack_into("<Q",data,28,len(data))
    packed = zlib.compress(index)
    return data+struct.pack("<BQQ",1,len(packed),len(index))+packed


def prepare(src, work, mode="baseline"):
    storage = (src/"StorageIntf.cpp").read_text()
    if mode != "baseline":
        from bind_xp3_streams import bind_storage
        storage = bind_storage(storage, mode == "signed")
    util = (src/"UtilStreams.cpp").read_text()
    def block(s, start, end):
        a = s.index(start)
        return s[a:s.index(end,a)]
    # Compile the same read-side text and binary factories as the device
    # build. Keep unrelated platform services and write streams out of the VM.
    from fix_standard_text_stream import transform as fix_text
    reader = fix_text((src/"TextStream.cpp").read_text())
    binary = (src/"BinaryStream.cpp").read_text()
    (work/"BinaryStream.h").write_bytes((src/"BinaryStream.h").read_bytes())
    (work/"native_read.inc").write_text(
        binary[:binary.index('#include "tjsCommHead.h"')] +
        block(binary,"tTJSBinaryStream *TVPCreateBinaryStreamForRead(",
              "tTJSBinaryStream *TVPCreateBinaryStreamForWrite(") +
        block(reader,"static std::string G_DefaultReadEncoding", "class tTVPTextWriteStream") +
        block(reader,"iTJSTextReadStream *TVPCreateTextStreamForRead(",
              "iTJSTextWriteStream *TVPCreateTextStreamForWrite(") +
        reader[reader.index("void TVPSetDefaultReadEncoding("):])
    # Exercise the engine storage implementation up to the script bindings.
    (work/"archive_bases.inc").write_text(
        storage[:storage.index('#include "tjsCommHead.h"')] +
        block(storage,"#define TVP_DEFAULT_ARCHIVE_CACHE_NUM", "// tTJSNC_Storages")+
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
    from add_script_diagnostics import transform as diagnose
    from fix_script_text_integrity import transform as check_integrity
    manager = check_integrity(diagnose((src/"ScriptMgnIntf.cpp").read_text()))
    # Use the engine's binary/text dispatch, with the same truncation guard as
    # the device build. Keep the attribution on the transient source fragment.
    (work/"storage_call.inc").write_text(
        manager[:manager.index('#include "tjsCommHead.h"')] +
        block(manager,"void TVPExecuteStorage(const ttstr &name, iTJSDispatch2 *context,",
              "void TVPCompileStorage("))
    import os
    sizes = os.environ.get("XP3_FIXTURE_PACKED","600,9000")
    a, b = map(int,sizes.split(","))
    startup = padded_script(('global.kmResult = 6; Scripts.execStorage("system/initialize.tjs"); '
                             'global.kmResult += (global.kmWord == "始発" ? 1 : 0);'
                             ).encode("utf-8-sig"),1300,a)
    init = padded_script('global.kmWord = "始発"; global.kmResult *= 7;'.encode("utf-8-sig"),27180,b)
    for label,data in (("linkedStartup",startup),("linkedInit",init),
                       ("linkedArchive",linked_fixture(startup,init))):
        packed = zlib.compress(data)
        text += ("const auto "+label+" = expand({"+",".join(map(str,packed))+
                 "},"+str(len(data))+");\n")
    text += "const unsigned packedSizes[2] = {"+str(a)+","+str(b)+"};\n"
    (work/"generated_mounts.inc").write_text(text)


def compile_mounts(src, work, tjs, libraries, verified):
    from bind_xp3_streams import bind
    import os
    import shlex
    import subprocess
    for mode in (["baseline", "isolated", "signed"] if verified else ["baseline", "isolated"]):
        dest = work / mode
        dest.mkdir()
        prepare(src, dest, mode)
        header, source = dest/"XP3Archive.h", dest/"XP3Archive.cpp"
        flags = ["-DKM_BASELINE"] if mode == "baseline" else []
        if mode != "baseline":
            h,cpp = bind(header.read_text(),source.read_text(),mode=="signed")
            header.write_text(h)
            source.write_text(cpp)
        if mode == "signed":
            flags.append("-DKM_TEST_MOUNT_SIGNED")
        if "#ifdef SHIORIKRKR" in source.read_text():
            flags.append("-DSHIORIKRKR")
            print("Testing pinned Shiori XP3 and storage methods:",mode,flush=True)
        flags += shlex.split(os.environ.get("VM_CPPFLAGS",""))
        cmd = ["c++","-std=c++17","-O0","-pthread","-DTJS_TEXT_OUT_CRLF",
               "-D__STDC_CONSTANT_MACROS","-DUSE_UNICODE_FSTRING",
               "-I"+str(dest),"-I"+str(tjs),"-Iarchive/Sources",*flags,
               str(Path(__file__).with_suffix(".cpp"))]
        subprocess.run([*cmd,*libraries,"-lz","-o",str(dest/"test")],check=True)
        subprocess.run([str(dest/"test")],check=True,timeout=45)
