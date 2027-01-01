// SPDX-License-Identifier: MIT
// Independent test harness for standard, synthetic text. No file/XP3 reader,
// game data, execution or authorization changes. A detector is advisory only.
#include "compact_enc_det/compact_enc_det.h"
#include <unicode/ucnv.h>
#include <unicode/ucnv_err.h>
#include <unicode/uversion.h>
#include <cassert>
#include <cstdio>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

struct Guess {
    Encoding encoding;
    bool reliable;
    int examined;
};
static Guess detect(std::string_view bytes) {
    assert(bytes.size() <= 8u*1024*1024);
    Guess result{UNKNOWN_ENCODING,false,0};
    result.encoding=CompactEncDet::DetectEncoding(
        bytes.data(), static_cast<int>(bytes.size()), nullptr,nullptr,nullptr,
        UNKNOWN_ENCODING,JAPANESE,CompactEncDet::QUERY_CORPUS,true,
        &result.examined,&result.reliable);
    return result;
}
// Explicit code page, strictly checked; NEVER retry a failed conversion in
// another charset here. Preserve caller output on error. ICU callback STOP
// is required because its default callback may substitute malformed bytes.
static bool strict(std::string_view bytes, const char* charset, std::u16string& out) {
    if (bytes.empty() || bytes.size()>8u*1024*1024) return false;
    UErrorCode error=U_ZERO_ERROR;
    std::unique_ptr<UConverter,decltype(&ucnv_close)> converter(ucnv_open(charset,&error),ucnv_close);
    if (U_FAILURE(error) || !converter) return false;
    ucnv_setToUCallBack(converter.get(),UCNV_TO_U_CALLBACK_STOP,nullptr,nullptr,nullptr,&error);
    ucnv_setFallback(converter.get(),false);
    if (U_FAILURE(error)) return false;
    const auto n=static_cast<int32_t>(bytes.size());
    std::vector<UChar> buffer(bytes.size()+1);
    const auto count=ucnv_toUChars(converter.get(),buffer.data(),static_cast<int32_t>(buffer.size()),bytes.data(),n,&error);
    if (U_FAILURE(error) || count<=0 || static_cast<std::size_t>(count)>=buffer.size()) return false;
    std::u16string candidate;
    candidate.reserve(static_cast<std::size_t>(count));
    for (int32_t i=0;i<count;++i) {
        const auto c=static_cast<char16_t>(buffer[i]);
        if (c==0xfffd || (c<0x20 && c!=u'\t' && c!=u'\r' && c!=u'\n') || (c>=0x7f && c<=0x9f))
            return false;
        candidate.push_back(c);
    }
    out.swap(candidate);
    return true;
}
int main() {
    // Independent test strings, not game data.
    const std::string utf8="var title=\"\xe3\x81\x82\xe3\x81\x84\";\n";
    const std::string sjis="var title=\"\x82\xa0\x82\xa2\";\n";
    std::string utf8long, sjislong;
    for (int i=0;i<64;++i) { utf8long+=utf8; sjislong+=sjis; }
    for (const auto& sample:{utf8long,sjislong}) {
        const auto g=detect(sample);
        assert(g.examined>=0 && static_cast<std::size_t>(g.examined)<=sample.size());
        std::printf("CED=%s reliable=%d examined=%d\n",EncodingName(g.encoding),g.reliable,g.examined);
    }
    std::u16string out;
    assert(strict(utf8,"UTF-8",out) && out==u"var title=\"\u3042\u3044\";\n");
    assert(strict(sjis,"windows-932",out) && out==u"var title=\"\u3042\u3044\";\n");
    assert(strict(sjis,"Shift_JIS",out) && out==u"var title=\"\u3042\u3044\";\n");
    assert(strict("\xf0\x9f\x98\x80","UTF-8",out) && out==u"\U0001f600");
    assert(strict(std::string_view("A\0B\0",4),"UTF-16LE",out) && out==u"AB");
    assert(strict(std::string_view("\0A\0B",4),"UTF-16BE",out) && out==u"AB");
    const auto saved=out;
    assert(!strict("\x82","windows-932",out) && out==saved);
    assert(!strict("\x82\x7f","windows-932",out) && out==saved);
    assert(!strict("\xc0\xaf","UTF-8",out) && out==saved);
    assert(!strict(std::string_view("A\0B",3),"UTF-8",out) && out==saved);
    assert(!strict("\xef\xbf\xbd","UTF-8",out) && out==saved);
    assert(!strict("","UTF-8",out) && out==saved);
    std::printf("PASS strict standard conversion: ICU %s; no execution claim\n",U_ICU_VERSION);
}
