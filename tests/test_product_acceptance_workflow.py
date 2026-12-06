"""Protect the clean product acceptance workflow and its concurrency contract."""
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
WORKFLOW = ROOT / ".github" / "workflows" / "product-acceptance.yml"


class ProductAcceptanceWorkflowTests(unittest.TestCase):
    def test_artifact_first_changes_run_acceptance_on_pull_requests(self) -> None:
        content = WORKFLOW.read_text(encoding="utf-8")
        self.assertIn("  pull_request:\n", content)
        for path in (
            '"CMakeLists.txt"',
            '"src/main.c"',
            '"deps.lock"',
            '"registry/**"',
            '"scripts/registry.py"',
            '"scripts/registry_artifact.py"',
            '"tests/test_registry_artifact.py"',
            '"tests/test_product_version.py"',
            '"tests/test_immutable_product_release_workflow.py"',
            '"README.md"',
            '"CHANGELOG.md"',
            '"SECURITY.md"',
            '"docs/development/integration-status.md"',
            '"docs/development/distribution.md"',
            '.github/workflows/publish-beta.yml',
        ):
            with self.subTest(path=path):
                self.assertIn(path, content)

    def test_release_candidate_version_is_selected_for_prs_only(self) -> None:
        content = WORKFLOW.read_text(encoding="utf-8")
        self.assertIn("  push:\n    branches: [main]", content)
        self.assertIn("  workflow_dispatch:", content)
        self.assertIn("      product_version:", content)
        self.assertIn("REQUESTED_PRODUCT_VERSION: ${{ inputs.product_version }}", content)
        self.assertIn('if [[ -n "${REQUESTED_PRODUCT_VERSION:-}" ]]', content)
        self.assertIn("CDIN_PRODUCT_VERSION=${REQUESTED_PRODUCT_VERSION#v}", content)
        self.assertIn('"${GITHUB_HEAD_REF:-}" == release/*', content)
        self.assertIn("CDIN_PRODUCT_VERSION=0.3.0-beta.1", content)
        self.assertNotIn("'release/**'", content)
    def test_manual_version_is_validated_before_github_env_write(self) -> None:
        content = WORKFLOW.read_text(encoding="utf-8")
        self.assertIn('semver_regex=', content)
        validation = content.index('if [[ ! "$version" =~ $semver_regex ]]')
        export = content.index("printf 'CDIN_PRODUCT_VERSION=%s\\\\n' \"$version\" >> \"$GITHUB_ENV\"")
        self.assertLess(validation, export)
        self.assertIn('"$identifier" == 0*', content)
        self.assertIn("The strict allowlist above prevents newlines or workflow-command injection.", content)
        self.assertNotIn('echo "CDIN_PRODUCT_VERSION=${REQUESTED_PRODUCT_VERSION#v}"', content)

    def test_every_product_matrix_run_has_an_immutable_concurrency_group(self) -> None:
        content = WORKFLOW.read_text(encoding="utf-8")
        self.assertIn("group: product-acceptance-${{ github.event_name == 'pull_request' && github.event.pull_request.number || github.run_id }}", content)
        self.assertIn("cancel-in-progress: ${{ github.event_name == 'pull_request' }}", content)

    def test_product_matrix_uses_the_native_windows_toolchain_shell(self) -> None:
        content = WORKFLOW.read_text(encoding="utf-8")
        self.assertIn(
            "    defaults:\\n      run:\\n        shell: ${{ matrix.shell }}",
            content,
        )
        self.assertEqual(content.count("shell: ${{ matrix.shell }}"), 1)
        self.assertIn("      - name: Select full product SemVer\\n        shell: bash", content)
        self.assertEqual(content.count("shell: 'msys2 {0}'"), 2)
        self.assertEqual(content.count("shell: bash"), 9)
        self.assertEqual(content.count("profile: tui"), 5)
        self.assertEqual(content.count("profile: gui-sdl"), 5)
        self.assertIn("MSYSTEM", content)
        self.assertIn('os.environ.get("MSYSTEM") != "UCRT64"', content)


if __name__ == "__main__":
    unittest.main()
