# SPDX-License-Identifier: GPL-2.0-or-later
from pathlib import Path
import re,sys
root=Path(sys.argv[1])
for p in root.glob('tjs*'):
 if p.suffix not in ('.h','.cpp'):continue
 s=p.read_bytes().replace(b'\r\n',b'\n').decode('latin1')
 s=s.replace('#include <malloc.h>','#include <stdlib.h>')
 if p.name=='tjsHashSearch.h':
  n=s.index('tTJSHashCache(tjs_uint')
  s=s[:n]+s[n:].replace('GetCount()', 'this->GetCount()').replace('ChopLast(', 'this->ChopLast(')
 if p.name=='tjsDebug.cpp':
  s=s.replace('template <>\nstatic ', 'template <>\n')
 if p.name=='tjsInterCodeExec.cpp':
  s=s.replace('tjs_char *p;\n\t\tp = wcsstr', 'const tjs_char *p;\n\t\tp = wcsstr')
  s=s.replace('const destLength = s_len * count;', 'const auto destLength = s_len * count;')
 if p.name=='tjsArray.cpp':
  old='public std::binary_function<const tTJSVariant &, const tTJSVariant &, bool>'
  assert s.count(old)==7
  s=s.replace('class tTJSArraySortCompare_NormalAscending :','''struct K2CompareTypes {
   using first_argument_type = const tTJSVariant &;
   using second_argument_type = const tTJSVariant &;
   using result_type = bool;
};
class tTJSArraySortCompare_NormalAscending :''',1).replace(old,'public K2CompareTypes')
  s=s.replace('*result = i - ni->Items.begin();', '*result = static_cast<tjs_int64>(i - ni->Items.begin());')
  s=s.replace('stream>Write(', 'stream.Write(')
 # Keep each callback closure alive until EnumMembers returns.
 s=re.sub(r'((?:dsp->|Owner->)?EnumMembers\(TJS_IGNOREPROP,\s*)&tTJSVariantClosure\((\&\w+, [^\n]+?)\)(, \w+\);)',r'{ tTJSVariantClosure localClosure(\2); \1&localClosure\3 }',s)
 assert '&tTJSVariantClosure(' not in s
 p.write_bytes(s.encode('latin1'))
