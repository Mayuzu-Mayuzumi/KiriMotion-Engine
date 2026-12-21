# SPDX-License-Identifier: MPL-2.0
"""Keep line geometry consistent across incremental TextRender requests."""
from pathlib import Path
import sys
p=Path(sys.argv[1])/'Engine/plugins/shiori_textrender.cpp'
s=p.read_text()
def edit(old,new):
    global s
    if s.count(old)!=1: raise ValueError(old)
    s=s.replace(old,new)
edit('#include "MsgIntf.h"', '#include "MsgIntf.h"\n#include "DebugIntf.h"\n#include <cstdio>')
edit('        chars_.clear();','''        chars_.clear();
        pending_.clear();
        lastLineHeight_ = 0;
        rubyText_.clear();
        rubyCount_ = rubySpan_ = 0;
        rubyCharIndex_ = 0;
        rubySpanChars_.clear();''')
edit('x_ + c.cw > boxWidth_ && !pending_.empty()', '''x_ + c.cw > boxWidth_ &&
            (!pending_.empty() || (!chars_.empty() && chars_.back().line == line_))''')
edit('        // Trailing spaces don\'t count at a soft break.', '''        // Carried glyphs must not enlarge the line they just left.
        if (!carry.empty()) {
            lineHeight_ = lastLineHeight_;
            for (const auto &kept : pending_)
                lineHeight_ = std::max<double>(lineHeight_, kept.size);
        }''')
edit('        return !overflow_;','''        // Numeric layout observations only. Never log text or font names.
        static thread_local unsigned samples = 0;
        if (chars_.size() > firstChar && samples < 64) {
            ++samples;
            const auto &first = chars_[firstChar];
            const auto &last = chars_.back();
            char record[256];
            std::snprintf(record, sizeof record,
                "Text layout: box=%dx%d default=%d size=%d scale=%.3f pitch=%d spacing=%d lineSize=%d first=%.1f,%.1f cw=%.1f last=%.1f,%.1f lines=%d overflow=%d",
                int(boxWidth_), int(boxHeight_), int(default_.fontSize), int(first.size),
                double(fontScale_), int(state_.pitch), int(state_.lineSpacing), int(state_.lineSize),
                first.x, first.y, first.cw, last.x, last.y, last.line-first.line+1, int(overflow_));
            TVPAddLog(ttstr(record));
        }
        return !overflow_;''')
edit('        for (tjs_int i = from, n = 0; i < to; ++i, ++n) {', '''        // Layout attempts can be discarded. Measure only geometry passed to the caller.
        static thread_local unsigned reports = 0, anomalies = 0;
        if (to > from && (reports < 48 || anomalies < 32)) {
            const auto &first = chars_[size_t(from)];
            double right = 0, bottom = 0;
            int outside = 0, overlaps = 0, rubies = 0, black = 0, toBlack = 0;
            int minSize = first.size, maxSize = first.size;
            for (tjs_int j = from; j < to; ++j) {
                const auto &item = chars_[size_t(j)];
                const double x2 = item.x + item.cw, y2 = item.y + item.size;
                right = std::max(right,x2);
                bottom = std::max(bottom,y2);
                minSize = std::min(minSize, int(item.size));
                maxSize = std::max(maxSize, int(item.size));
                if (!(item.color & 0xffffffu)) {
                    ++black;
                    if (j>0 && (chars_[size_t(j-1)].color & 0xffffffu)) ++toBlack;
                }
                if (!item.ruby.empty()) ++rubies;
                if ((boxWidth_ > 0 && x2 > boxWidth_) || (boxHeight_ > 0 && y2 > boxHeight_)) ++outside;
                if (!vertical_ && j > from) {
                    const auto &prev = chars_[size_t(j-1)];
                    if (prev.line == item.line && item.x < prev.x + prev.cw - 0.5) ++overlaps;
                }
            }
            bool unusual = outside || overlaps || toBlack;
            if (unusual ? anomalies < 32 : reports < 48) {
                if (unusual) ++anomalies; else ++reports;
                char record[256];
                std::snprintf(record,sizeof record,
                    "Text output: box=%dx%d size=%d..%d extent=%.1f,%.1f outside=%d overlap=%d ruby=%d black=%d toBlack=%d",
                    int(boxWidth_),int(boxHeight_),minSize,maxSize,right,bottom,outside,overlaps,rubies,black,toBlack);
                TVPAddLog(ttstr(record));
            }
        }
        for (tjs_int i = from, n = 0; i < to; ++i, ++n) {''')
