#include "tjsCommHead.h"
#include <cstdio>
#include "KAGStart.h"
int main(){
    using namespace TJS;
    tTJS *vm=new tTJS();
    int result=0;
    {
        tTJSVariant v;
        vm->ExecScript(L"var stage = 41; function next(x) { return x+1; }");
        vm->EvalExpression(L"next(stage)", &v);
        result=(tjs_int)v;
        vm->ExecScript(L"var requested = ''; class Loader { function execStorage(path) { global.requested=path; } } var Scripts=new Loader();");
        vm->ExecScript(startup,nullptr,nullptr,L"startup.tjs");
        vm->EvalExpression(L"requested === 'system/Initialize.tjs'", &v);
        if (!(tjs_int)v) result=-1;
    }
    vm->Shutdown();
    vm->Release();
    std::printf("KiriKiri2 TJS result %d\n",result);
    return result!=42;
}
