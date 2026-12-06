# Installed CDIN development distributions

**Status:** the installed-prefix distribution builder creates target/profile-qualified integration and CI artifacts. It is not yet a user-facing installer or a CDIN product release.

## What is packaged

The archive is created from the actual installed prefix at `.deps/install`, not from the Git source snapshot. Each target/profile bundle contains:

- `bin/cdin` (or `bin/cdin.exe`) and the files installed by the selected component packages;
- the Runtime Lua module tree under `share/cdin/lua`;
- the exact Registry Resolved Manifest under `share/cdin/registry-manifest.json`;
- `BUILD-INFO.json`, `LICENSE` and `NOTICE`.

Linux and macOS use `.tar.gz`; Windows UCRT64 uses `.zip`. The filename includes the full product SemVer, target OS/architecture and profile. `main` still produces the `0.2.0` development identity; Beta PR #162 uses CMake's numeric base `0.3.0` plus `CDIN_PRODUCT_VERSION=0.3.0-beta.1`, for example `cdin-0.3.0-beta.1-linux-x86_64-tui.tar.gz`. The extracted CLI, archive name, `BUILD-INFO.json` and distribution manifest must carry the same full product version. The Beta is a prerelease, not a declaration of `1.0.0` Stable compatibility.

The adjacent `.sha256` file hashes the archive. The adjacent `.manifest.json` binds its exact size and digest to the source commit, target ABI, profile, Registry version, Catalog metadata identities, Registry Manifest digest, component Release metadata and artifact/source provenance, environment contracts, build dependencies and CI run identity.

The Kernel dependency is the immutable **Kernel v1.2.3** target SDK, tag commit `2fb09f52dc1a9963cf358ec54d584c520e174e67`, ABI `1.1.0`; its archive also includes the separately versioned logger C API `0.1.0` SDK. The five exact target archive sizes and digests are pinned in `deps.lock`.

GUI-SDL uses the published immutable **SDL3 SDK 3.4.16** Release, tag `sdl3-sdk-v3.4.16`, tag-resolved commit `d249122c51acbab7262a6cd1e675922fd043bac7`. All five target archives and checksum sidecars are pinned in `deps.lock`. The producer-only SDL source archive is separately pinned for the explicit SDK publishing workflow; ordinary GUI-SDL consumers use the prebuilt SDK. TUI must not download, stage or link SDL3.

