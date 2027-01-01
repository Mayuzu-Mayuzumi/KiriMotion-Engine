// SPDX-License-Identifier: MIT
#include "ForkCodecObserve.hpp"
#include <cstring>
#include <cstdio>
#include <string>
using mayu_fork_codec::observe;
static bool is(const mayu_fork_codec::Observation& a,const char* s) {
    return std::strcmp(a.comparison,s)==0;
}
extern "C" __attribute__((visibility("default"))) int km_fork_codec_selftest() {
    const std::string utf8="var x=\"\xe3\x81\x82\xe3\x81\x84\";";
    const std::string sjis="var x=\"\x82\xa0\x82\xa2\";";
    const auto expected=u"var x=\"\u3042\u3044\";";
    auto a=observe(utf8,"UTF-8",expected);
    auto b=observe(sjis,"Shift_JIS",expected);
    auto c=observe(sjis,"CP932",expected);
    if(!is(a,"match")||!is(b,"match")||!is(c,"match")) return 1;
    if(!is(observe(sjis,"Shift_JIS",u"wrong"),"different")) return 2;
    if(!is(observe("\x82","Shift_JIS",u"valid"),"rejected")) return 3;
    if(!is(observe("\xc0\xaf","UTF-8",u"valid"),"rejected")) return 4;
    if(!is(observe("a","UTF-16LE",u"a"),"not_run")) return 5;
    if(!is(observe("a","UTF-8",std::u16string_view(u"A\0",2)),"not_run")) return 6;
    if(!is(observe("","UTF-8",u"a"),"not_run")) return 7;
    if(!is(observe("a","UTF-8",u"\ufffd"),"not_run")) return 8;
    std::printf("PASS advisory comparison: 10 synthetic checks; CED=%s, %s, %s\n",
       a.detector,b.detector,c.detector);
    return 0;
}
#if !defined(KM_DEVICE_LINK_PROBE)
int main() { return km_fork_codec_selftest(); }
#endif
