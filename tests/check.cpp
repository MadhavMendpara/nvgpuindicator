#include "../src/gpu.h"
#include <stdio.h>

using gpu::State;

// Optional, one-shot comparison only. Private NVAPI layout from LLT.NvAPIWrapper
// CoprocInfoV8/V7. Never linked into the tray application.
static int compare() {
    HMODULE dll = LoadLibraryExW(L"nvapi64.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!dll) return -1;
    auto address = reinterpret_cast<void*>(GetProcAddress(dll, "nvapi_QueryInterface"));
    auto query = reinterpret_cast<void*(*)(unsigned)>(address);
    if (!query) return -2;
    auto init = reinterpret_cast<int(*)()>(query(0x0150E828));
    auto unload = reinterpret_cast<int(*)()>(query(0xD7C61344));
    auto list = reinterpret_cast<int(*)(void**, unsigned*)>(query(0xE5AC921F));
    auto info = reinterpret_cast<int(*)(void*, void*)>(query(0x019185BE));
    if (!init || !unload || !list || !info || init() != 0) return -3;
    void* handles[64] = {};
    unsigned count = 0;
    int result = -4;
    if (!list(handles, &count) && count == 1) {
        for (unsigned version = 7; version <= 8; ++version) {
            unsigned data[27] = {};
            data[0] = (version << 16) | (version == 8 ? 108 : 96);
            int rc = info(handles[0], data);
            if (!rc) {
                result = data[0x24/4] & 255;
                break;
            }
            printf("NVAPI v%u returned %d\n", version, rc);
        }
    }
    unload();
    FreeLibrary(dll);
    return result;
}

int main(int argc, char** argv) {
    using gpu::classify;
    if (!gpu::matches(L"PCI\\VEN_10DE&DEV_28E1&SUBSYS_3D0617AA") ||
        gpu::matches(L"PCI\\VEN_10DE&DEV_22BE&") || gpu::matches(L"PCI\\VEN_8086") ||
        classify(DN_STARTED, 0, 1).state != State::On ||
        classify(DN_STARTED, 0, 4).state != State::Sleep ||
        classify(DN_STARTED, 0, 0).state != State::Unknown ||
        classify(0, 0, 1).state != State::Unknown ||
        classify(DN_HAS_PROBLEM, 22, 1).state != State::Disabled ||
        classify(DN_HAS_PROBLEM, 43, 1).state != State::Error) return 1;
    puts("State tests passed.");
    bool nv = argc == 2 && !lstrcmpA(argv[1], "--compare");
    bool watch = argc == 2 && !lstrcmpA(argv[1], "--watch");
    gpu::Monitor monitor;
    int samples = watch ? 61 : (nv ? 7 : 1);
    for (int i = 0; i < samples; ++i) {
        if (i) Sleep(watch ? 5000 : 1000);
        auto r = monitor.read();
        printf("%3ds: %ls (detail %lu)\n", i*(watch ? 5 : 1), r.text, r.detail);
        if (r.state == State::Error || r.state == State::Unknown) return 2;
        if (nv && i == 0 && r.state != State::Absent && r.state != State::Disabled) {
            int raw = compare();
            printf("NVAPI: %d (0=GCOff 1=On 2=GC6 3=Idle, negative=unavailable)\n", raw);
        }
        fflush(stdout);
    }
    return 0;
}
