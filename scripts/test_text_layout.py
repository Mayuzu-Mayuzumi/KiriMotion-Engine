# SPDX-License-Identifier: MPL-2.0
"""Exercise actual upstream placement methods without a VM or private assets."""
import subprocess, sys, tempfile
from pathlib import Path
s=(Path(sys.argv[1])/'Engine/plugins/shiori_textrender.cpp').read_text()
def section(start, end):
    return s[s.index(start):s.index(end,s.index(start))]
code = r'''
#include <cstdio>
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
std::vector<Char> page(int from,int to) {
''' +section('        std::vector<Char> adjusted;', '        if (compact)')+r'''
 return std::vector<Char>(output.begin()+from,output.begin()+to);
}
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

    int ncases=0;
    for (int i=1;i<=27;i++) for (int mask=0;mask<8;mask++) {
        auto t=rows(27,27+i);
        assert(t.chars_.back().line==2);
        for(auto &c:t.chars_) {
            c.delay=123+c.line; c.color=0x123456;
            if(mask & (1<<c.line)) c.ruby.push_back(Ruby{u"a",0,-12,10});
        }
        int end=t.chars_.size();
        auto a=t.page(0,end);
        auto b=t.page(0,end-1);
        auto d=t.page(end-1,end);
        assert(a.size()==t.chars_.size() && d.size()==1 && b.size()+1==a.size());
        assert(d.front().y==a.back().y && a.back().y!=68);
        for(size_t k=0;k<b.size();k++) assert(a[k].y==b[k].y && a[k].size==b[k].size);
        for(size_t j=0;j<a.size();++j){
            auto &c=a[j]; auto &original=t.chars_[j];
            assert(c.y+c.size<=66 && c.x+c.cw<=720 && c.size>=13);
            assert(c.color==original.color && c.delay==original.delay && c.text==original.text);
            for(auto &r:c.ruby){
                double prev=c.line ? a[27*c.line-1].y+a[27*c.line-1].size : 0;
                assert(c.y+r.y>=prev && r.y+r.size<=0);
            }
        }
        ++ncases;
    }
    int fitted=0, unchanged=0;
    for(int n=1;n<=27;++n) for(int mask=0;mask<16;++mask) {
        auto t=rows(27,54+n);
        for(auto &c:t.chars_) if(mask & (1<<c.line)) c.ruby.push_back(Ruby{u"a",0,-12,10});
        const int end=int(t.chars_.size());
        auto a=t.page(0,end);
        auto b=t.page(10,end-1);
        assert(a.back().line==3 && t.chars_.back().y==102);
        for(int k=10;k<end-1;++k)
            assert(a[k].y==b[k-10].y && a[k].size==b[k-10].size);
        int count=0;
        for(int bit=0;bit<4;bit++) count+=(mask>>bit)&1;
        if(count>2) { ++unchanged; assert(a.back().y==102); continue; }
        ++fitted;
        for(auto &c:a){
            assert(c.y+c.size<=66 && c.size>=13);
            for(auto &r:c.ruby){
                double floor=c.line ? a[27*c.line-1].y+a[27*c.line-1].size : 0;
                assert(c.y+r.y>=floor && r.y+r.size<=0);
            }
        }
    }
    std::printf("four rows: %d fitted, %d preserved at readability limit\n",fitted,unchanged);
    for(unsigned v=0;v<65536;v++){
        char buf[16]; std::snprintf(buf,sizeof buf,"%06x",v);
        assert(Layout::inlineColor(u16(buf,buf+6),0xffffff)==v);
    }
    std::printf("%d full pages fit, %d split pages fit; 65536 RGB values preserved\n",ncases,ncases);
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
