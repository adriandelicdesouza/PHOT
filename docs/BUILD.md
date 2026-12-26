# Building PHOT on Windows x64

> **NOTE:** The Windows build has NOT been executed in the Linux agent environment. Steps above are documented but unverified.

## Prerequisites
- **OS**: Windows 10 or Windows 11 (x64)
- **Toolchain**: Visual Studio 2022 with the **Desktop development with C++** workload (MSVC x64 toolset + Windows 10/11 SDK)
- **Build System**: CMake 3.24 or newer
- **VCS**: Git with submodule support

## Build Commands
```powershell
git clone <repo> && cd phot
git submodule update --init --recursive
cmake -B build -A x64
cmake --build build --config Release
```

## Expected Artifacts
- `build/Release/demo_host.exe` (or `build/demo_host.exe` when `RUNTIME_OUTPUT_DIRECTORY_RELEASE` is flattened to `${CMAKE_BINARY_DIR}`)
- `build/Release/plugins/sample_plugin.dll` (or `build/plugins/sample_plugin.dll` alongside `plugins/sample_plugin/manifest.json`)

## Known MSVC-Specific Issues to Expect
- **`ImGui_ImplWin32_WndProcHandler` linkage**: Must be declared with linkage matching the Dear ImGui version pinned in `external/imgui` (typically `extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(...)` or `extern "C"` if overridden) and invoked from a `WM_NCDESTROY`/`WndProc` path consistent with `external/imgui/backends/imgui_impl_win32.cpp`.
- **DirectX import libraries**: `dxgi.lib`, `d3d11.lib`, and `d3dcompiler.lib` must be linked explicitly in `CMakeLists.txt` for `demo_host` (`target_link_libraries(demo_host PRIVATE d3d11 dxgi d3dcompiler minhook)`).
- **`/W4` and warnings-as-errors**: Compiling with `/W4` (and `/WX` if enabled) may flag `HRESULT` checks or narrowing conversions (such as `LPARAM`/`WPARAM` to `UINT`, `size_t` to `int`, or `double` to `float`); resolve these with explicit `static_cast` conversions rather than disabling compiler warnings.
- **MinHook linkage scope**: The `external/minhook` submodule must be built as a static library (`minhook`) and linked into `demo_host` only—never into `phot` or `sample_plugin`.
