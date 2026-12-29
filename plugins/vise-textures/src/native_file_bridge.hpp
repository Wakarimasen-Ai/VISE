#pragma once

#include "runner_files.hpp"

#include <cwchar>
#include <iterator>
#include <psapi.h>

// The proxy is loaded synchronously by Darner before mods::file_reads::look().
// Keep the cache opt-in and the first pool open there; publish the actual views
// later, outside loader lock, from vise-textures' normal staging path.
namespace vise_textures {
struct NativeFileBridge {
    bool (*bind)(runner_files::ViewOf, runner_files::Log) noexcept;
    void (*remove)() noexcept;
    bool (*idle)() noexcept;
};

void prepare_native_file_bridge(HMODULE runner) noexcept;
void prepare_native_file_bridge_for_proxy(HMODULE proxy) noexcept;

// Darner itself imports xinput1_4.dll, so Windows' own copy can be loaded before VISE's
// proxy. GetModuleHandleW() then answers with Windows' copy, which has no bridge. Every
// loaded module of that name is asked instead.
inline const NativeFileBridge* find_native_file_bridge() noexcept {
    using Get = const NativeFileBridge* (*)() noexcept;
    HMODULE modules[2048]{};
    DWORD needed = 0;
    if (!K32EnumProcessModules(GetCurrentProcess(), modules, sizeof(modules), &needed)) return nullptr;
    const DWORD count = needed / sizeof(HMODULE) < std::size(modules)
                            ? static_cast<DWORD>(needed / sizeof(HMODULE))
                            : static_cast<DWORD>(std::size(modules));
    for (DWORD i = 0; i < count; ++i) {
        wchar_t name[64]{};
        if (!K32GetModuleBaseNameW(GetCurrentProcess(), modules[i], name, static_cast<DWORD>(std::size(name))) ||
            _wcsicmp(name, L"xinput1_4.dll") != 0) continue;
        if (const auto get = reinterpret_cast<Get>(GetProcAddress(modules[i], "vise_native_file_bridge"))) {
            if (const auto* bridge = get()) return bridge;
        }
    }
    return nullptr;
}

// How long the runner's file opens may wait, all together, for the plugin to bind.
// Only tests change it.
extern unsigned long long native_file_bridge_wait_ms;
}

extern "C" __declspec(dllexport) const vise_textures::NativeFileBridge*
vise_native_file_bridge() noexcept;
