/* SPDX-License-Identifier: MPL-2.0 */
#include "screen_metrics.h"
#include <cassert>
#include <iostream>
using namespace kirimotion::display;
int main() {
    Rect s{0,0,1920,1080}, w{0,0,1920,1040};
    assert(metric("CXSCREEN",s,w)==1920 && metric("CYSCREEN",s,w)==1080);
    assert(metric("CXVIRTUALSCREEN",s,w)==1920 && metric("CYVIRTUALSCREEN",s,w)==1080);
    assert(metric("XVIRTUALSCREEN",s,w)==0 && metric("YVIRTUALSCREEN",s,w)==0);
    assert(metric("CXFULLSCREEN",s,w)==1920 && metric("CYFULLSCREEN",s,w)==1040);
    assert(metric("CMONITORS",s,w)==1);
    assert(!metric("NETWORK",s,w) && !metric("UNKNOWN",s,w));
    Rect other{0,0,1280,720};
    assert(metric("CXSCREEN",other,other)==1280);
    assert(point_monitor(s,0,0,false) && point_monitor(s,1919,1079,false));
    assert(!point_monitor(s,1920,1080,false) && !point_monitor(s,-1,-1,false));
    assert(point_monitor(s,1920,1080,true));
    assert(!point_monitor(s,INT64_MAX,0,true));
    auto i=intersect(s,{-10,-10,20,30});
    assert(i && i->x==0 && i->y==0 && i->w==10 && i->h==20);
    assert(!intersect(s,{1920,0,10,10}));
    assert(!intersect(s,{0,0,0,10}));
    assert(rect_monitor(s,{2000,0,30,30},true) && !rect_monitor(s,{2000,0,30,30},false));
    assert(!rect_monitor(s,{0,0,-1,10},true));
    assert(!intersect(s,{INT64_MAX,0,10,10}));
    auto edge=intersect(s,{INT32_MIN,0,INT32_MAX,1}); assert(!edge);
    assert(!metric("CXSCREEN",{0,0,-1,100},w));
    std::cout<<"PASS: supported virtual metrics, unknown metrics, point/rect selection, intersection, invalid coordinates and alternate screen size\n";
}
