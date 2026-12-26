#!/usr/bin/env python3
"""Generate a PHOT plugin manifest.json (schema phot/plugin/v1)."""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path


def parse_deps(raw_deps: list[str] | None) -> list[str]:
    if not raw_deps:
        return []
    deps: list[str] = []
    for item in raw_deps:
        for part in item.split(","):
            cleaned = part.strip()
            if cleaned and cleaned not in deps:
                deps.append(cleaned)
    return deps


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Generate a phot/plugin/v1 manifest.json file."
    )
    parser.add_argument("--id", required=True, help="Unique plugin identifier (e.g. sample.plugin)")
    parser.add_argument("--name", required=True, help="Human-readable plugin name")
    parser.add_argument("--version", required=True, help="Semantic version string (e.g. 0.1.0)")
    parser.add_argument(
        "--deps",
        action="append",
        default=[],
        help="Plugin dependency ID(s); repeat flag or pass comma-separated list",
    )
    parser.add_argument(
        "--api-version",
        type=int,
        default=1,
        help="PHOT plugin API version (default: 1)",
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=Path("manifest.json"),
        help="Output file path (default: manifest.json)",
    )

    args = parser.parse_args(argv)

    if args.api_version != 1:
        print(f"ERROR: unsupported api_version {args.api_version} (expected 1)", file=sys.stderr)
        return 1

    manifest = {
        "$schema": "phot/plugin/v1",
        "id": args.id.strip(),
        "name": args.name.strip(),
        "version": args.version.strip(),
        "api_version": args.api_version,
        "dependencies": parse_deps(args.deps),
    }

    if not manifest["id"] or not manifest["name"] or not manifest["version"]:
        print("ERROR: --id, --name, and --version must be non-empty strings", file=sys.stderr)
        return 1

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"Wrote {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