edit('        rubyCount_ = rubySpan_ = 0;', '''        rubyCount_ = rubySpan_ = 0;
        softBreaks_ = 0;''')
edit('    int line_ = 0;', '''    unsigned softBreaks_ = 0;
    int line_ = 0;''')
edit('        // A ruby still being spanned', '''        if (line_ == 1 || line_ == 2) softBreaks_ |= 1u << (line_-1);
        // A ruby still being spanned''')
edit('    bool isIn(', '''    // Recover a short automatic spill in a two-line horizontal message.
    // Preserve hard breaks, character order, delays and attached ruby.
    bool fitShortSpill() {
        if (!overflow_ || !softBreaks_ || line_ != 2 || vertical_ || wordBreak_ ||
            align_ >= 0 || default_.valign >= 0 || state_.pitch || state_.lineSize ||
            boxWidth_ <= 0 || chars_.empty() || chars_.size() > 1024 || chars_.front().line != 0 ||
            chars_.back().line != 2 || pendingIndent_ || rubySpan_) return false;
        const int size = chars_.front().size;
        const double step = double(size) + state_.lineSpacing;
        if (size < 12 || state_.lineSpacing < 0 || step + size > boxHeight_ ||
            2*step + size <= boxHeight_) return false;
        size_t start[3] = {};
        double widths[3] = {}, offsets[3] = {};
        bool hasRuby=false;
        for (size_t i=0; i<chars_.size(); ++i) {
            const auto &c=chars_[i];
            if (c.line<0 || c.line>2) return false;
            if (!widths[c.line]) offsets[c.line]=c.x;
            hasRuby |= !c.ruby.empty();
            if (c.size!=size || c.graph || !(c.cw>0) ||
                std::abs(c.x-offsets[c.line]-widths[c.line])>0.01 || std::abs(c.y-step*c.line)>0.01) return false;
            if (!widths[c.line]) start[c.line]=i;
            widths[c.line]+=c.cw;
        }
        if (!start[1] || !start[2]) return false;
        // At most one existing boundary is removed; never split a new ruby span.
        size_t split=0;
        double widest=0;
        if (softBreaks_ & 2u) {
            split=start[1];
            widest=std::max(widths[0],widths[1]+widths[2]);
        }
        const double alternative=std::max(widths[0]+widths[1],widths[2]);
        if ((softBreaks_ & 1u) && (!split || alternative < widest)) {
            split=start[2];
            widest=alternative;
        }
        const double inset=offsets[1];
        if (offsets[0]!=0 || inset<0 || offsets[2]!=inset ||
            (indent_!=0 && indent_!=inset)) return false;
        if (inset>0) {
            // Two automatic wraps with a common hanging indent. Keep the
            // anchor attached to the preceding glyph and respect kinsoku.
            if (softBreaks_!=3 || hasRuby || inset>=widths[0]) return false;
            const double total=widths[0]+widths[1]+widths[2];
            double left=0;
            widest=total+inset;
            split=0;
            for (size_t j=1;j<chars_.size();++j) {
                left+=chars_[j-1].cw;
                if (left<=inset || isIn(leading_,chars_[j-1].text) ||
                    isIn(following_,chars_[j].text)) continue;
                const double width=std::max(left,inset+total-left);
                if (width<widest) { widest=width; split=j; }
            }
        }
        if (!split || !(widest>0)) return false;
        const int fitted=int(std::floor(size*std::min(1.0,(boxWidth_-0.5)/widest)));
        if (fitted < size*0.875) return false;
        const double ratio=double(fitted)/size;
        double x=0;
        for (size_t i=0; i<chars_.size(); ++i) {
            if (i==split) x=inset*ratio;
            auto &c=chars_[i];
            c.line=i>=split ? 1 : 0;
            c.y=step*c.line;
            c.x=x;
            c.size=fitted;
            c.cw*=ratio;
            x+=c.cw;
            for (auto &r:c.ruby) {
                r.x*=ratio; r.y*=ratio;
                r.size=std::max(1,int(std::lround(r.size*ratio)));
            }
        }
        indent_*=ratio;
        line_=1; lineTop_=step; x_=x;
        lastLineHeight_=lineHeight_=size;
        softBreaks_=0; overflow_=false;
        return true;
    }

    bool isIn(''')
edit('        // Numeric layout observations only.', '''        if (firstChar == 0 && fitShortSpill()) {
            static thread_local unsigned fits=0;
            if (fits<32) { ++fits; TVPAddLog(ttstr("Text layout: short spill fitted")); }
        }
        // Numeric layout observations only.''')
p.write_text(s)
