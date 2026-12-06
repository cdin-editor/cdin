"""Consistent full SemVer handling across CDIN configure, build and package paths."""
from __future__ import annotations

import os
import shutil
import subprocess
import sys
import tempfile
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

    def test_empty_semver_identifiers_are_rejected(self) -> None:
        for version in ("0.3.0-beta..1", "0.3.0+", "0.3.0+build..7"):
            with self.subTest(version=version):
                with patch.dict(os.environ, {"CDIN_PRODUCT_VERSION": version}):
                    with self.assertRaises(ValueError):
                        product_version_from_environment()
                with self.assertRaises(RuntimeError):
                    product_version_cmake_option({"CDIN_PRODUCT_VERSION": version})
                self.assertIsNone(SEMVER.fullmatch(version))

    def test_numeric_prerelease_identifiers_with_leading_zero_are_rejected(self) -> None:
        version = "0.3.0-beta.01"
        with patch.dict(os.environ, {"CDIN_PRODUCT_VERSION": version}):
            with self.assertRaisesRegex(ValueError, "leading zero"):
                product_version_from_environment()
        with self.assertRaisesRegex(RuntimeError, "leading zero"):
            product_version_cmake_option({"CDIN_PRODUCT_VERSION": version})
        # The regex recognises the shape; the semantic rule is enforced by
        # the configure/build/package validation layer.
        self.assertIsNotNone(SEMVER.fullmatch(version))

    def test_absent_override_clears_a_previous_cmake_cache_value(self) -> None:
        self.assertEqual(
            product_version_cmake_option({}),
            ["-UCDIN_PRODUCT_VERSION"],
        )

    def test_direct_cmake_configuration_rejects_invalid_semver(self) -> None:
        cmake = shutil.which("cmake")
        if cmake is None:
            self.skipTest("CMake is not available in this test environment")

        invalid_versions = (
            "0.3.0-beta..1",
            "0.3.0-beta.01",
            "01.3.0",
        )
        for version in invalid_versions:
            with self.subTest(version=version), tempfile.TemporaryDirectory() as temporary:
                result = subprocess.run(
                    [
                        cmake,
                        "-S", str(ROOT),
                        "-B", str(Path(temporary) / "build"),
                        f"-DCDIN_PRODUCT_VERSION={version}",
                    ],
                    capture_output=True,
                    text=True,
                    check=False,
                )
                output = f"{result.stdout}\n{result.stderr}"
                self.assertNotEqual(result.returncode, 0, output)
                self.assertIn("CDIN_PRODUCT_VERSION", output)
                if version == "0.3.0-beta.01":
                    # CMake may wrap this diagnostic across multiple lines.
                    self.assertRegex(output, r"leading\s+zero")
                else:
                    self.assertIn("not valid SemVer", output)



if __name__ == "__main__":
    unittest.main()
