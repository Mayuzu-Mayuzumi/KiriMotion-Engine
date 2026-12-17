#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Run the exact inserted guard with a synthetic UTF-16 reader on Linux."""
import subprocess
import tempfile
from pathlib import Path
from fix_script_text_integrity import transform

fixture = "    stream->Read(buffer, 0);\n        stream->Read(buffer, 0);\n"
patched = transform(fixture)
guard = patched.split("        const auto readUnits")[0]
assert patched.count("text-length-mismatch") == 2
try:
    transform(patched)
except ValueError:
    pass
else:
    raise AssertionError("patch must reject unexpected/already patched source")
cpp = r'''
#include <string>
#include <stdexcept>
#include <cassert>
using tjs_uint = unsigned int;
#define TJS_W(x) u##x
namespace spdlog { void info(const char*) {} }
void TVPThrowExceptionMessage(const char16_t*) { throw std::runtime_error("invalid"); }
struct Buffer {
    std::u16string text;
    size_t GetLen() const { return text.size(); }
};
struct Reader {
    std::u16string input;
    tjs_uint Read(Buffer& b, int) {
        b.text = std::u16string(input.c_str());
        return input.size();
    }
};
bool accepts(std::u16string input) {
    Reader reader{input};
    auto stream = &reader;
    Buffer buffer;
    try {
''' + guard + r'''
        return true;
    } catch (const std::runtime_error&) { return false; }
}
int main() {
    assert(accepts(u"var a = 1;"));
    assert(accepts(u""));
    assert(accepts(u"日本語"));
    assert(!accepts(std::u16string(u"a\0b", 3)));
    assert(!accepts(std::u16string(u"\0a", 2)));
    assert(!accepts(std::u16string(u"a\0", 2)));
}
'''
with tempfile.TemporaryDirectory() as tmp:
    src = Path(tmp) / "test.cpp"
    exe = Path(tmp) / "test"
    src.write_text(cpp, encoding="utf-8")
    subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror", str(src), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print("Script text integrity: 6 synthetic C++ cases PASS; patch rejects repeat")
