# SPDX-License-Identifier: MPL-2.0
"""Compile the patched engine's equality operator against synthetic keys."""
from pathlib import Path
import subprocess, sys, tempfile

base = Path(sys.argv[1])/'cpp/core/base'
source = (base/'XP3Archive.cpp').read_text()
header = (base/'XP3Archive.h').read_text()
storage = (base/'StorageIntf.cpp').read_text()
start = source.index('struct tTVPSegmentCacheSearchData {')
key = source[start:source.index('\n};',start)+3]
identity, = [line for line in header.splitlines() if 'ArchiveIdentity =' in line]
assert 'sdata.ArchiveIdentity = Owner->ArchiveIdentity;' in source
assert 'TVPArchiveCache.ForgetReplacedXP3(normalized);' in storage
program = '''
#include <memory>
#include <string>
#include <cassert>
using tjs_int=int;
using ttstr=std::string;
struct Archive {
''' + identity + '''
};
''' + key + '''
int main() {
    tTVPSegmentCacheSearchData a{};
    a.Name="data.xp3";
    {
        Archive first;
        a.ArchiveIdentity=first.ArchiveIdentity;
        auto b=a;
        assert(a==b);
        ++b.SegmentIndex;
        assert(!(a==b));
        b=a;
        ++b.StorageIndex;
        assert(!(a==b));
    }
    Archive other;
    auto b=a;
    b.ArchiveIdentity=other.ArchiveIdentity;
    assert(!(a==b));
}
'''
with tempfile.TemporaryDirectory() as d:
    exe = Path(d)/'test'
    subprocess.run(['c++','-std=c++17','-x','c++','-','-o',str(exe)],input=program.encode(),check=True)
    subprocess.run([exe],check=True)
