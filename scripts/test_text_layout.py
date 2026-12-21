# SPDX-License-Identifier: MPL-2.0
"""Exercise actual upstream placement methods without a VM or private assets."""
import subprocess, sys, tempfile
from pathlib import Path
s=(Path(sys.argv[1])/'Engine/plugins/shiori_textrender.cpp').read_text()
def section(start, end):
    return s[s.index(start):s.index(end,s.index(start))]
code = r'''
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
using tjs_int=int;
using tjs_uint32=uint32_t;
struct KeyWait { int pos,time; };
''' +section('using u16 =','tjs_int intOf(')+r'''
struct Layout {
void fontChanged(){}
double textWidth(const u16&,int size){return size;}
int scaled(int size){return size;}
void add(int size, u16 txt=u"文") { Char c; c.size=size; c.cw=size; c.text=txt; place(c); }
''' +section('    void clear()','    void resetFont()')+section('    bool isIn(', '    tjs_int bounds(')+section('    Style default_, state_;','};\n\nstatic tjs_error ShioriTextRenderFactory')+r'''
};
int main(){
    Layout l; l.boxWidth_=52; l.default_.fontSize=26; l.clear();
    l.add(26);l.add(26);l.flushLine();l.add(26);l.flushLine();
    assert(l.chars_[2].x==0 && l.chars_[2].y==32);
    l.clear();l.add(42);l.flushLine();l.clear();l.breakLine();
    assert(l.lineTop_==32);
    l.clear();l.leading_=u"「";l.add(16);l.add(36,u"「");l.add(16);l.flushLine();
    assert(l.chars_[1].y==22 && l.chars_[2].x==36);
    l.clear();l.add(26);l.add(26);l.add(26);l.flushLine();
    assert(l.chars_[1].x==26 && l.chars_[2].y==32);
    l.clear();l.add(26);l.add(14);l.flushLine();
    assert(l.chars_[0].y==0 && l.chars_[1].y==12);
    l.clear();l.add(64);l.flushLine();assert(l.chars_[0].y==0);
    l.clear();l.rubySpan_=2;l.rubySpanChars_.push_back(0);l.clear();
    assert(!l.rubySpan_ && l.rubySpanChars_.empty());
}
'''
with tempfile.TemporaryDirectory() as d:
    exe=Path(d)/'layout'
    subprocess.run(['c++','-std=c++17','-x','c++','-','-o',str(exe)],input=code.encode(),check=True)
    subprocess.run([exe],check=True)
print('PASS: incremental wrapping, page reset, kinsoku, baseline and ruby state')
