# SPDX-License-Identifier: MPL-2.0
"""Additional lookup for bare motion assets after the standard search misses."""
from pathlib import Path
import sys

def once(src,a,b):
    if src.count(a)!=1: raise ValueError(a)
    return src.replace(a,b)

def storage(src):
    src=once(src,'bool AutoPathTableInit = false;',r'''bool AutoPathTableInit = false;
namespace {
using KMString = std::basic_string<tjs_char>;
static KMString kmRoot;
static std::map<KMString, KMString> kmModels;
static unsigned kmReports;
static bool kmModelLeaf(const KMString &name) {
    auto pos=name.rfind('.');
    if(pos==KMString::npos || !pos) return false;
    auto suffix=name.substr(pos);
    return suffix==TJS_W(".psb") || suffix==TJS_W(".mtn") || suffix==TJS_W(".stand");
}
// Only direct leaf requests in the current archive root. Do not replace a
// standard match, guess between duplicates or resolve script names here.
static ttstr kmFindModel(const ttstr &request,const ttstr &normalized) {
    KMString raw(request.c_str());
    if(raw.find_first_of(TJS_W("/\\:>"))!=KMString::npos) return {};
    KMString path(normalized.c_str());
    auto sep=path.find(TVPArchiveDelimiter);
    if(sep==KMString::npos || !sep) return {};
    ttstr key(path.c_str()+sep+1);
    tTVPArchive::NormalizeInArchiveStorageName(key);
    KMString leaf(key.c_str());
    if(leaf.find_first_of(TJS_W("/\\:>"))!=KMString::npos || !kmModelLeaf(leaf)) return {};
    auto root=path.substr(0,sep+1);
    if(root!=kmRoot) {
        auto *arc=TVPArchiveCache.Get(ttstr(path.substr(0,sep).c_str()));
        if(!arc) return {};
        struct Guard { tTVPArchive *arc; ~Guard(){ arc->Release(); } } guard{arc};
        std::map<KMString,KMString> found;
        auto count=arc->GetCount();
        for(tjs_uint i=0;i<count;++i) {
            KMString member(arc->GetName(i).c_str());
            auto slash=member.rfind('/');
            if(slash==KMString::npos || member[0]=='/' || !kmModelLeaf(member)) continue;
            if(member.find_first_of(TJS_W("\\:>"))!=KMString::npos ||
               member.find(TJS_W("//"))!=KMString::npos) continue;
            auto full=TJS_W("/") + member;
            if(full.find(TJS_W("/../"))!=KMString::npos || full.find(TJS_W("/./"))!=KMString::npos) continue;
            auto entry=found.emplace(member.substr(slash+1),member);
            if(!entry.second) entry.first->second.clear();
        }
        kmRoot=root;
        kmModels.swap(found);
    }
    auto hit=kmModels.find(leaf);
    // The script can ask for existence before invoking the motion loader.
    // Only try a single prefixed sibling after a complete miss, not a collision.
    bool alias=false;
    const bool psb=leaf.size()>4 && leaf.compare(leaf.size()-4,4,TJS_W(".psb"))==0;
    const bool prefixed=leaf.compare(0,3,TJS_W("dx_"))==0;
    if(hit==kmModels.end() && psb && !prefixed) {
        hit=kmModels.find(TJS_W("dx_")+leaf);
        alias=hit!=kmModels.end() && !hit->second.empty();
    }
    bool unique=hit!=kmModels.end() && !hit->second.empty();
    if(kmReports<24) {
        ++kmReports;
        TVPAddLog(ttstr(psb ? (prefixed ? TJS_W("Motion probe: dx_psb") : TJS_W("Motion probe: psb")) :
            leaf.substr(leaf.rfind('.'))==TJS_W(".mtn") ? TJS_W("Motion probe: mtn") : TJS_W("Motion probe: stand")));
        TVPAddLog(ttstr(alias ? TJS_W("Motion lookup: dx_alias") : unique ? TJS_W("Motion lookup: nested") :
            hit==kmModels.end() ? TJS_W("Motion lookup: missing") : TJS_W("Motion lookup: ambiguous")));
    }
    return unique ? ttstr((root+hit->second).c_str()) : ttstr();
}
}''')
    src=once(src,'    AutoPathTableInit = false;', '    kmRoot.clear(); kmModels.clear();\n    AutoPathTableInit = false;')
    src=once(src,'    // TVPAutoPathCache.Add(name, ttstr()); // do not cache now\n    return {};','    return kmFindModel(name,normalized);')
    return '#include <map>\n#include <string>\n'+src

def motion(src):
    src=once(src,'ShioriMotionResources(iTJSDispatch2 *, tjs_int) {}','ShioriMotionResources(iTJSDispatch2 *, tjs_int) { TVPAddLog(ttstr("Motion: manager created")); }')
    src=once(src,'    tTJSVariant load(ttstr path) {','    tTJSVariant load(ttstr path) {\n        TVPAddLog(ttstr("Motion: resource request"));')
    src=once(src,'if (!readStorage(source, bytes, error)) TVPThrowExceptionMessage(ttstr(error.c_str()).c_str());','''if (!readStorage(source, bytes, error)) {
            TVPAddLog(ttstr("Motion: resource read failed"));
            TVPThrowExceptionMessage(ttstr(error.c_str()).c_str());
        }
        TVPAddLog(ttstr(host() ? "Motion: resource ready" : "Motion: host missing"));''')
    src=once(src,'if (TVPIsExistentStorage(dx)) source = dx;', 'if (utf8(name).compare(0, 3, "dx_") != 0 && TVPIsExistentStorage(dx)) source = dx;')
    return once(src,'ShioriLayerEmotePlayer(ShioriMotionResources *resources) : resources_(resources) {}','ShioriLayerEmotePlayer(ShioriMotionResources *resources) : resources_(resources) { TVPAddLog(ttstr("Motion: player constructed")); }')

if __name__=='__main__':
    root=Path(sys.argv[1])
    for file,change in [(root/'Vendor/krkr2/cpp/core/base/StorageIntf.cpp',storage),(root/'Engine/shiorikrkr_motion.cpp',motion)]:
        file.write_text(change(file.read_text()))
