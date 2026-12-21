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
            int outside = 0, overlaps = 0, rubies = 0;
            int minSize = first.size, maxSize = first.size;
            for (tjs_int j = from; j < to; ++j) {
                const auto &item = chars_[size_t(j)];
                const double x2 = item.x + item.cw, y2 = item.y + item.size;
                right = std::max(right,x2);
                bottom = std::max(bottom,y2);
                minSize = std::min(minSize, int(item.size));
                maxSize = std::max(maxSize, int(item.size));
                if (!item.ruby.empty()) ++rubies;
                if ((boxWidth_ > 0 && x2 > boxWidth_) || (boxHeight_ > 0 && y2 > boxHeight_)) ++outside;
                if (!vertical_ && j > from) {
                    const auto &prev = chars_[size_t(j-1)];
                    if (prev.line == item.line && item.x < prev.x + prev.cw - 0.5) ++overlaps;
                }
            }
            bool unusual = outside || overlaps;
            if (unusual ? anomalies < 32 : reports < 48) {
                if (unusual) ++anomalies; else ++reports;
                char record[256];
                std::snprintf(record,sizeof record,
                    "Text output: box=%dx%d size=%d..%d extent=%.1f,%.1f outside=%d overlap=%d ruby=%d",
                    int(boxWidth_),int(boxHeight_),minSize,maxSize,right,bottom,outside,overlaps,rubies);
                TVPAddLog(ttstr(record));
            }
        }
        for (tjs_int i = from, n = 0; i < to; ++i, ++n) {''')
p.write_text(s)
