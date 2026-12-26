#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO_ROOT"

TMP_DIR="$(mktemp -d)"
trap 'rm -rf "$TMP_DIR"' EXIT

echo "[1/4] Compiling portable C++20 modules with g++ -std=c++20 -Wall -Wextra -Werror..."
PORTABLE_SOURCES=(
    src/logging.cpp
    src/config.cpp
    src/plugin.cpp
    src/lifecycle.cpp
    src/host.cpp
    src/overlay.cpp
    src/d3d11_overlay.cpp
    menu/menu_root.cpp
    menu/tabs/tab_state.cpp
    menu/tabs/tab_motion.cpp
    menu/tabs/tab_telemetry.cpp
    plugins/sample_plugin/plugin.cpp
)

for src in "${PORTABLE_SOURCES[@]}"; do
    obj="$TMP_DIR/$(echo "$src" | tr '/' '_').o"
    g++ -std=c++20 -Wall -Wextra -Werror \
        -Iinclude \
        -Iexternal/json/single_include \
        -Iexternal/imgui \
        -c "$src" -o "$obj"
done

echo "[2/4] Running Python tooling checks..."
python3 tools/gen_manifest.py \
    --id check.plugin \
    --name "Check Plugin" \
    --version 0.1.0 \
    --deps sample.plugin \
    --output "$TMP_DIR/manifest.json"

cat > "$TMP_DIR/phot.json" << 'EOF'
{
  "$schema": "phot/config/v1",
  "version": 1,
  "overlay": {
    "enabled": true,
    "toggle_key": "VK_OEM_3",
    "font_scale": 1.0
  },
  "bindings": {
    "motion.multiplier": {
      "enabled": true,
      "value": 1.0,
      "key": 0
    },
    "state.invariant": {
      "enabled": false,
      "value": 0.0,
      "key": 0
    }
  },
  "telemetry": {
    "max_distance": 250.0
  }
}
EOF
python3 tools/validate_config.py "$TMP_DIR/phot.json"

echo "[3/4] Auditing codebase for forbidden process/injection symbols..."
FORBIDDEN_PATTERN='OpenProcess|ReadProcessMemory|WriteProcessMemory|CreateRemoteThread|SetWindowsHookEx|VirtualAllocEx'
if grep -rnE "$FORBIDDEN_PATTERN" src/ app/ include/ menu/ plugins/ tools/gen_manifest.py tools/validate_config.py; then
    echo "ERROR: Forbidden symbol detected!" >&2
    exit 1
fi

echo "[4/4] Auditing MinHook confinement (app/demo_host.cpp only)..."
MINHOOK_PATTERN='MH_CreateHook|MH_EnableHook|MH_Uninit|MinHook'
if grep -rnE "$MINHOOK_PATTERN" src/ include/ menu/ plugins/; then
    echo "ERROR: MinHook reference found outside app/demo_host.cpp!" >&2
    exit 1
fi

echo "PORTABLE CHECK OK"
