#!/usr/bin/env python3
"""Resolve CDIN-generated work paths without moving the source checkout.

Set CDIN_WORK_ROOT to an absolute directory on a native Linux filesystem when
building a checkout stored on a WSL DrvFS mount. The source tree remains at
scripts/build_paths.py's repository root; only generated state is redirected.
"""
from __future__ import annotations

import os
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def work_root(repository_root: Path = ROOT) -> Path:
    """Return the external work root, or the repository for legacy layouts.

    The override must be absolute and must not point into the source checkout.
    Resolving it before the containment check prevents a symlink from making
    generated files appear to be outside the repository when they are not.
    """
    raw = os.environ.get("CDIN_WORK_ROOT", "").strip()
    if not raw:
        return repository_root.resolve()

    candidate = Path(raw).expanduser()
    if not candidate.is_absolute():
        raise ValueError("CDIN_WORK_ROOT must be an absolute path")

    resolved = candidate.resolve()
    repository = repository_root.resolve()
    if resolved == repository or repository in resolved.parents:
        raise ValueError(
            "CDIN_WORK_ROOT must be outside the CDIN source checkout; "
            "use a separate directory such as $HOME/.cache/cdin-work"
        )
    return resolved


def deps_root(repository_root: Path = ROOT) -> Path:
    """Directory for downloaded dependencies, SDKs and Registry workspaces."""
    return work_root(repository_root) / ".deps"


def build_root(repository_root: Path = ROOT) -> Path:
    """Directory for generated CMake and component build trees."""
    return work_root(repository_root) / "build"


def dist_root(repository_root: Path = ROOT) -> Path:
    """Directory for generated source/product distributions and reports."""
    return work_root(repository_root) / "dist"
