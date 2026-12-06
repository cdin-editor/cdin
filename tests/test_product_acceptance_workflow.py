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

    def test_release_branch_and_beta_candidate_triggers_are_explicit(self) -> None:
        content = WORKFLOW.read_text(encoding="utf-8")
        self.assertIn("  push:\\n    branches:\\n      - main\\n      - 'release/**'", content)
        self.assertIn("  workflow_dispatch:", content)
        self.assertIn('if [[ "$GITHUB_REF" == refs/heads/release/* ]]', content)
        self.assertIn("CDIN_PRODUCT_VERSION=0.3.0-beta.1", content)

    def test_product_matrix_uses_static_bash_for_every_target(self) -> None:
        content = WORKFLOW.read_text(encoding="utf-8")
        self.assertIn("    defaults:\\n      run:\\n        shell: bash", content)
        self.assertNotIn("matrix.shell", content)
        self.assertEqual(content.count("shell: bash"), 1)



if __name__ == "__main__":
    unittest.main()
