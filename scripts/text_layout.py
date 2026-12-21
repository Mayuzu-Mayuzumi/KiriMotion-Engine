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
p.write_text(s)
