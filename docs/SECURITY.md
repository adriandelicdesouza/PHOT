# PHOT Security and Forbidden-Symbol Policy (`SECURITY.md`)

PHOT (Plugin Host & Overlay Toolkit) is strictly scoped to a self-owned reference host application (`demo_host`) and local plugins operating on synthetic mock data. Every contribution must comply with the rules below, enforced automatically by `tools/portable_check.sh`.

## 1. Forbidden Symbols
The following Win32 cross-process memory, injection, and foreign-hooking APIs are **strictly forbidden** in all PHOT source files, headers, plugins, and tooling:

- `OpenProcess`
- `ReadProcessMemory`
- `WriteProcessMemory`
- `CreateRemoteThread`
- `SetWindowsHookEx`
- `VirtualAllocEx`

Any occurrence of these symbols in `src/`, `app/`, `include/`, `menu/`, `plugins/`, or tooling scripts fails `tools/portable_check.sh`.

## 2. Hook Allowlist (MinHook Confinement)
- `app/demo_host.cpp` is the **ONLY** file allowed to include `<MinHook.h>` or call MinHook functions (`MH_Initialize`, `MH_CreateHook`, `MH_EnableHook`, `MH_DisableHook`, `MH_Uninitialize`).
- MinHook hooks inside `app/demo_host.cpp` may target **only** `demo_host`'s own in-process `IDXGISwapChain::Present` and `IDXGISwapChain::ResizeBuffers` methods.
- Library files under `src/`, headers under `include/`, UI code under `menu/`, and plugins under `plugins/` must never include or call MinHook.

## 3. Process Boundary Rule
- No file in this repository may open a handle to, inspect, inject into, or modify any process other than the current `demo_host` process.
- Dynamic library loading (`LoadLibraryA`) is restricted to loading local PHOT plugin DLLs from `./plugins` into `demo_host`'s own process.

## 4. Commercial Software & Game Neutrality
- No file in this repository (code, comments, configs, manifests, tests, or documentation) may reference any named commercial game or third-party target application.
- All state, entities, and telemetry in PHOT must remain purely synthetic mock data owned by `phot::Host` or local plugins.
