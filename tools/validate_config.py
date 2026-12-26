#!/usr/bin/env python3
"""Validate a PHOT phot.json configuration file against schema phot/config/v1."""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path
from typing import Any


def is_number(val: Any) -> bool:
    return isinstance(val, (int, float)) and not isinstance(val, bool)


def is_int(val: Any) -> bool:
    return isinstance(val, int) and not isinstance(val, bool)


def validate_config(data: Any) -> list[str]:
    errors: list[str] = []

    if not isinstance(data, dict):
        return ["Root JSON value must be an object."]

    # Required top-level keys
    required_top = ["$schema", "version", "overlay", "bindings", "telemetry"]
    for key in required_top:
        if key not in data:
            errors.append(f"Missing required key: '{key}'")

    if "$schema" in data and data["$schema"] != "phot/config/v1":
        errors.append(f"Invalid '$schema': expected 'phot/config/v1', got {data['$schema']!r}")

    if "version" in data:
        if not is_int(data["version"]) or data["version"] != 1:
            errors.append(f"Invalid 'version': expected integer 1, got {data['version']!r}")

    # overlay section
    if "overlay" in data:
        overlay = data["overlay"]
        if not isinstance(overlay, dict):
            errors.append("'overlay' must be an object.")
        else:
            for k in ("enabled", "toggle_key", "font_scale"):
                if k not in overlay:
                    errors.append(f"Missing required key: 'overlay.{k}'")
            if "enabled" in overlay and not isinstance(overlay["enabled"], bool):
                errors.append("'overlay.enabled' must be a boolean.")
            if "toggle_key" in overlay and (
                not isinstance(overlay["toggle_key"], str) or not overlay["toggle_key"].strip()
            ):
                errors.append("'overlay.toggle_key' must be a non-empty string.")
            if "font_scale" in overlay:
                fs = overlay["font_scale"]
                if not is_number(fs) or not (0.5 <= float(fs) <= 3.0):
                    errors.append("'overlay.font_scale' must be a number in range [0.5, 3.0].")

    # bindings section
    if "bindings" in data:
        bindings = data["bindings"]
        if not isinstance(bindings, dict):
            errors.append("'bindings' must be an object mapping binding IDs to objects.")
        else:
            for bid, bval in bindings.items():
                if not isinstance(bid, str) or not bid.strip():
                    errors.append(f"Binding key must be a non-empty string, got {bid!r}")
                    continue
                if not isinstance(bval, dict):
                    errors.append(f"'bindings.{bid}' must be an object.")
                    continue
                for k in ("enabled", "value", "key"):
                    if k not in bval:
                        errors.append(f"Missing required key: 'bindings.{bid}.{k}'")
                if "enabled" in bval and not isinstance(bval["enabled"], bool):
                    errors.append(f"'bindings.{bid}.enabled' must be a boolean.")
                if "value" in bval and not is_number(bval["value"]):
                    errors.append(f"'bindings.{bid}.value' must be a number.")
                if "key" in bval and (not is_int(bval["key"]) or bval["key"] < 0 or bval["key"] > 255):
                    errors.append(f"'bindings.{bid}.key' must be an integer in range [0, 255].")
                if bid == "motion.multiplier" and "value" in bval and is_number(bval["value"]):
                    if not (0.1 <= float(bval["value"]) <= 5.0):
                        errors.append("'bindings.motion.multiplier.value' must be in range [0.1, 5.0].")

    # telemetry section
    if "telemetry" in data:
        telemetry = data["telemetry"]
        if not isinstance(telemetry, dict):
            errors.append("'telemetry' must be an object.")
        else:
            if "max_distance" not in telemetry:
                errors.append("Missing required key: 'telemetry.max_distance'")
            else:
                md = telemetry["max_distance"]
                if not is_number(md) or not (10.0 <= float(md) <= 500.0):
                    errors.append("'telemetry.max_distance' must be a number in range [10.0, 500.0].")

    return errors


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Validate a PHOT config JSON file against schema phot/config/v1."
    )
    parser.add_argument(
        "path",
        nargs="?",
        type=Path,
        default=Path("phot.json"),
        help="Path to phot.json (default: ./phot.json)",
    )
    args = parser.parse_args(argv)

    if not args.path.is_file():
        print(f"ERROR: config file not found: {args.path}", file=sys.stderr)
        return 1

    try:
        data = json.loads(args.path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as exc:
        print(f"ERROR: failed to parse JSON in {args.path}: {exc}", file=sys.stderr)
        return 1

    errors = validate_config(data)
    if errors:
        print(f"INVALID ({len(errors)} error(s)):", file=sys.stderr)
        for err in errors:
            print(f"  - {err}", file=sys.stderr)
        return 1

    print("OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
