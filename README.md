# PHOT (Plugin Host & Overlay Toolkit)

PHOT is a self-contained C++20 plugin host library, D3D11 ImGui overlay toolkit, and reference host application (`demo_host`) that we own and build from source.

## Scope & Safety
- `demo_host` is a standalone D3D11 application built in this repository that renders a rotating colored triangle and hosts an in-process ImGui overlay.
- The overlay hooks `IDXGISwapChain::Present` and `ResizeBuffers` strictly inside `demo_host`'s own process and swap chain.
- Plugins are loaded from `./plugins` next to `demo_host.exe` against PHOT's public headers.
- All state displayed in the overlay is mock simulation data generated inside `demo_host` or `sample_plugin`. No third-party processes are opened, inspected, or modified.

## Build (Windows x64)
```powershell
git submodule update --init --recursive
cmake -B build -A x64
cmake --build build --config Release
```

## Documentation
- [SPEC.md](docs/SPEC.md) — Scope, naming conventions, layout, and schemas
- [ARCHITECTURE.md](docs/ARCHITECTURE.md) — Layer architecture and responsibilities
- [SCHEMA.md](docs/SCHEMA.md) — Config, manifest, snapshot, and binding schemas
- [DEFENSE.md](docs/DEFENSE.md) — Scope and safety statement
- [tests/smoke.md](tests/smoke.md) — Manual smoke test checklist
