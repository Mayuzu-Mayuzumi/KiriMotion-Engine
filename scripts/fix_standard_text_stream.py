#!/usr/bin/env python3
"""Apply bounded standard text decoding fixes to the pinned krkr2 source.
Does not modify game data or protected archive handling.
Upstream: https://github.com/2468785842/krkr2/tree/3ac366c439a142f1712ed3059cb80184cb102dbf
Retain upstream license and notices in distributed source/binaries.
"""
import argparse
from pathlib import Path

REPLACEMENTS = [
  [
    "#include <cstdint>",
    "#include <cstdint>\n#include <iconv.h>\n#include <algorithm>"
  ],
  [
    "    // --- 检查 BOM ---\n    if(size >= 2",
    "    bomSize = 0;\n    if(size >= 4 && raw[0] == 0xFF && raw[1] == 0xFE && raw[2] == 0 && raw[3] == 0) {\n        bomSize = 4;\n        encoding = \"UTF-32LE\";\n    } else if(size >= 2"
  ],
  [
    "    } else if(size >= 4 && raw[0] == 0xFF && raw[1] == 0xFE && raw[2] == 0x00 &&\n              raw[3] == 0x00) {\n        // UTF-32LE BOM\n        bomSize = 4;\n        encoding = \"UTF-32LE\";\n",
    ""
  ],
  [
    "        raw.erase(raw.begin(), raw.begin() + bomSize);",
    "        raw.erase(raw.begin(), raw.begin() + bomSize);\n        size = raw.size();\n        if(raw.empty()) return;"
  ],
  [
    "            _buffer.assign(\n                reinterpret_cast<const char16_t *>(raw.data()),",
    "            if(raw.size() % 2 != 0)\n                TVPThrowExceptionMessage(TJSNarrowToWideConversionError);\n            _buffer.assign(\n                reinterpret_cast<const char16_t *>(raw.data()),"
  ],
  [
    "            _buffer = boost::locale::conv::utf_to_utf<char16_t>(\n                reinterpret_cast<const char32_t *>(raw.data()),\n                reinterpret_cast<const char32_t *>(raw.data() + size));",
    "            if(raw.size() % 4 != 0)\n                TVPThrowExceptionMessage(TJSNarrowToWideConversionError);\n            std::u32string codepoints;\n            codepoints.reserve(raw.size() / 4);\n            const bool be = encoding == \"UTF-32BE\";\n            for(size_t i = 0; i < raw.size(); i += 4) {\n                uint32_t cp = 0;\n                for(size_t j = 0; j < 4; ++j)\n                    cp = (cp << 8) | raw[i + (be ? j : 3 - j)];\n                if(cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff))\n                    TVPThrowExceptionMessage(TJSNarrowToWideConversionError);\n                codepoints.push_back(static_cast<char32_t>(cp));\n            }\n            _buffer = boost::locale::conv::utf_to_utf<char16_t>(codepoints);"
  ],
  [
    "        size_t n = size ? size : remain;",
    "        size_t n = size && size < remain ? size : remain;"
  ],
  [
    "        if(encoding == \"SHIFT_JIS\") {\n            encoding = \"cp932\";\n        } else if(encoding == \"WINDOWS-1252\") {\n            encoding = \"ASCII\";\n        }",
    "        if(encoding == \"SHIFT_JIS\") {\n            encoding = \"cp932\";\n        }"
  ],
  [
    "        if(encoding.empty())\n            encoding = G_DefaultReadEncoding; // 默认回退",
    "        const bool asciiMismatch = encoding == \"ASCII\" && std::any_of(raw.begin(), raw.end(), [](std::uint8_t b) { return b > 0x7f; });\n        if(asciiMismatch) spdlog::info(\"KIRIMOTION_TEXT inconsistent-ascii-detector\");\n        if(bomSize == 0 && (asciiMismatch || encoding.empty() || encoding == \"WINDOWS-1252\" || encoding == \"SHIFT_JIS\" || encoding == \"cp932\" || encoding == \"UTF-8\")) {\n            auto strict = [&](const char *charset) {\n                iconv_t cd = iconv_open(\"UTF-16LE\", charset);\n                if(cd == reinterpret_cast<iconv_t>(-1)) return false;\n                std::vector<char> out(raw.size() * 2 + 4);\n                char *in = reinterpret_cast<char *>(raw.data());\n                char *dest = out.data();\n                size_t left = raw.size(), space = out.size();\n                const auto rc = iconv(cd, &in, &left, &dest, &space);\n                iconv_close(cd);\n                if(rc == static_cast<size_t>(-1) || left != 0) return false;\n                const size_t bytes = out.size() - space;\n                if(bytes % 2) return false;\n                _buffer.resize(bytes / 2);\n                for(size_t i = 0; i < bytes; i += 2)\n                    _buffer[i / 2] = static_cast<char16_t>(static_cast<unsigned char>(out[i]) | (static_cast<unsigned char>(out[i + 1]) << 8));\n                return true;\n            };\n            if(strict(\"UTF-8\")) return;\n            if(strict(\"CP932\")) return;\n            TVPThrowExceptionMessage(TJSNarrowToWideConversionError);\n        }\n        if(encoding.empty())\n            encoding = G_DefaultReadEncoding;"
  ],
  [
    "                reinterpret_cast<const char *>(raw.data() + size));\n            return;",
    "                reinterpret_cast<const char *>(raw.data() + size), boost::locale::conv::stop);\n            return;"
  ],
  [
    "                encoding);\n            _buffer = boost::locale::conv::utf_to_utf<char16_t>(wide);",
    "                encoding, boost::locale::conv::stop);\n            _buffer = boost::locale::conv::utf_to_utf<char16_t>(wide, boost::locale::conv::stop);"
  ],
  ["        _stream->SetPosition(ofs);\n\n        auto size = static_cast<size_t>(_stream->GetSize() - ofs);","        if(ofs > _stream->GetSize())\n            TVPThrowExceptionMessage(TVPUnsupportedCipherMode, name);\n        _stream->SetPosition(ofs);\n        auto size = static_cast<size_t>(_stream->GetSize() - ofs);\n        if(size == 0) return;"],
  ["                std::uint64_t compressed =\n                    *reinterpret_cast<std::uint64_t *>(ptr);\n                ptr += 8;\n                std::uint64_t uncompressed =\n                    *reinterpret_cast<std::uint64_t *>(ptr);\n                ptr += 8;","                auto readLE64 = [](const std::uint8_t *p) {\n                    std::uint64_t v = 0;\n                    for(unsigned i = 0; i < 8; ++i)\n                        v |= static_cast<std::uint64_t>(p[i]) << (8 * i);\n                    return v;\n                };\n                const auto compressed = readLE64(ptr);\n                ptr += 8;\n                const auto uncompressed = readLE64(ptr);\n                ptr += 8;\n                // Bound standard compressed-text payloads before copying or allocating.\n                if(compressed > size - 21 || uncompressed % 2 != 0 ||\n                   uncompressed > 256ULL * 1024 * 1024 ||\n                   compressed > static_cast<std::uint64_t>(~0UL))\n                    TVPThrowExceptionMessage(TVPUnsupportedCipherMode, name);"],
  ["        std::string encoding = checkTextEncoding(raw.data(), size, bomSize);","        std::string encoding = checkTextEncoding(raw.data(), size, bomSize);\n        spdlog::info(\"KIRIMOTION_TEXT detector={} bom={} bytes={}\", encoding.empty() ? \"unknown\" : encoding, static_cast<unsigned>(bomSize), size);"],
  ["            if(strict(\"UTF-8\")) return;","            if(strict(\"UTF-8\")) { spdlog::info(\"KIRIMOTION_TEXT selected=UTF-8\"); return; }"],
  [
    '            if(strict("CP932")) return;',
    '''            if(strict("CP932")) { spdlog::info("KIRIMOTION_TEXT selected=CP932"); return; }
            size_t zeroEven = 0, zeroOdd = 0;
            for(size_t i = 0; i < raw.size(); ++i) {
                if(raw[i] == 0) {
                    if(i % 2 == 0) ++zeroEven;
                    else ++zeroOdd;
                }
            }
            spdlog::info("KIRIMOTION_TEXT strict-conversion-failed zero-even={} zero-odd={}",
                         zeroEven, zeroOdd);'''
  ],
  [
    "        targ.FixLen();\n        return n;",
    '''        targ.FixLen();
        if(static_cast<size_t>(targ.GetLen()) != n) {
            // Inspect the original slice. FixLen may have shortened the destination.
            const auto begin = _buffer.data() + (_pos - n);
            const auto end = begin + n;
            const auto first = std::find(begin, end, char16_t{0});
            const char *kind = "no-nul";
            if(first != end) {
                if(first == begin) kind = "leading";
                else if(first + 1 == end) kind = "single-terminal";
                else if(std::all_of(first, end, [](char16_t c) { return c == 0; }))
                    kind = "trailing-padding";
                else kind = "embedded";
            }
            spdlog::info("KIRIMOTION_TEXT length-detail units={} logical={} nul={}",
                         n, targ.GetLen(), kind);
        }
        return n;'''
  ],
  ["        if(encoding == \"ASCII\") {","        spdlog::info(\"KIRIMOTION_TEXT selected={}\", encoding);\n        if(encoding == \"ASCII\") {"]
]

def transform(source):
    # KiriKit fetch.sh already applies its upstream BOM-length fix.
    # Normalize that exact block so the combined source has one size update.
    shiori_bom_fix = (
        "#ifdef SHIORIKRKR\n"
        "        size = raw.size(); // Shiori: without the BOM just taken off\n"
        "#endif\n"
    )
    if source.count(shiori_bom_fix) > 1:
        raise ValueError("Duplicate Shiori BOM fix")
    source = source.replace(shiori_bom_fix, "", 1)
    for old, new in REPLACEMENTS:
        if source.count(old) != 1:
            raise ValueError('Unexpected upstream source: ' + old[:90])
        source = source.replace(old, new, 1)
    return source

if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('source_root', type=Path)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    path = args.source_root / 'cpp/core/base/TextStream.cpp'
    source = path.read_text(encoding='utf-8')
    result = transform(source)
    if not args.check:
        path.write_text(result, encoding='utf-8')
    print('TextStream: source checks passed; ' + ('no changes written' if args.check else 'updated'))
