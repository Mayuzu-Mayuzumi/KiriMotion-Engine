#!/usr/bin/env python3
"""Compile the actual patched AVIO callback bodies against a synthetic stream."""
import subprocess
import sys
import tempfile
from pathlib import Path
from fix_movie_io import transform

root = Path(sys.argv[1])
source = (root / "Engine/shiorikrkr_movie.cpp").read_text()
patched = transform(source)
assert transform(patched) == patched
start = patched.index("    static int readPacket(")
end = patched.index("    int64_t elapsedLocked()", start)
callbacks = patched[start:end]
harness = r'''
#include <cassert>
#include <cstdint>
#include <cerrno>
#include <cstdio>
#include <stdexcept>
using tjs_uint = unsigned;
#define AVERROR(e) (-(e))
#define AVERROR_EOF (-541478725)
#define AVSEEK_SIZE 0x10000
#define AVSEEK_FORCE 0x20000
enum { TJS_BS_SEEK_SET = 0, TJS_BS_SEEK_CUR = 1, TJS_BS_SEEK_END = 2 };
struct Mock {
    unsigned read = 0;
    uint64_t position = 0, size = 100;
    bool fail = false;
    int origin = -1;
    int64_t offset = 0;
    unsigned Read(void*, unsigned) { if (fail) throw 1; return read; }
    uint64_t GetSize() { if (fail) throw 1; return size; }
    uint64_t Seek(int64_t o, int w) { if (fail) throw 1; origin=w; offset=o; return position; }
};
struct MovieCore {
    Mock* stream_;
''' + callbacks + r'''
};
int main() {
    Mock s; MovieCore m{&s}; uint8_t buf[8]{};
    s.read = 4;
    assert(m.readPacket(&m, buf, 8) == 4);
    s.read = 0;
    assert(m.readPacket(&m, buf, 8) == AVERROR_EOF);
    s.read = unsigned(-1);
    assert(m.readPacket(&m, buf, 8) == AVERROR(EIO));
    s.read = 9;
    assert(m.readPacket(&m, buf, 8) == AVERROR(EIO));
    assert(m.readPacket(&m, buf, 0) == AVERROR(EINVAL));
    assert(m.readPacket(nullptr, buf, 8) == AVERROR(EINVAL));
    s.position = 42;
    assert(m.seekStream(&m, 42, SEEK_SET) == 42 && s.origin == 0);
    assert(m.seekStream(&m, -2, SEEK_CUR | AVSEEK_FORCE) == 42 && s.offset == -2 && s.origin == 1);
    assert(m.seekStream(&m, -3, SEEK_END) == 42 && s.origin == 2);
    assert(m.seekStream(&m, 0, AVSEEK_SIZE | AVSEEK_FORCE) == 100);
    assert(m.seekStream(&m, 0, 99) == AVERROR(EINVAL));
    s.position = uint64_t(-1);
    assert(m.seekStream(&m, 0, SEEK_SET) == AVERROR(EIO));
    s.size = uint64_t(-1);
    assert(m.seekStream(&m, 0, AVSEEK_SIZE) == AVERROR(EIO));
    s.fail = true;
    assert(m.readPacket(&m, buf, 8) == AVERROR(EIO));
    assert(m.seekStream(&m, 0, SEEK_SET) == AVERROR(EIO));
    assert(m.seekStream(&m, 0, AVSEEK_SIZE) == AVERROR(EIO));
    m.stream_ = nullptr;
    assert(m.readPacket(&m, buf, 8) == AVERROR(EINVAL));
    assert(m.seekStream(&m, 0, SEEK_SET) == AVERROR(EINVAL));
}
'''
with tempfile.TemporaryDirectory() as d:
    cpp = Path(d) / "test.cpp"
    exe = Path(d) / "test"
    cpp.write_text(harness)
    subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", str(cpp), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print("PASS: 18 synthetic movie I/O assertions; patch idempotent")
