#!/usr/bin/env python3
"""Guard CDIN's native product matrix against architecture coverage regressions."""
from __future__ import annotations

from pathlib import Path
import hashlib
import json
import re
import tomllib
import unittest


ROOT = Path(__file__).resolve().parents[1]
WORKFLOW = ROOT / ".github" / "workflows" / "ci.yml"
PRODUCT_ACCEPTANCE_WORKFLOW = ROOT / ".github" / "workflows" / "product-acceptance.yml"

EXPECTED_TARGETS = {
    "linux-x86_64": "ubuntu-24.04",
    "linux-arm64": "ubuntu-24.04-arm",
    "macos-arm64": "macos-latest",
    "macos-x86_64": "macos-15-intel",
    "windows-x86_64": "windows-latest",
}
EXPECTED_PROFILES = {"tui", "gui-sdl"}


class NativeProductMatrixTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.workflow = WORKFLOW.read_text(encoding="utf-8")
        match = re.search(
            r"(?ms)^        include:\n(?P<entries>(?:          - target: [^\n]+\n"
            r"(?:            [^\n]*\n)*)+)",
            cls.workflow,
        )
        if match is None:
            raise AssertionError("full-stack native target matrix is missing")
        entries = re.findall(
            r"(?ms)^          - target: ([^\n]+)\n((?:            [^\n]*\n)*)",
            match.group("entries"),
        )
        cls.matrix = []
        for target, body in entries:
            os_match = re.search(r"^            os: ([^\n]+)$", body, re.MULTILINE)
            profile_match = re.search(
                r"^            profile: (tui|gui-sdl)$", body, re.MULTILINE
            )
            if os_match is None or profile_match is None:
                raise AssertionError(f"incomplete matrix entry for {target}")
            cls.matrix.append((target, os_match.group(1), profile_match.group(1)))

    def test_each_supported_native_target_runs_both_profiles(self) -> None:
        actual = {(target, profile) for target, _, profile in self.matrix}
        expected = {
            (target, profile)
            for target in EXPECTED_TARGETS
            for profile in EXPECTED_PROFILES
        }
        self.assertEqual(actual, expected)
        self.assertEqual(len(self.matrix), 10)

    def test_runner_labels_match_the_declared_architecture(self) -> None:
        for target, runner, _ in self.matrix:
            self.assertEqual(runner, EXPECTED_TARGETS[target], target)

    def test_linux_distribution_builds_use_the_glibc_239_baseline(self) -> None:
        linux_x86 = {
            runner for target, runner, _ in self.matrix if target == "linux-x86_64"
        }
        self.assertEqual(linux_x86, {"ubuntu-24.04"})

        acceptance = PRODUCT_ACCEPTANCE_WORKFLOW.read_text(encoding="utf-8")
        self.assertIn("target: linux-x86_64\n            os: ubuntu-24.04", acceptance)
        self.assertIn("target: linux-arm64\n            os: ubuntu-24.04-arm", acceptance)

    def test_each_matrix_job_verifies_its_actual_host_and_windows_abi(self) -> None:
        self.assertIn("CDIN_EXPECTED_TARGET: ${{ matrix.target }}", self.workflow)
        self.assertIn("Verify native runner target identity", self.workflow)
        self.assertIn("platform.machine().lower()", self.workflow)
        self.assertIn('os.environ.get("MSYSTEM") != "UCRT64"', self.workflow)

    def test_product_acceptance_checks_the_staged_sdl3_sdk_prefix(self) -> None:
        acceptance = PRODUCT_ACCEPTANCE_WORKFLOW.read_text(encoding="utf-8")
        build_stack = (ROOT / "scripts" / "build_stack.py").read_text(encoding="utf-8")
        self.assertIn('PREFIX = deps_root(ROOT) / "install"', build_stack)
        self.assertIn(
            'sdl_sdk = root / ".deps" / "install" / "share" / "cdin" / "sdl3-sdk.json"',
            acceptance,
        )
        self.assertNotIn(
            'sdl_sdk = root / ".deps" / "sdk" / "share" / "cdin" / "sdl3-sdk.json"',
            acceptance,
        )

    def test_make_build_runs_the_complete_staged_stack(self) -> None:
        makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        self.assertIn("build: stack", makefile)
        self.assertNotIn("build: configure", makefile)
        self.assertIn("BUILD_ROOT ?= $(WORK_ROOT)/build", makefile)
        self.assertIn('scripts/clean.py --build-dir "$(BUILD_ROOT)"', makefile)

    def test_product_catalog_is_immutable_and_workflows_need_no_cross_repo_token(self) -> None:
        catalog_path = ROOT / "registry" / "catalog-index.json"
        catalog_bytes = catalog_path.read_bytes()
        catalog = json.loads(catalog_bytes)
        lock = tomllib.loads((ROOT / "deps.lock").read_text(encoding="utf-8"))
        pin = lock["tooling"]["cdin_catalog"]

        self.assertEqual(pin["path"], "registry/catalog-index.json")
        self.assertEqual(hashlib.sha256(catalog_bytes).hexdigest(), pin["sha256"])
        self.assertIn("entries", catalog)
        self.assertNotIn("release_sources", catalog)
        self.assertEqual(len(catalog["entries"]), 6)
        for entry in catalog["entries"]:
            self.assertRegex(entry["metadata_sha256"], r"^[0-9a-f]{64}$")
            self.assertTrue(entry["metadata_uri"].startswith("https://github.com/cdin-editor/"))
            self.assertIn("/releases/download/", entry["metadata_uri"])
            self.assertNotIn("api.github.com", entry["metadata_uri"])

        for path in (WORKFLOW, PRODUCT_ACCEPTANCE_WORKFLOW):
            with self.subTest(workflow=path.name):
                content = path.read_text(encoding="utf-8")
                self.assertNotIn("REGISTRY_GITHUB_API_TOKEN", content)
                self.assertNotIn("CDIN_GITHUB_READ_TOKEN", content)
                self.assertNotIn("Verify Registry Release discovery token", content)


    def test_registry_manifest_verifier_receives_the_configured_workspace(self) -> None:
        cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
        registry = (ROOT / "scripts" / "registry.py").read_text(encoding="utf-8")
        self.assertIn('--workspace "${CDIN_REGISTRY_WORKSPACE}"', cmake)
        self.assertIn('parser.add_argument("--workspace", type=Path, default=None', registry)
        self.assertIn('workspace=args.workspace', registry)

    def test_agent_credentials_match_the_static_catalog_bootstrap(self) -> None:
        agents = (ROOT / "AGENTS.md").read_text(encoding="utf-8")
        self.assertNotIn("CDIN_GITHUB_READ_TOKEN", agents)
        self.assertIn("does not perform cross-repository Release/tag REST API discovery", agents)


    def test_product_acceptance_repeats_a_full_install_from_verified_offline_caches(self) -> None:
        acceptance = PRODUCT_ACCEPTANCE_WORKFLOW.read_text(encoding="utf-8")
        registry = (ROOT / "scripts" / "registry.py").read_text(encoding="utf-8")
        self.assertIn("Remove only the previous Registry workspace outputs", acceptance)
        self.assertIn("registry-workspace-{profile}", acceptance)
        self.assertIn("registry-replay-{profile}", acceptance)
        self.assertIn('shutil.rmtree(path)', acceptance)
        self.assertIn('CDIN_OFFLINE: "1"', acceptance)
        self.assertIn('python scripts/deps.py --force', acceptance)
        self.assertIn("Reinstall the product using verified warm caches only", acceptance)
        self.assertIn("run: make install", acceptance)
        self.assertIn('command.append("--offline")', registry)
        self.assertIn('registry_replay_command(', registry)
        self.assertIn('offline=offline', registry)
        # Cache roots must survive between the cold and warm/offline passes.
        self.assertIn('REGISTRY_CACHE = WORKSPACE_ROOT / "cache" / "registry"', registry)
        self.assertIn('REGISTRY_METADATA_CACHE = WORKSPACE_ROOT / "cache" / "registry-metadata"', registry)

    def test_matrix_artifacts_are_unique_per_target_and_profile(self) -> None:
        for artifact in (
            "cdin-headless-benchmark",
            "cdin-source-snapshot",
            "cdin-installed-product",
        ):
            self.assertIn(
                f"name: {artifact}-${{{{ matrix.target }}}}-${{{{ matrix.profile }}}}",
                self.workflow,
            )
            self.assertNotIn(
                f"name: {artifact}-${{{{ runner.os }}}}-${{{{ matrix.profile }}}}",
                self.workflow,
            )


if __name__ == "__main__":
    unittest.main()