Current CDIN `main` consumes immutable Registry 1.0.1, Backend/Frontend 1.2.2, Kernel 1.2.3 and Runtime 1.0.0. Runtime v1.1.0 is published at [its immutable Release](https://github.com/cdin-editor/runtime/releases/tag/v1.1.0); Beta candidate [PR #162](https://github.com/cdin-editor/cdin/pull/162) carries the static Catalog/lock update to its metadata SHA-256. Product Acceptance on the latest PR head [47646957170](https://github.com/cdin-editor/cdin/actions/runs/47646957170) has created ten jobs (one active, nine queued); no install or offline pass is claimed. Registry 1.0.1 is already the verified consumer executable.

## Build and verification

The Pipeline `distribution-tests` task exercises Manifest validation, archive/checksum generation, bounded safe extraction, path collision/traversal rejection, provenance validation and failure cleanup. The `distribution` task runs after the selected stack has been installed.

The archive is staged in a temporary directory, extracted into a fresh directory outside the checkout, and verified before the archive, checksum and manifest are moved into the CI output directory. A failed extraction or executable smoke must leave no published candidate files.

The extracted executable is run with `--version` and `--check` without setting `CDIN_RUNTIME_ROOT`. This proves the headless Composition Root validation path can discover the bundled Runtime module tree relative to the extracted executable. It does **not** prove interactive TUI terminal startup/restoration or GUI-SDL startup/cleanup; those remain separate product acceptance gates.

A TUI bundle rejects SDL3 files and never acquires the SDL3 source or SDK. A normal GUI-SDL consumer obtains the exact immutable SDK through `scripts/sdl3_artifact.py`; the bootstrap verifies the tagged Release commit, GitHub asset size/digest, SHA-256 sidecar, package manifest, target ABI and static linkage before staging the SDK. The normal consumer must not compile SDL3 from source. Only the explicit SDK producer/developer path may use the separately checksum-pinned SDL source archive.

The Product Acceptance workflow is designed to produce one archive/checksum/manifest set for each of the five native targets × two profiles (ten bundles total), with artifact names keyed by explicit target and profile; uploaded workflow artifacts are retained for 30 days. They are CI artifacts, not GitHub Releases. A queued, cancelled or partial matrix is not acceptance evidence. The full ten-job run must pass on the exact PR head.

## Runtime dependency boundary

The current Backend package uses the Lua 5.4 C API supplied by the target build environment. The Lua shared runtime is not copied into the installed prefix by this distribution task. The Registry Manifest's `environment_contracts` records the Lua 5.4 contract, while the target ABI records the platform baseline. Hosted CI extraction smoke runs on runners where Lua 5.4 is installed.

Consequently, these bundles are not yet clean-machine installers. Before a product release, CDIN must either provide a supported OS-native dependency installation strategy or bundle the exact permitted runtime libraries, then verify dynamic dependency closure on clean supported machines. A successful `--check` on a configured CI runner is not evidence that a generic clean machine already has every runtime dependency.

## Release boundary

These archives are **development-build artifacts**, not stable releases, rolling `latest` updates or immutable SemVer application releases. CDIN currently has three distinct source/product channels:

- Every successful pushed CI run (including `main`) may publish a unique source-only `v0.0.0-dev.<run_number>` prerelease from that exact commit. This is contributor/source distribution, not an installable application.
- The fixed `latest` product prerelease is gated by a separate successful Product Acceptance workflow on `main`. A source build, headless smoke, or partial installed-product matrix is not sufficient to trigger it.
- A pushed SemVer tag is checked for reachability from `main`, then deliberately fails closed at the product-readiness gate. No versioned CDIN product Release is published until artifact-first component installation, full Product Acceptance, verified target/profile application archives and the exact immutable Registry Resolved Manifest are connected to Pipeline's compiled release publisher. `v0.0.0-dev.*` tags are excluded from this path.

`source-release.yml` is reserved for explicitly labelled source-only contributor distribution; it is not a versioned product publisher. The current SemVer workflow intentionally grants no write permission and fails at the readiness gate rather than publishing a source ZIP as an application. The source-snapshot and rolling publishers use their calling job's scoped Actions token for same-repository publication.

The product remains DEVELOPMENT until artifact-first component Releases, supported product launch/E2E, Unicode shaping and Persian/Arabic presentation, IME and PaneTree product gates, clean-machine dependency handling, and actual rolling/versioned product release acceptance have passed.

See [integration status](integration-status.md), [installation](../installation.md) and [CDIN #111](https://github.com/cdin-editor/cdin/issues/111).


## Beta release identity and promotion boundary

The next intended product candidate is `v0.3.0-beta.1`. Its CMake project base is `0.3.0`; the full version is explicitly passed as `CDIN_PRODUCT_VERSION=0.3.0-beta.1`. The packaged executable's `--version`, archive filename and distribution manifest must all agree. Product Acceptance must pass all ten target/profile jobs on the exact candidate commit, including the second full Offline `make install`, before those CI artifacts can be promoted.

The existing `v0.3.0-alpha.1` is a source-only archive with `installable_application: false`; it is not the installable Beta product. The reusable immutable artifact publisher is implemented in [Pipeline PR #43](https://github.com/m-mdy-m/pipeline/pull/43), with the CDIN manual caller in `.github/workflows/publish-beta.yml` pinned to commit `0a7ecbbb77421e541cf3820f6384c407c792f997` and tracked by [#161](https://github.com/cdin-editor/cdin/issues/161). Pipeline PR #43's Repository CI, reusable workflow dry-run, GitHub Release dry-run, CodeQL, dependency review, Scorecard and Actions security checks are green on its current head; the PR remains open pending merge. Do not invoke the caller before merge and a successful post-merge exact-head Product Acceptance run. Do not create the Beta tag or GitHub Release from a source snapshot, partial/queued matrix or unverified artifact set.


### Exact Beta artifact production and promotion

The release-branch PR matrix validates the candidate but is not the source of the published Beta bundles. After merge, manually run Product Acceptance on the exact accepted `main` commit with workflow-dispatch input `product_version=0.3.0-beta.1`. Require all ten target/profile jobs to complete and independently verify each archive, checksum sidecar, distribution manifest and embedded Registry Resolved Manifest.

Record the successful run ID, attempt and source SHA. Create the immutable `v0.3.0-beta.1` tag at that exact SHA; then use CDIN's `.github/workflows/publish-beta.yml` to invoke the reusable publisher from Pipeline PR #43 against that same workflow-dispatch run. The tag must not point at a different merge/squash commit, and the publisher must reject any source run or tag SHA mismatch. A regular push-to-`main` Product Acceptance uses the base version and is not the final Beta release artifact set.
