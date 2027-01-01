// SPDX-License-Identifier: MIT
// Synthetic plain-text fixtures only; no game file or authorization path.
#include <unicode/ucnv.h>
#include <unicode/ucnv_err.h>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
#ifdef WITH_CED
#include "compact_enc_det/compact_enc_det.h"
#endif

using Bytes = std::vector<uint8_t>;
static bool strictConvert(const char* charset, const Bytes& raw, std::u16string& out) {
    if (raw.empty() || raw.size() > 8u*1024*1024) return false;
    UErrorCode err = U_ZERO_ERROR;
    std::unique_ptr<UConverter, decltype(&ucnv_close)> cnv(ucnv_open(charset, &err), ucnv_close);
    if (U_FAILURE(err) || !cnv) return false;
    ucnv_setToUCallBack(cnv.get(), UCNV_TO_U_CALLBACK_STOP, nullptr, nullptr, nullptr, &err);
    if (U_FAILURE(err)) return false;
    const auto* input = reinterpret_cast<const char*>(raw.data());
    const auto size = static_cast<int32_t>(raw.size());
    std::vector<UChar> units(raw.size()+1);
    int32_t n = ucnv_toUChars(cnv.get(), units.data(), static_cast<int32_t>(units.size()), input, size, &err);
    if (U_FAILURE(err) || n <= 0 || n >= static_cast<int32_t>(units.size())) return false;
    std::u16string decoded;
    decoded.reserve(n);
    for (int32_t i = 0; i < n; ++i) {
        const auto c = units[i];
        if (!c || c == 0xfffd) return false;
        decoded.push_back(static_cast<char16_t>(c));
    }
    out.swap(decoded);
    return true;
}

static bool verify(const char* charset, const Bytes& raw, bool valid, const std::u16string& expected = {}) {
    std::u16string out=u"unchanged";
    bool ok=strictConvert(charset,raw,out);
    if (ok!=valid || out!=(valid?expected:u"unchanged")) {
        std::fprintf(stderr,"FAIL %s size=%zu expected=%d actual=%d\n",charset,raw.size(),valid,ok);
        return false;
    }
#ifdef WITH_CED
    int consumed=0; bool reliable=false;
    Encoding enc=CompactEncDet::DetectEncoding(reinterpret_cast<const char*>(raw.data()),
        static_cast<int>(raw.size()),nullptr,nullptr,nullptr,UNKNOWN_ENCODING,UNKNOWN_LANGUAGE,
        CompactEncDet::QUERY_CORPUS,true,&consumed,&reliable);
    const char* guess=MimeEncodingName(enc);
    // The detector is advisory only; never select a decoder on its output.
    if (!guess || consumed<0 || consumed>static_cast<int>(raw.size())) return false;
    std::printf("CED guess=%s reliable=%d examined=%d; strict %s=%s\n",guess,reliable,consumed,charset,ok?"ok":"rejected");
#endif
    return true;
}
int main() {
    bool ok=true;
    ok &= verify("UTF-8",{0xe3,0x81,0x82},true,u"あ");
    ok &= verify("UTF-8",{0xf0,0x9f,0x98,0x80},true,u"\U0001f600");
    ok &= verify("windows-31j",{0x82,0xa0,0x82,0xa2},true,u"あい");
    ok &= verify("windows-31j",{0x87,0x40},true,u"①");
    ok &= verify("UTF-16LE",{0x42,0x30},true,u"あ");
    ok &= verify("UTF-16BE",{0x30,0x42},true,u"あ");
    ok &= verify("UTF-8",{0xc0,0xaf},false);
    ok &= verify("UTF-8",{0xe3,0x81},false);
    ok &= verify("windows-31j",{0x82},false);
    ok &= verify("windows-31j",{0x82,0x7f},false);
    ok &= verify("UTF-16LE",{0x00,0xd8},false);
    ok &= verify("UTF-16BE",{0xdc,0x00},false);
    ok &= verify("UTF-8",{0x41,0,0x42},false);
    if (!ok) return 1;
    std::puts("PASS: 13 strict text conversion fixtures");
}
