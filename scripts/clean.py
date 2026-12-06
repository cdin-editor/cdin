#!/usr/bin/env python3
"""Remove generated CDIN build and Registry workspace directories portably."""
from __future__ import annotations

import argparse
import os
import shutil
from pathlib import Path

try:
    from .build_paths import build_root, deps_root, dist_root, work_root
except ImportError:  # Direct execution: scripts/ is sys.path[0].
    from build_paths import build_root, deps_root, dist_root, work_root


def remove(path: Path, *, root: Path) -> None:
    resolved = Path(os.path.abspath(path))
    try:
        relative = resolved.relative_to(root)
    except ValueError as exc:
        raise ValueError(f"refusing to remove a path outside the CDIN work root: {resolved}") from exc
    if not relative.parts or resolved == root:
        raise ValueError("refusing to remove the CDIN work root itself")
    if resolved.is_dir() and not resolved.is_symlink():
        shutil.rmtree(resolved)
    elif resolved.exists() or resolved.is_symlink():
        resolved.unlink()


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--build-dir", default=str(build_root() / "standalone"))
    args = parser.parse_args()
    root = work_root()
    build_dir = Path(args.build_dir)
    if not build_dir.is_absolute():
        build_dir = root / build_dir

    dependency_root = deps_root()
    paths = [
        build_dir,
        root / "build-tests",
        dist_root(),
        *dependency_root.glob("registry-workspace-*"),
        *dependency_root.glob("registry-replay-*"),
    ]
    for path in paths:
        remove(path, root=root)
        print(f"removed {path.relative_to(root)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
