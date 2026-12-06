"""Protect the clean product acceptance workflow and its PR concurrency behavior."""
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
        ):
            with self.subTest(path=path):
                self.assertIn(path, content)

    def test_new_pull_request_revision_replaces_only_stale_pr_acceptance(self) -> None:
        content = WORKFLOW.read_text(encoding="utf-8")
        self.assertIn("group: product-acceptance-${{ github.ref }}", content)
        self.assertIn(
            "cancel-in-progress: ${{ github.event_name == 'pull_request' }}",
            content,
        )
        self.assertIn('  push:\n    # Keep release branches eligible for exact-head installed-product acceptance.\n    branches: [main, "release/*"]', content)
        self.assertIn("  workflow_dispatch:", content)
        self.assertIn('    tags: ["v*"]', content)
        self.assertIn("CDIN_PRODUCT_VERSION: ${{ github.ref_type == 'tag' && github.ref_name || '' }}", content)

    def test_matrix_shell_is_selected_per_step_not_from_defaults(self) -> None:
        content = WORKFLOW.read_text(encoding="utf-8")
        self.assertNotIn("defaults:\\n      run:\\n        shell: ${{ matrix.shell }}", content)
        self.assertEqual(
            content.count("        shell: ${{ matrix.shell }}\\n        run:"),
            13,
        )


if __name__ == "__main__":
    unittest.main()
