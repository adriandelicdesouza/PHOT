# PHOT Specification (`SPEC.md`)

## 1. Scope and Boundaries

PHOT (**Plugin Host & Overlay Toolkit**) is a C++20 plugin host library paired with a self-owned reference host application (`demo_host`).

- **Reference Host (`demo_host`)**: A standalone Win32 + Direct3D 11 application built from this repository that renders a rotating colored triangle and hosts an in-process Dear ImGui overlay.
- **In-Process Overlay Hook**: The overlay hooks `IDXGISwapChain::Present` and `IDXGISwapChain::ResizeBuffers` strictly inside `demo_host`'s own process using MinHook against `demo_host`'s own swap chain.
- **Plugin Loading**: Plugins are compiled as shared libraries (`.dll`) placed under `./plugins` next to `demo_host.exe` and link against PHOT's public headers (`include/phot/*.hpp`).
- **Mock Data Only**: All entities and telemetry displayed in the overlay (`Subject`, `Adversary`, `Object`) are synthetic mock data generated inside `demo_host` or `sample_plugin`.

### Non-Goals and Hard Constraints
- No references to any commercial game or third-party application.
- No opening handles to other processes (`OpenProcess`), no reading or writing foreign process memory (`ReadProcessMemory`, `WriteProcessMemory`), no remote thread creation (`CreateRemoteThread`), no foreign window hooks (`SetWindowsHookEx`), and no DLL injection into any external process.
- No MinHook installation on any module or window procedure outside `demo_host.exe`'s own swap chain.

## 2. Naming Conventions

- **Namespace**: All public library types and functions live in `phot` (with overlay helpers in `phot::overlay`, menu entry point in `phot::menu_root`, and tab helpers in `phot::menu_tabs`).
- **Macros**: Uppercase `PHOT_*` prefix (e.g., `PHOT_LOG_INFO`, `PHOT_PLUGIN_EXPORT`).
- **Plugin Exports**: C-linkage symbols `phot_plugin_create` and `phot_plugin_destroy`.
- **Bindings**: Dot-separated lowercase identifiers grouped by domain (`state.invariant`, `motion.multiplier`, `motion.teleport_origin`, `telemetry.draw_markers`, `telemetry.max_distance`).
- **Schemas**: Versioned identifiers `phot/config/v1` and `phot/plugin/v1`.

## 3. Repository Layout

```text
phot/
├─ .gitignore
├─ .gitattributes
├─ README.md
├─ LICENSE
├─ CMakeLists.txt
├─ cmake/deps.cmake
├─ external/
│  ├─ imgui/
│  ├─ json/
│  └─ minhook/
├─ include/phot/
│  ├─ host.hpp
│  ├─ plugin.hpp
│  ├─ lifecycle.hpp
│  ├─ config.hpp
│  ├─ logging.hpp
│  └─ overlay.hpp
├─ src/
│  ├─ host.cpp
│  ├─ plugin.cpp
│  ├─ lifecycle.cpp
│  ├─ config.cpp
│  ├─ logging.cpp
│  ├─ overlay.cpp
│  └─ d3d11_overlay.cpp
├─ app/
│  └─ demo_host.cpp
├─ plugins/
│  └─ sample_plugin/
│     ├─ plugin.cpp
│     └─ manifest.json
├─ menu/
│  ├─ menu_root.cpp
│  └─ tabs/
│     ├─ tab_state.cpp
│     ├─ tab_motion.cpp
│     └─ tab_telemetry.cpp
├─ tools/
│  ├─ gen_manifest.py
│  └─ validate_config.py
├─ docs/
│  ├─ SPEC.md
│  ├─ ARCHITECTURE.md
│  ├─ SCHEMA.md
│  └─ DEFENSE.md
└─ tests/
   └─ smoke.md
```

## 4. Schemas Summary

- **Configuration (`phot/config/v1`)**: Persisted in `phot.json`. Contains `$schema`, `version` (`1`), `overlay` (`enabled`, `toggle_key`, `font_scale`), `bindings` (map of `{enabled, value, key}`), and `telemetry` (`max_distance`). Auto-generated with defaults if missing.
- **Plugin Manifest (`phot/plugin/v1`)**: Located at `./plugins/<plugin>/manifest.json`. Contains `$schema`, `id`, `name`, `version`, `api_version` (`1`), and `dependencies[]`. Manifests with `api_version != 1` are rejected at discovery time.
- **Snapshot**: In-memory host-owned state (`tick`, `subjects`, `adversaries`, `objects`, `authority`) updated each frame by `phot::Host::tick(dt)`.

See [SCHEMA.md](SCHEMA.md) for complete JSON definitions and examples.
