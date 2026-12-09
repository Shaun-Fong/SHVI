// larp_bootstrap - starts ScriptHook VI from larp's own mods\ injection point.
//
// larp (the VIctory-derived runtime) loads every .dll / .asi in
// <larp-root>\mods, <exe-dir>\mods and %LOCALAPPDATA%\larp\mods before the game
// module is mapped, but it only calls DllMain. This DLL starts a worker thread,
// loads <exe-dir>\shvi\shvi_core.dll and calls shvi_core_start() - the exact
// path ScriptHook VI's proxy DLL (xinput1_4.dll) takes. The core then waits for
// the title to map and installs itself in runner mode, so no proxy DLL has to
// shadow an import of larp.exe.

#include <windows.h>

#include <string>

namespace {

std::wstring ParentDir(const wchar_t* path) {
    std::wstring p(path);
    const size_t slash = p.find_last_of(L"\\/");
    return slash == std::wstring::npos ? std::wstring() : p.substr(0, slash);
}

DWORD WINAPI StartCore(void*) {
    wchar_t exe[MAX_PATH * 2];
    const DWORD n = GetModuleFileNameW(nullptr, exe, static_cast<DWORD>(std::size(exe)));
    const std::wstring dir = n ? ParentDir(exe) : std::wstring();
    const std::wstring core = dir + L"\\shvi\\shvi_core.dll";

    HMODULE module = LoadLibraryExW(core.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!module) {
        OutputDebugStringW((L"shvi bootstrap: cannot load " + core).c_str());
        return 0;
    }

    using StartFn = int (*)();
    const auto start = reinterpret_cast<StartFn>(GetProcAddress(module, "shvi_core_start"));
    if (!start) {
        OutputDebugStringW(L"shvi bootstrap: shvi_core.dll has no shvi_core_start");
        return 0;
    }

    OutputDebugStringW(L"shvi bootstrap: starting the core from larp mods\\");
    start();
    return 0;
}

}  // namespace

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        // A thread, not DllMain: the core's start waits for the title to map.
        CreateThread(nullptr, 0, StartCore, nullptr, 0, nullptr);
    }
    return TRUE;
}
