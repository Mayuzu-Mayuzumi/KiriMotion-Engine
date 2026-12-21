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
''' +section('    void clear()','    void resetFont()')+section('    static tjs_uint32 inlineColor(', '    tjs_int bounds(')+section('    Style default_, state_;','};\n\nstatic tjs_error ShioriTextRenderFactory')+r'''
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
    auto rows=[](int first,int next){
        Layout t; t.boxWidth_=720; t.boxHeight_=66; t.default_.lineSpacing=8;
        t.default_.fontSize=26;t.clear();
        for(int i=0;i<first;i++) t.add(26);
        t.flushLine();t.breakLine();
        for(int i=0;i<next;i++) t.add(26);
        t.flushLine();return t;
    };
    for (int n : {26,27,28,29,30,31,32}) {
        auto t=rows(n,21);
        bool fit=t.fitShortSpill();
        assert(fit==(n>=28 && n<=31));
        if(fit) {
            assert(t.chars_.size()==size_t(n+21) && !t.overflow_);
            for(size_t j=0;j<t.chars_.size();j++) {
                auto &c=t.chars_[j];
                assert(c.line==int(j>=size_t(n)) && c.x+c.cw<=720 && c.y+c.size<=66);
            }
        }
    }
    Layout h; h.boxWidth_=720;h.boxHeight_=66;h.default_.lineSpacing=8;
    h.default_.fontSize=26;h.clear();
    for(int j=0;j<12;++j) h.add(26);
    h.flushLine();h.pendingIndent_=true;
    for(int j=0;j<34;++j) h.add(26);
    h.flushLine(); assert(h.overflow_ && h.softBreaks_==3);
    auto bad=h;bad.chars_.back().x+=10;assert(!bad.fitShortSpill());
    auto hard=h;hard.softBreaks_=1;assert(!hard.fitShortSpill());
    h.following_=u"。";h.chars_[29].text=u"。";
    assert(h.fitShortSpill() && !h.overflow_);
    for(auto &c:h.chars_) {
        assert(c.x+c.cw<=720 && c.y+c.size<=66);
        if(c.line==1) assert(c.x>=h.chars_[12].x-0.01);
    }
    assert(h.chars_[29].line==h.chars_[28].line);
    assert(Layout::inlineColor(u"",0xffffff)==0xffffff);
    assert(Layout::inlineColor(u"000000",0xffffff)==0);
    assert(Layout::inlineColor(u"0x000000",0xffffff)==0);
    assert(Layout::inlineColor(u"fFaA00",0)==0xffaa00);
    assert(Layout::inlineColor(u"-",123)==123);
    auto longLine=rows(33,20);
    std::vector<Char> out;
    assert(longLine.compactRows(out) && out.size()==longLine.chars_.size());
    assert(out.back().y+out.back().size<=66 && longLine.chars_.back().y==68);
    longLine.chars_.back().ruby.push_back(Ruby{u"x",0,-12,10});
    assert(longLine.compactRows(out) && out.back().y+out.back().ruby.front().y>=out[30].y+out[30].size);
    longLine.vertical_=true;assert(!longLine.compactRows(out));
    auto other=rows(15,29); assert(other.fitShortSpill() && other.chars_[15].line==1);
    auto explicitLines=rows(10,10);explicitLines.breakLine();explicitLines.add(26);
    explicitLines.flushLine();assert(!explicitLines.fitShortSpill() && !explicitLines.compactRows(out));
    auto v=rows(29,21);v.vertical_=true;assert(!v.fitShortSpill());
    auto mixed=rows(29,21);mixed.chars_[0].size=18;assert(!mixed.fitShortSpill());
}
'''
with tempfile.TemporaryDirectory() as d:
    exe=Path(d)/'layout'
    subprocess.run(['c++','-std=c++17','-x','c++','-','-o',str(exe)],input=code.encode(),check=True)
    subprocess.run([exe],check=True)
print('PASS: incremental wrapping, page reset, kinsoku, baseline and ruby state')
