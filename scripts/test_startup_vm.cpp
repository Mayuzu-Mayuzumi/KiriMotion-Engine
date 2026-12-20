// SPDX-License-Identifier: MPL-2.0
// Native pinned TJS2. This tiny host models only Scripts.execStorage for the
// generated initialization script. It does not implement KAG or game plugins.
#include "test_startup_vm.h"
#include "tjsCommHead.h"
#include "tjsMessage.h"
#include "tjsNative.h"
#include "tjsObject.h"
#include <spdlog/sinks/stdout_color_sinks.h>
#include <iostream>
#include <stdexcept>

ttstr TVPGetMessageByLocale(const std::string& key) { return ttstr(key); }

namespace {
using namespace TJS;
struct Session {
    tTJS* vm;
    const StorageExecutor& execute;
    unsigned called = 0;
    ~Session() { vm->Shutdown(); vm->Release(); }
};
thread_local Session* active = nullptr;

std::u16string decodeFixture(const std::vector<uint8_t>& bytes) {
    if (bytes.empty()) throw std::runtime_error("Missing fixture");
    for (auto c : bytes)
        if (!c || c >= 128) throw std::runtime_error("Expected an ASCII fixture without NUL");
    return {bytes.begin(), bytes.end()};
}

tjs_error initialize(tTJSVariant*, tjs_int argc, tTJSVariant** argv, iTJSDispatch2*) {
    if (!active || active->called || argc != 1) return TJS_E_INVALIDPARAM;
    const ttstr name(*argv[0]);
    if (name != u"system/initialize.tjs") return TJS_E_MEMBERNOTFOUND;
    ++active->called;
    active->execute(active->vm, name.c_str());
    return TJS_S_OK;
}

void setMember(iTJSDispatch2* object, const tjs_char* name, iTJSDispatch2* value) {
    tTJSVariant member(value, nullptr);
    value->Release();
    if (object->PropSet(TJS_MEMBERENSURE | TJS_IGNOREPROP, name, nullptr, &member, object) != TJS_S_OK)
        throw std::runtime_error("Cannot install test host member");
}
}

void runStartupVM(const FixtureReader& read) {
    runStorageVM([&](TJS::tTJS* vm, const std::u16string& name) {
        const auto text = decodeFixture(read(name));
        vm->ExecScript(text.c_str(), nullptr, nullptr, name.c_str());
    });
}

void runStorageVM(const StorageExecutor& execute) {
    if (active) throw std::logic_error("Nested test session");
    if (!spdlog::get("tjs2")) spdlog::stdout_color_mt("tjs2");
    Session session{new TJS::tTJS(),execute};
    struct Reset { ~Reset() { active = nullptr; } } reset;
    active = &session;
    auto scripts = TJS::TJSCreateCustomObject();
    setMember(session.vm->GetGlobalNoAddRef(),u"Scripts",scripts);
    setMember(scripts,u"execStorage",TJS::TJSCreateNativeClassMethod(initialize));
    execute(session.vm,u"startup.tjs");
    TJS::tTJSVariant value;
    session.vm->EvalExpression(u"global.kmResult",&value);
    if (session.called != 1 || value.AsInteger() != 43)
        throw std::runtime_error("Did not return from initialization in the expected VM");
    std::cout << "PASS: native TJS2 startup -> initialize -> startup, result=43\n";
}
