# PHOT Architecture (`ARCHITECTURE.md`)

## Layer Diagram

```text
+-----------------------------------------------------------------------+
|                       demo_host (Win32 + D3D11)                       |
|   Window + SwapChain + Rotating Triangle + In-Process Present Hook    |
+-----------------------------------+-----------------------------------+
                                    |
          +-------------------------+-------------------------+
          v                                                   v
+-------------------+                               +-------------------+
|     Overlay       |                               |       Host        |
| (d3d11_overlay &  |------------------------------>| (host.hpp/.cpp)   |
|   overlay.cpp)    |  reads Snapshot / applies     |  - Authority      |
+---------+---------+  bindings via Host API        |  - Snapshot       |
          |                                         +----+---------+----+
          v                                              |         |
+-------------------+                                    v         v
|       Menu        |                             +----------+ +----------+
| (menu_root + tabs |                             |  Config  | |Lifecycle |
|  State / Motion / |                             | (JSON v1)| | (TopoSort|
|    Telemetry)     |                             +----------+ |  Hooks)  |
+-------------------+                                          +----+-----+
                                                                    |
                                                                    v
                                                              +-----------+
                                                              |  Plugins  |
                                                              | (DLLs in  |
                                                              | ./plugins)|
                                                              +-----------+
```

## Layer Responsibilities

### Host
The **Host** layer (`include/phot/host.hpp`, `src/host.cpp`) is the central coordinator of PHOT. It owns the active `Config`, the loaded plugin registry, and the in-memory mock `Snapshot`. Its public lifecycle methods (`init`, `load_all`, `tick`, `shutdown`) drive configuration loading, plugin activation, per-frame mock simulation updates, and orderly teardown, while exposing `get_snapshot()` and `apply_binding()` as the sole state mutation boundary.

### Plugin
The **Plugin** layer (`include/phot/plugin.hpp`, `src/plugin.cpp`) defines the binary-stable `phot::Plugin` interface and `extern "C"` factory exports (`phot_plugin_create`, `phot_plugin_destroy`). Its discovery scanner reads `./plugins/*/manifest.json`, validates required fields, rejects any manifest where `api_version != 1`, and loads local plugin DLLs into `demo_host`'s own process via `LoadLibraryA` with RAII teardown that destroys plugin objects before releasing their DLL module handle.

### Lifecycle
The **Lifecycle** layer (`include/phot/lifecycle.hpp`, `src/lifecycle.cpp`) resolves plugin load order using Kahn's topological sort over manifest `dependencies`. Plugins referencing missing dependencies, transitive missing dependencies, or participating in dependency cycles are logged as errors and skipped. Valid plugins receive `on_load(Host&)` in dependency order, `on_update(float dt)` every frame in the same order, and `on_unload()` in strict reverse order during shutdown.

### Config
The **Config** layer (`include/phot/config.hpp`, `src/config.cpp`) manages persistent JSON serialization using `nlohmann/json` under schema `phot/config/v1`. It stores overlay preferences, named key/value bindings, and telemetry thresholds. When `phot.json` is absent on startup, `phot::load` automatically materializes and saves a valid default configuration file.

### Overlay
The **Overlay** layer (`include/phot/overlay.hpp`, `src/overlay.cpp`, `src/d3d11_overlay.cpp`) isolates Dear ImGui initialization, per-frame rendering, visibility toggling, and shutdown from any hooking mechanism. `overlay.cpp` manages thread-safe visibility and host-pointer state, while `d3d11_overlay.cpp` wraps `ImGui_ImplWin32` and `ImGui_ImplDX11`. Swap chain hooking stays strictly inside `app/demo_host.cpp`, keeping the reusable library free of MinHook or vtable patching.

### Menu
The **Menu** layer (`menu/menu_root.cpp`, `menu/tabs/tab_state.cpp`, `menu/tabs/tab_motion.cpp`, `menu/tabs/tab_telemetry.cpp`) renders the `"PHOT Overlay"` ImGui window and its three domain tabs (**State**, **Motion**, and **Telemetry**). Every widget binds directly to `phot::Host`'s own `Snapshot` and `Config` via `apply_binding` and `set_binding_enabled`, cleanly decoupling UI controls from simulation internals.

### Authority
The **Authority** layer is represented by `Snapshot::authority` inside `phot::Host`. Because `demo_host` owns the simulation loop and all entity data, `Host` is the sole authoritative owner of `subjects`, `adversaries`, and `objects`. Bindings requested from the overlay menu or plugins can only mutate `Host`'s own mock state—never any external process, memory region, or remote server.
