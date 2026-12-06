"""Guard the manual CDIN Beta publication handoff to Pipeline."""
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
WORKFLOW = ROOT / ".github" / "workflows" / "publish-beta.yml"
PRODUCT_ACCEPTANCE = ROOT / ".github" / "workflows" / "product-acceptance.yml"
PIPELINE_REF = "0a7ecbbb77421e541cf3820f6384c407c792f997"


class ImmutableProductReleaseWorkflowTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.workflow = WORKFLOW.read_text(encoding="utf-8")
        cls.product_acceptance = PRODUCT_ACCEPTANCE.read_text(encoding="utf-8")

    def test_is_manual_and_requires_exact_source_run_and_sha(self) -> None:
        self.assertIn("  workflow_dispatch:", self.workflow)
        self.assertIn("      source_run_id:", self.workflow)
        self.assertIn("      source_sha:", self.workflow)
        self.assertIn("      product_version:", self.workflow)
        self.assertIn('default: "0.3.0-beta.1"', self.workflow)
        self.assertIn("if: github.ref == 'refs/heads/main'", self.workflow)

    def test_calls_the_exact_immutable_pipeline_workflow_commit(self) -> None:
        reference = f"m-mdy-m/pipeline/.github/workflows/versioned-product-release.yml@{PIPELINE_REF}"
        self.assertIn(f"uses: {reference}", self.workflow)
        self.assertIn(f"pipeline-ref: {PIPELINE_REF}", self.workflow)

    def test_passes_the_exact_product_acceptance_workflow_and_run_identity(self) -> None:
        self.assertIn("source-workflow-path: .github/workflows/product-acceptance.yml", self.workflow)
        self.assertIn("source-run-id: ${{ inputs.source_run_id }}", self.workflow)
        self.assertIn("source-sha: ${{ inputs.source_sha }}", self.workflow)
        self.assertIn("repository: ${{ github.repository }}", self.workflow)
        self.assertIn('artifact-pattern: "cdin-installed-product-*"', self.workflow)

    def test_requires_all_ten_target_profile_artifacts(self) -> None:
        for target in (
            "linux-x86_64",
            "linux-arm64",
            "macos-x86_64",
            "macos-arm64",
            "windows-x86_64",
        ):
            for profile in ("tui", "gui-sdl"):
                with self.subTest(target=target, profile=profile):
                    self.assertIn(
                        f'{{"target":"{target}","profile":"{profile}"}}',
                        self.workflow,
                    )

    def test_caller_grants_publisher_permissions_and_optional_release_token(self) -> None:
        for permission in (
            "contents: write",
            "actions: read",
            "id-token: write",
            "attestations: write",
            "artifact-metadata: write",
        ):
            self.assertIn(permission, self.workflow)
        self.assertIn("release-token: ${{ secrets.CDIN_RELEASE_TOKEN }}", self.workflow)
        self.assertIn("attest-release: true", self.workflow)

    def test_product_acceptance_exposes_a_validated_full_version_input_for_main_dispatch(self) -> None:
        self.assertIn("  workflow_dispatch:", self.product_acceptance)
        self.assertIn("      product_version:", self.product_acceptance)
        self.assertIn('default: ""', self.product_acceptance)
        self.assertIn('version="${REQUESTED_PRODUCT_VERSION#v}"', self.product_acceptance)
        self.assertIn("semver_regex=", self.product_acceptance)
        validation = self.product_acceptance.index('if [[ ! "$version" =~ $semver_regex ]]')
        export = self.product_acceptance.index("printf 'CDIN_PRODUCT_VERSION=%s\\n' \"$version\" >> \"$GITHUB_ENV\"")
        self.assertLess(validation, export)
        self.assertIn('"$identifier" == 0*', self.product_acceptance)
        self.assertNotIn('echo "CDIN_PRODUCT_VERSION=${REQUESTED_PRODUCT_VERSION#v}"', self.product_acceptance)


if __name__ == "__main__":
    unittest.main()
