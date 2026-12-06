#!/usr/bin/env python3
"""Tests for configurable generated-work paths."""
from __future__ import annotations

import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))

from build_paths import ROOT as PATHS_ROOT, build_root, deps_root, dist_root, work_root  # noqa: E402


class BuildPathsTests(unittest.TestCase):
    def test_default_preserves_legacy_repository_local_layout(self) -> None:
        with patch.dict(os.environ, {}, clear=False):
            os.environ.pop("CDIN_WORK_ROOT", None)
            self.assertEqual(PATHS_ROOT, ROOT)
            self.assertEqual(work_root(), ROOT)
            self.assertEqual(deps_root(), ROOT / ".deps")
            self.assertEqual(build_root(), ROOT / "build")
            self.assertEqual(dist_root(), ROOT / "dist")

    def test_default_paths_follow_an_injected_checkout_root(self) -> None:
        with tempfile.TemporaryDirectory(prefix="cdin-checkout-root-") as temporary:
            checkout = Path(temporary).resolve() / "checkout"
            checkout.mkdir()
            with patch.dict(os.environ, {}, clear=False):
                os.environ.pop("CDIN_WORK_ROOT", None)
                self.assertEqual(work_root(checkout), checkout)
                self.assertEqual(deps_root(checkout), checkout / ".deps")
                self.assertEqual(build_root(checkout), checkout / "build")
                self.assertEqual(dist_root(checkout), checkout / "dist")

    def test_dedicated_cache_root_redirects_all_generated_trees(self) -> None:
        external = Path.home().resolve() / ".cache" / "cdin-work"
        with patch.dict(os.environ, {"CDIN_WORK_ROOT": str(external)}):
            self.assertEqual(work_root(), external)
            self.assertEqual(deps_root(), external / ".deps")
            self.assertEqual(build_root(), external / "build")
            self.assertEqual(dist_root(), external / "dist")

    def test_relative_override_is_rejected(self) -> None:
        with patch.dict(os.environ, {"CDIN_WORK_ROOT": ".cache/cdin"}):
            with self.assertRaisesRegex(ValueError, "must be exactly"):
                work_root()

    def test_arbitrary_absolute_override_is_rejected(self) -> None:
        with tempfile.TemporaryDirectory(prefix="cdin-untrusted-work-root-") as temporary:
            with patch.dict(os.environ, {"CDIN_WORK_ROOT": temporary}):
                with self.assertRaisesRegex(ValueError, "must be exactly"):
                    work_root()

    def test_path_inside_checkout_is_rejected(self) -> None:
        with patch.dict(os.environ, {"CDIN_WORK_ROOT": str(ROOT / ".cache" / "cdin")}):
            with self.assertRaisesRegex(ValueError, "must be exactly"):
                work_root()

    def test_clean_rejects_symlinked_generated_parent(self) -> None:
        from clean import remove

        with tempfile.TemporaryDirectory(prefix="cdin-clean-root-") as temporary:
            root = Path(temporary).resolve() / "work"
            root.mkdir()
            outside = Path(temporary).resolve() / "outside"
            outside.mkdir()
            sentinel = outside / "sentinel.txt"
            sentinel.write_text("keep", encoding="utf-8")
            try:
                (root / ".deps").symlink_to(outside, target_is_directory=True)
            except (OSError, NotImplementedError) as error:
                self.skipTest(f"directory symlinks are unavailable: {error}")
            generated = root / ".deps" / "registry-workspace-tui"
            with self.assertRaisesRegex(ValueError, "symlinked parent"):
                remove(generated, root=root)
            self.assertEqual(sentinel.read_text(encoding="utf-8"), "keep")

    def test_clean_unlinks_leaf_symlink_without_touching_target(self) -> None:
        from clean import remove

        with tempfile.TemporaryDirectory(prefix="cdin-clean-leaf-") as temporary:
            root = Path(temporary).resolve() / "work"
            root.mkdir()
            outside = Path(temporary).resolve() / "outside"
            outside.mkdir()
            sentinel = outside / "sentinel.txt"
            sentinel.write_text("keep", encoding="utf-8")
            link = root / "dist"
            try:
                link.symlink_to(outside, target_is_directory=True)
            except (OSError, NotImplementedError) as error:
                self.skipTest(f"directory symlinks are unavailable: {error}")
            remove(link, root=root)
            self.assertFalse(link.is_symlink())
            self.assertEqual(sentinel.read_text(encoding="utf-8"), "keep")

    def test_checkout_root_itself_is_rejected(self) -> None:
        with patch.dict(os.environ, {"CDIN_WORK_ROOT": str(ROOT)}):
            with self.assertRaisesRegex(ValueError, "must be exactly"):
                work_root()


if __name__ == "__main__":
    unittest.main()
