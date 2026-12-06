"""Consistent full SemVer handling across CDIN configure, build and package paths."""
from __future__ import annotations

import os
import sys
import unittest
from unittest.mock import patch
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))

from configure import product_version_from_environment  # noqa: E402
from build_stack import product_version_cmake_option  # noqa: E402
from package_distribution import SEMVER  # noqa: E402


class ProductVersionTests(unittest.TestCase):
    def test_build_metadata_and_prerelease_are_valid_across_all_paths(self) -> None:
        version = "0.3.0-beta.1+build.7"
        with patch.dict(os.environ, {"CDIN_PRODUCT_VERSION": f"v{version}"}):
            self.assertEqual(product_version_from_environment(), version)
        self.assertEqual(
            product_version_cmake_option({"CDIN_PRODUCT_VERSION": f"v{version}"}),
            [f"-DCDIN_PRODUCT_VERSION={version}"],
        )
        self.assertIsNotNone(SEMVER.fullmatch(version))

    def test_plain_stable_version_is_valid(self) -> None:
        version = "0.3.0"
        with patch.dict(os.environ, {"CDIN_PRODUCT_VERSION": version}):
            self.assertEqual(product_version_from_environment(), version)
        self.assertEqual(
            product_version_cmake_option({"CDIN_PRODUCT_VERSION": version}),
            [f"-DCDIN_PRODUCT_VERSION={version}"],
        )
        self.assertIsNotNone(SEMVER.fullmatch(version))

    def test_malformed_identifiers_are_rejected(self) -> None:
        for version in ("0.3.0-beta..1", "0.3.0+", "0.3.0-beta.01"):
            with self.subTest(version=version):
                with patch.dict(os.environ, {"CDIN_PRODUCT_VERSION": version}):
                    with self.assertRaises(ValueError):
                        product_version_from_environment()
                with self.assertRaises(RuntimeError):
                    product_version_cmake_option({"CDIN_PRODUCT_VERSION": version})
                self.assertIsNone(SEMVER.fullmatch(version))


if __name__ == "__main__":
    unittest.main()
