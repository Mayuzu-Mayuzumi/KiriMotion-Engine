// SPDX-License-Identifier: MIT
// Independent advisory comparison for already accepted, ordinary text.
// A guess never authorizes, decodes, or executes a nonstandard member.
#pragma once
#include "compact_enc_det/compact_enc_det.h"
#include <unicode/ucnv.h>
#include <unicode/ucnv_err.h>
#include <memory>
#include <string_view>
#include <vector>
namespace mayu_fork_codec {
struct Observation {
    const char *detector="not_run";
    bool reliable=false;
    const char *comparison="not_run";
};
inline Observation observe(std::string_view raw, const char *charset,
                           std::u16string_view expected) {
    Observation result;
    if(raw.empty() || raw.size()>8u*1024*1024 || expected.empty() || !charset)
        return result;
    if(std::string_view(charset)!="UTF-8" && std::string_view(charset)!="Shift_JIS" &&
       std::string_view(charset)!="CP932") return result;
    for(char16_t c:expected)
        if(c==0xfffd || (c<0x20 && c!=u'\t' && c!=u'\r' && c!=u'\n') ||
           (c>=0x7f && c<=0x9f)) return result;
    int examined=0;
    bool reliable=false;
    const auto guess=CompactEncDet::DetectEncoding(raw.data(),static_cast<int>(raw.size()),
        nullptr,nullptr,nullptr,UNKNOWN_ENCODING,JAPANESE,CompactEncDet::QUERY_CORPUS,
        true,&examined,&reliable);
    if(examined>=0 && static_cast<std::size_t>(examined)<=raw.size()) {
        const char *label=EncodingName(guess);
        if(label && *label) result.detector=label;
        result.reliable=reliable;
    }
    const char *from=std::string_view(charset)=="CP932" ? "windows-932" : charset;
    UErrorCode error=U_ZERO_ERROR;
    std::unique_ptr<UConverter,decltype(&ucnv_close)> converter(ucnv_open(from,&error),ucnv_close);
    if(U_FAILURE(error)||!converter) { result.comparison="converter_unavailable"; return result; }
    ucnv_setToUCallBack(converter.get(),UCNV_TO_U_CALLBACK_STOP,nullptr,nullptr,nullptr,&error);
    ucnv_setFallback(converter.get(),false);
    if(U_FAILURE(error)) { result.comparison="converter_unavailable"; return result; }
    std::vector<UChar> converted(raw.size()+1);
    const auto n=ucnv_toUChars(converter.get(),converted.data(),
        static_cast<int32_t>(converted.size()),raw.data(),static_cast<int32_t>(raw.size()),&error);
    if(U_FAILURE(error)||n<=0||static_cast<std::size_t>(n)>=converted.size()) {
        result.comparison="rejected"; return result;
    }
    bool same=expected.size()==static_cast<std::size_t>(n);
    for(int32_t i=0;same&&i<n;++i)
        same=expected[static_cast<std::size_t>(i)]==static_cast<char16_t>(converted[i]);
    result.comparison=same ? "match" : "different";
    return result;
}
}
