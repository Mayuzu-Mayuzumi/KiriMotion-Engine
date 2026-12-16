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
    "        if(bomSize == 0 && (encoding.empty() || encoding == \"WINDOWS-1252\" || encoding == \"SHIFT_JIS\" || encoding == \"cp932\" || encoding == \"UTF-8\")) {\n            const char *begin = reinterpret_cast<const char *>(raw.data());\n            const char *end = begin + raw.size();\n            // Strict UTF-8 first; use CP932 only for ambiguous Japanese text.\n            try {\n                _buffer = boost::locale::conv::utf_to_utf<char16_t>(begin, end, boost::locale::conv::stop);\n                return;\n            } catch(const boost::locale::conv::conversion_error &) {\n                // Keep the detected code page unless detection was inconclusive.\n            }\n            if(encoding.empty() || encoding == \"WINDOWS-1252\" || encoding == \"UTF-8\") {\n                try {\n                    auto wide = boost::locale::conv::to_utf<wchar_t>(begin, end, \"cp932\", boost::locale::conv::stop);\n                    _buffer = boost::locale::conv::utf_to_utf<char16_t>(wide, boost::locale::conv::stop);\n                    return;\n                } catch(const boost::locale::conv::conversion_error &) {\n                    // Fall through to the original detector/default behavior.\n                }\n            }\n        }\n        if(encoding.empty())\n            encoding = G_DefaultReadEncoding;"
  ],
  [
    "                reinterpret_cast<const char *>(raw.data() + size));\n            return;",
    "                reinterpret_cast<const char *>(raw.data() + size), boost::locale::conv::stop);\n            return;"
  ],
  [
    "                encoding);\n            _buffer = boost::locale::conv::utf_to_utf<char16_t>(wide);",
    "                encoding, boost::locale::conv::stop);\n            _buffer = boost::locale::conv::utf_to_utf<char16_t>(wide, boost::locale::conv::stop);"
  ]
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
