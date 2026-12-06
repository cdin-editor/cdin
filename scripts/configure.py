#!/usr/bin/env python3
"""Configure the CDIN Composition Root without shell-specific substitution."""
from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
try:
    from .build_paths import build_root, deps_root
except ImportError:  # Direct execution: scripts/ is sys.path[0].
    from build_paths import build_root, deps_root

SEMVER = re.compile(
    r"^(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)"
    r"(?:-([0-9A-Za-z-]+(?:\.[0-9A-Za-z-]+)*))?"
    r"(?:\+([0-9A-Za-z-]+(?:\.[0-9A-Za-z-]+)*))?$"
)


def product_version_from_environment() -> str | None:
    """Return a validated full product version override, if the build is tagged."""
    value = os.environ.get("CDIN_PRODUCT_VERSION", "").strip()
    if not value:
        return None
    if value.startswith("v"):
        value = value[1:]
    match = SEMVER.fullmatch(value)
    if match is None:
        raise ValueError(f"CDIN_PRODUCT_VERSION is not valid SemVer: {value!r}")
    prerelease = match.group(4)
    if prerelease and any(
        identifier.isdigit() and len(identifier) > 1 and identifier.startswith("0")
        for identifier in prerelease.split(".")
    ):
        raise ValueError(f"CDIN_PRODUCT_VERSION has a numeric prerelease identifier with a leading zero: {value!r}")
    return value


def selected_package_version(
    manifest_path: Path, component_id: str, variant: str
) -> str:
    """Return exactly one Registry-selected package version."""
    if not manifest_path.is_file():
        raise FileNotFoundError(
            f"Registry manifest is missing at {manifest_path}; prepare the Registry workspace first"
        )
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    matches = [
        item.get("version")
        for item in manifest.get("components", [])
        if item.get("component_id") == component_id
        and item.get("variant") == variant
    ]
    if len(matches) != 1 or not isinstance(matches[0], str) or not matches[0]:
        raise ValueError(
            f"expected exactly one {component_id}/{variant} release in "
            f"{manifest_path}; found {matches}"
        )
    return matches[0]


def absolute_path(value: str) -> str:
    """Render paths with forward slashes for consistent CMake parsing on Windows."""
    return Path(value).expanduser().resolve().as_posix()


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--build-dir", default=str(build_root(ROOT) / "standalone"))
    parser.add_argument("--prefix", default=str(deps_root(ROOT) / "install"))
    parser.add_argument(
        "--profile",
        choices=("tui", "gui-sdl"),
        default=os.environ.get("CDIN_FRONTEND_VARIANT", "tui"),
    )
    args = parser.parse_args()

    manifest_path = (
        deps_root(ROOT) / f"registry-workspace-{args.profile}" / "registry-manifest.json"
    )
    backend_version = selected_package_version(manifest_path, "backend", "default")
    frontend_version = selected_package_version(
        manifest_path, "frontend", args.profile
    )
    gui_enabled = "ON" if args.profile == "gui-sdl" else "OFF"

    command = [
        "cmake",
        "-S", absolute_path(str(ROOT)),
        "-B", absolute_path(args.build_dir),
        "-DCMAKE_BUILD_TYPE=Release",
        f"-DCMAKE_INSTALL_PREFIX={absolute_path(args.prefix)}",
        f"-DCDIN_RUNTIME_SOURCE_DIR={absolute_path(str(deps_root(ROOT) / 'src' / 'runtime'))}",
        f"-DCDIN_REGISTRY_WORKSPACE={absolute_path(str(deps_root(ROOT) / f'registry-workspace-{args.profile}'))}",
        f"-DCDIN_REGISTRY_PROFILE={args.profile}",
        f"-DCDIN_BACKEND_PACKAGE_VERSION={backend_version}",
        f"-DCDIN_FRONTEND_PACKAGE_VERSION={frontend_version}",
        f"-DCDIN_ENABLE_GUI_SDL={gui_enabled}",
    ]
    product_version = product_version_from_environment()
    if product_version is not None:
        command.append(f"-DCDIN_PRODUCT_VERSION={product_version}")
    print("+", " ".join(command), flush=True)
    subprocess.run(command, cwd=ROOT, check=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
