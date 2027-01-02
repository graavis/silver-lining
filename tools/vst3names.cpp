// SPDX-FileCopyrightText: 2026 Dāvis (graavis)
// SPDX-License-Identifier: AGPL-3.0-only
// Prints every name field inside a built VST3 and checks the maker's name in each.  vst3names <the binary inside the .vst3> [expected maker]
// It asks the plugin itself. moduleinfo.json and some music apps can look right while a field in here is wrong.
#include "pluginterfaces/base/ipluginbase.h"
#include <cstdio>
#include <string>
#ifdef _WIN32
 #include <windows.h>
#else
 #include <dlfcn.h>
#endif
using namespace Steinberg;
static std::string want; static int bad = 0;
static void show(const char* field, const std::string& s, bool maker) {
    const bool ok = ! maker || want.empty() || s == want; bad += ! ok;
    printf("  %s  %-30s '", ok ? "ok  " : "FAIL", field);
    for (unsigned char c : s) if (c >= 32 && c < 127) putchar(c); else printf("<%02X>", c);
    printf("'\n");
}
template <size_t n> static std::string text(const char8 (&s)[n]) { std::string r; for (size_t i = 0; i < n && s[i]; ++i) r += s[i]; return r; }
template <size_t n> static std::string text(const char16 (&s)[n]) {        // anything outside ASCII is shown as its code
    std::string r; for (size_t i = 0; i < n && s[i]; ++i) { const auto c = (unsigned) (unsigned short) s[i]; char b[12]; if (c < 128) r += (char) c; else { snprintf(b, sizeof b, "<U+%04X>", c); r += b; } } return r;
}
// The interface ids are spelled out here so that this needs no SDK library.
static bool is(FUnknown* f, uint32 a, uint32 b, uint32 c, uint32 d, void** out) { const TUID id = INLINE_UID(a, b, c, d); return f->queryInterface(id, out) == kResultOk && *out != nullptr; }
int main(int argc, char** argv) {
    if (argc < 2) return 2;
    if (argc > 2) want = argv[2];
    using Get = IPluginFactory* (PLUGIN_API*)();
   #ifdef _WIN32
    auto m = LoadLibraryA(argv[1]); auto get = m ? (Get) (void*) GetProcAddress(m, "GetPluginFactory") : nullptr;
   #else
    auto m = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL); if (! m) printf("%s\n", dlerror()); auto get = m ? (Get) dlsym(m, "GetPluginFactory") : nullptr;
   #endif
    auto* f = get ? get() : nullptr; if (! f) { printf("can't open %s\n", argv[1]); return 1; }
    PFactoryInfo fi; f->getFactoryInfo(&fi); show("factory: vendor", text(fi.vendor), true);
    void *p2 = nullptr, *p3 = nullptr;
    if (! is(f, 0x0007B650, 0xF24B4C0B, 0xA464EDB9, 0xF00B2ABB, &p2) || ! is(f, 0x4555A2AB, 0xC1234E57, 0x9B122910, 0x36878931, &p3)) { printf("no class info 2 or 3\n"); return 1; }
    for (int32 i = 0; i < f->countClasses(); ++i) {
        PClassInfo a; PClassInfo2 b; PClassInfoW w; if (f->getClassInfo(i, &a) != kResultOk || ((IPluginFactory2*) p2)->getClassInfo2(i, &b) != kResultOk || ((IPluginFactory3*) p3)->getClassInfoUnicode(i, &w) != kResultOk) { printf("class %d can't be read\n", (int) i); return 1; }
        printf("  class %d, %s, id ", (int) i, text(a.category).c_str()); for (auto c : a.cid) printf("%02X", (unsigned char) c); printf(", version %s\n", text(b.version).c_str());
        show("class info: name", text(a.name), false); show("class info 2: name", text(b.name), false); show("class info Unicode: name", text(w.name), false);
        show("class info 2: vendor", text(b.vendor), true); show("class info Unicode: vendor", text(w.vendor), true);
    }
    printf("  %d wrong\n", bad); fflush(stdout);
   #ifdef _WIN32
    TerminateProcess(GetCurrentProcess(), (UINT) (bad ? 1 : 0));      // no clean-up: this never set the plugin up as a music app would
   #else
    _Exit(bad ? 1 : 0);
   #endif
}
