#!/usr/bin/env python3
"""Resolve CDIN-generated work paths without moving the source checkout.

Set CDIN_WORK_ROOT to the exact `$HOME/.cache/cdin-work` path when building
a checkout stored on a WSL DrvFS mount. The source tree remains at
scripts/build_paths.py's repository root; only generated state is redirected.
"""
from __future__ import annotations

import os
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def work_root(repository_root: Path = ROOT) -> Path:
    """Return the external work root, or the repository for legacy layouts.

    CDIN_WORK_ROOT is an opt-in switch for one dedicated, per-user work
    directory. Do not turn arbitrary environment input into a filesystem path:
    make clean removes generated directories beneath this root.
    """
    raw = os.environ.get("CDIN_WORK_ROOT", "").strip()
    if not raw:
        return repository_root.resolve()

    home = Path.home().resolve()
    cache_root = home / ".cache"
    expected = cache_root / "cdin-work"
    if cache_root.is_symlink() or expected.is_symlink():
        raise ValueError(
            "CDIN_WORK_ROOT cannot use a symlinked ~/.cache or cdin-work directory"
        )
    if raw != os.fspath(expected):
        raise ValueError(
            "CDIN_WORK_ROOT must be exactly $HOME/.cache/cdin-work; "
            "this dedicated location keeps cleanup scoped to CDIN-generated files"
        )

    repository = repository_root.resolve()
    if (
        expected == repository
        or expected in repository.parents
        or repository in expected.parents
    ):
        raise ValueError(
            "CDIN_WORK_ROOT must be separate from the CDIN source checkout"
        )
    return expected


def deps_root(repository_root: Path = ROOT) -> Path:
    """Directory for downloaded dependencies, SDKs and Registry workspaces."""
    return work_root(repository_root) / ".deps"


def build_root(repository_root: Path = ROOT) -> Path:
    """Directory for generated CMake and component build trees."""
    return work_root(repository_root) / "build"


def dist_root(repository_root: Path = ROOT) -> Path:
    """Directory for generated source/product distributions and reports."""
    return work_root(repository_root) / "dist"
