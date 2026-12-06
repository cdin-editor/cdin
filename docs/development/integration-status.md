# Current integration status — 2026-12-06 (Beta candidate PR #162; Runtime v1.1.0 published)

**Product state: DEVELOPMENT — NOT PRODUCT READY.** The previously merged artifact-first dependency graph on the older Runtime 1.0.0 main line passed its ten-way clean-install matrix. That historical result does not validate the current Runtime 1.1.0 Beta candidate, the new full offline reinstall, or the interactive editor. The Beta candidate remains unaccepted.


## Installable Beta candidate — `v0.3.0-beta.1`

**Current disposition: NOT READY TO PUBLISH.** The intended next release is `v0.3.0-beta.1`. The existing `v0.3.0-alpha.1` is a source-only architectural snapshot and remains immutable. CDIN `main` is still version `0.2.0` and Runtime 1.0.0; [PR #162](https://github.com/cdin-editor/cdin/pull/162) proposes the CMake base version `0.3.0`, full product SemVer `0.3.0-beta.1`, and immutable Runtime 1.1.0 Catalog pin.

| Gate | Exact current evidence | Status |
| --- | --- | --- |
| Runtime 1.1.0 | Published immutable [Release](https://github.com/cdin-editor/runtime/releases/tag/v1.1.0); exact tag commit `d000ede41f67af0d4cd01863ed84c3b467a2144e` | Published |
| Runtime Catalog/lock consumption | [CDIN PR #162](https://github.com/cdin-editor/cdin/pull/162): Runtime 1.1.0 metadata and digest are in the candidate Catalog/lock; direct CMake SemVer validation and cache-reset fixes are added | Implemented in open PR; exact-head acceptance pending |
| Product Acceptance | Latest complete matrix [run 47647201960](https://github.com/cdin-editor/cdin/actions/runs/47647201960) on an earlier PR head finished with 2 Linux/TUI successes and 8 cancellations; the subsequent zero-job workflow validation [run 47650043301](https://github.com/cdin-editor/cdin/actions/runs/47650043301) is not acceptance evidence | Not passed |
| Native CI | [PR run 47647201953](https://github.com/cdin-editor/cdin/actions/runs/47647201953): 3 jobs succeeded; remaining 8 were still queued at last retrieval | Not passed |
| SDL3 SDK | [PR run 47647201940](https://github.com/cdin-editor/cdin/actions/runs/47647201940): 3 target jobs succeeded; both macOS jobs were still queued; aggregate check skipped as designed | Not passed |
| Warm/offline, no-Go/no-Git, WSL | Tracked in [CDIN #158](https://github.com/cdin-editor/cdin/issues/158) | Open |
| Installable immutable Beta publisher | [Pipeline PR #43](https://github.com/m-mdy-m/pipeline/pull/43) implements the reusable verifier/publisher; CDIN [#161](https://github.com/cdin-editor/cdin/issues/161) adds `.github/workflows/publish-beta.yml` pinned to Pipeline commit `0a7ecbbb77421e541cf3820f6384c407c792f997` | Implemented in open PRs; Pipeline PR #43 exact-head Repository CI (30 jobs: 29 success, 1 skipped), reusable workflow dry-run and GitHub Release dry-run are green; merge remains required |

The zero-job workflow-validation defect was fixed by removing case-colliding lowercase aliases for the Offline proxy variables. The current Beta candidate also routes Windows matrix steps through the MSYS2 UCRT64 shell, while the initial version-selection step uses Bash before MSYS2 setup; Unix targets use Bash. Shell selection is expressed through the job-level `defaults.run` and each target's `matrix.shell`. The workflow's path filter now includes its own contract test. The Product Acceptance matrix still must be rerun and pass on one exact current PR head; the earlier 2/10 partial result and zero-job workflow-validation run do not qualify. Release candidates are validated on the PR to `main`; the full immutable Beta artifacts are built after merge by a manual `workflow_dispatch` on the exact accepted `main` SHA. The PR run is pre-merge only; final publishable artifacts must be created by a post-merge manual Product Acceptance run on the same `main` SHA with `product_version=0.3.0-beta.1`.

CDIN Beta publication remains blocked until:
- all ten Product Acceptance jobs pass on one exact PR head, including the second complete Offline `make install`;
- Native CI and all five SDL3 SDK checks pass on the same head;
- the extracted executable reports `cdin 0.3.0-beta.1` and `--check` succeeds outside the source checkout;
- warm/no-Go/no-Git/WSL and clean-machine prerequisites are documented and verified;
- Pipeline [PR #43](https://github.com/m-mdy-m/pipeline/pull/43) provides the reusable immutable artifact verifier/publisher; CDIN's `.github/workflows/publish-beta.yml` caller pins it to commit `0a7ecbbb77421e541cf3820f6384c407c792f997`. The reusable workflow validates checksums, archive contents, Registry Manifest, exact source run/attempt/SHA, and refuses tag/asset replacement. Do not use the caller until Pipeline PR #43 is merged and the post-merge manual `workflow_dispatch` on `main` has passed all ten jobs.

Do not create the `v0.3.0-beta.1` tag or Release from a source ZIP, partial matrix or queued run. Stable remains separately NO-GO under CDIN #111.

## Merged artifact-first consumer

CDIN PR [#149](https://github.com/cdin-editor/cdin/pull/149) merged to `main` at `62efb87caeeba4da09c2e821107915b78909c505`. Current `main` still consumes Runtime 1.0.0. Runtime [v1.1.0](https://github.com/cdin-editor/runtime/releases/tag/v1.1.0) is now published on exact tag commit `d000ede41f67af0d4cd01863ed84c3b467a2144e`; CDIN issue [#157](https://github.com/cdin-editor/cdin/issues/157) tracks the candidate branch that updates the static Catalog to the canonical `runtime-1.1.0.json` metadata asset (SHA-256 `6ea662b5986f8d05969e9b95bb1b285f7f60b1f5a6ccffd8c2677652df71d5b9`) and refreshes the pinned Catalog digest in `deps.lock`. That PR still requires exact-head CI and Product Acceptance.

The CDIN Catalog contains six immutable `entries` and is pinned by `tooling.cdin_catalog` in `deps.lock`. It intentionally does not copy Registry's bundle Catalog and does not use dynamic `release_sources` discovery. Normal `make install` acquires the Registry executable and component/SDK artifacts by immutable public Release URLs and exact digests; it does not clone component source repositories or build component sources. TUI does not acquire SDL3.

### Exact-head verification for PR #149

| Workflow | Run | Result |
|---|---|---|
| Native CI + ASan/UBSan/leak | [47574944523](https://github.com/cdin-editor/cdin/actions/runs/47574944523) | **11/11 passed** |
| Installed Product Acceptance | [47574944471](https://github.com/cdin-editor/cdin/actions/runs/47574944471) | **10/10 passed** (five targets × TUI/GUI-SDL) |
| SDL3 SDK build/consumer | [47574944494](https://github.com/cdin-editor/cdin/actions/runs/47574944494) | **5/5 passed** |

The successful Product Acceptance matrix is clean installed-product evidence for the immutable artifact graph and extracted package/link/runtime path. It is not evidence of full interactive feature completeness, cross-platform offline/warm-cache acceptance or CDIN Stable readiness.

## Current issue disposition

### Completed release-consumer work

- CDIN #124 — SDL3 SDK 3.4.16 publication, pinning and installed GUI-SDL consumption: **closed**.
- Runtime #16 — Runtime 1.0.0 module archive consumption in CDIN: **closed**.
- Runtime #31 — public owner-thread `view.split` implementation and immutable Runtime v1.1.0 publication: **closed**. The downstream product resize test remains CDIN #118.
- Backend #35 — Backend 1.2.2 canonical metadata/artifact consumption: **closed**.
- Frontend #40 — Frontend Core/TUI/GUI-SDL 1.2.2 publication and consumer composition: **closed**.
- CDIN PRs #150, #151 and #152 — Dependabot updates: **merged**.
- Registry #58 — its old development release-consumption milestone is superseded by stable Registry 1.0.1: **closed**.

### Open implementation / release gates

- **CDIN #111:** parent product gate remains open. The artifact-first dependency stack and live IME/negative PaneTree integration are merged and verified; remaining product gaps include supported interactive TUI/GUI-SDL behavior, GUI text shaping/font fallback/grapheme/BiDi (including Persian and Arabic), positive real-split resize, lifecycle/recovery, extension/process recovery, performance/soak, security, upgrade/rollback/uninstall and product distribution.
- **CDIN #118:** PR [#153](https://github.com/cdin-editor/cdin/pull/153) merged at `4ec52be9826e027effec02ab974037677625a749`; exact CI [47617454200](https://github.com/cdin-editor/cdin/actions/runs/47617454200) passed **11/11**, including Sanitizer and all Linux/macOS/Windows × TUI/GUI-SDL jobs. It covers basic ephemeral preedit, cancel, UTF-8 commit once, duplicate Backend rejection, stale splitter revision, unknown split and Observer denial. Runtime v1.1.0 now publishes the public `view.split` command, but CDIN main still pins Runtime 1.0.0; Issue [#157](https://github.com/cdin-editor/cdin/issues/157) tracks the exact immutable Catalog/Manifest pin candidate. After that pin is merged, CDIN must prove positive Driver resize of a real split and atomic result/layout/`ui.flush`, in addition to Observer denial and stale-revision rejection. Full IME lifecycle coverage remains incomplete: captured selection/focus validation, Escape/focus loss, view/document switch, stale document version, Driver revocation and detach/reconnect/shutdown still require live product tests.
- **Runtime #31:** closed after public split creation was released in immutable Runtime v1.1.0. Its downstream positive-resize proof remains tracked in CDIN #118.
- **CDIN #121:** Registry 1.0.1 executable/Catalog bootstrap is merged and consumed. PR [#155](https://github.com/cdin-editor/cdin/pull/155) is merged and its PR-head CI passed 11/11. Its post-merge Product Acceptance run [47631046945](https://github.com/cdin-editor/cdin/actions/runs/47631046945) completed as failure with zero jobs created; therefore the warm/offline jobs did not execute on main and are NOT VERIFIED. Full no-Go/no-Git and WSL-specific evidence also remains.
- **CDIN #122:** artifact-first install and Manifest replay pass the clean 10-way installed-product matrix. PR [#155](https://github.com/cdin-editor/cdin/pull/155) now adds a complete warm-cache/offline second `make install` across the full target/profile matrix; do not mark this gate complete until its exact-head 10 jobs pass.
- **Registry #71:** stable Registry v1.0.1 is published, but Registry's independent CLI contract, schema/conformance, transactional workspace/cancellation, cache concurrency/GC/offline, Manifest verification/replay and documentation acceptance remain open.
- **Runtime #32/#33:** VEX/modal keymap design and format-on-save extension lifecycle remain unimplemented design/feature work.
- **Frontend #15:** GUI-SDL production renderer/text shaping and other interactive presentation phases remain.

## Specification and ownership baseline

The current normative specification is **CDIN Spec 1.5.0** with accepted ADR-0022 (Registry ownership), ADR-0023 (IME composition), ADR-0024 (PaneTree splitter resize) and ADR-0028 (GitHub Release metadata discovery).

The ownership split remains:
- Kernel owns canonical document bytes, edits, versions, snapshots and undo/redo.
- Runtime owns Lua policy, commands, keymaps, semantic views and PaneTree.
- Backend owns sessions, Runtime hosting, OS services, Protocol authorization/dispatch and ordered publication.
- Frontend owns raw input, native UI presentation, pixel geometry and rendering.
- CDIN owns Product Definitions, composition, product-level integration tests, packaging and launch.
- Registry is a build-time delivery-plane tool; it is not linked into the editor or used at runtime.

## Stable release decision

**NO-GO for CDIN 1.0.0 Stable.** Runtime v1.1.0 is published and a Catalog/lock update is under implementation in CDIN issue #157; it has not yet been consumed by main or passed exact-head Product Acceptance. The warm/offline acceptance in PR #155 did not execute post-merge (run #47631046945 created zero jobs). Do not publish CDIN Stable until #111, #118, #121, #122, Registry #71 and Frontend #15 have their required evidence. The installable Beta candidate is tracked separately in CDIN issue [#156](https://github.com/cdin-editor/cdin/issues/156).

---

## Historical integration baseline — 2026-11-15 (before public bootstrap URLs)

**Historical record only.** The implementation and credential details in this dated section have been superseded by the November 16 correction above. Its original run IDs and API-bootstrap design are retained only to explain earlier failures.

### Exact active work and repository identities

| Area | Current identity | Status |
|---|---|---|
| Spec | Stable `v1.4.0`; ADR-0028 accepted; Spec main snapshot recorded above in the dependency matrix | Normative baseline remains independent from component package SemVer. |
| Kernel | Stable `v1.2.3`; tag commit `2fb09f52dc1a9963cf358ec54d584c520e174e67`; ABI `1.1.0`; logger C API `0.1.0` | Five immutable SDK targets published. |
| Runtime | Stable `v1.0.0`; tag commit `eb48a511ea6d5085db38e501784290d80cb03947` | Platform-neutral Lua module artifacts published; Runtime #16 remains open for downstream acceptance. |
| Backend | Stable `v1.2.2`; tag commit `41681388d8294efeb371b0d337b426a72c19aeae` | Five target-native package artifacts published; Backend #35 remains open for downstream acceptance. |
| Frontend | Stable `v1.2.2`; tag commit `728406c1e677d601c55b82b4fbf1a77eecfd8581` | Core/TUI/GUI-SDL packages published for supported targets; Frontend #15/#40 remain downstream acceptance work. |
| Registry | Stable `v1.0.0`; tag commit `c5b6900319cebe22f2d035a6c3b23a32f06a48b5`. Main at `34e91f26f81cc89489c97b36ad52051af4aca59a` contains merged PR #75 and #77. | Immutable `v1.0.0` binary has a Manifest schema-floor defect. The code fix is merged, but immutable `v1.0.1` tag/Release/assets have not been published. Registry #71 remains open. |
| SDL3 SDK | `3.4.16`, tag commit `d249122c51acbab7262a6cd1e675922fd043bac7` | Five immutable target SDK archives and checksums published; GUI-SDL only. |
| CDIN main | `dc9d6314a8424ef9b1247cbc50af1af11f4e8ba5`; project version `0.2.0` | No Stable `v1.0.0` tag or application release. |

### Existing PRs — continue here; do not fork parallel work

- CDIN [PR #149](https://github.com/cdin-editor/cdin/pull/149) remains open, non-draft, based on `main` at `dc9d6314a8424ef9b1247cbc50af1af11f4e8ba5`, exact current head `dd851c387787833b60597094204a0e240b1f0c26` (31 files). It carries the artifact-first lock/Product Definitions, developer-vs-consumer Registry pin separation, SDL3 SDK consumption, dynamic dependency validation, two unused-local review fixes, cross-repository API credential selection, token-selection tests, mandatory CI credential preflight, regression coverage for both workflow YAMLs, Product Acceptance's inclusion of the matrix guard, Pipeline registration, and refreshed installation/distribution/release-boundary documentation. CI checks its token immediately after checkout; Product Acceptance runs the same matrix guard in its bootstrap-contract test step. Both previously open review threads about unused locals have been replied to and resolved. The PR has not been merged. The latest full Product Acceptance attempt was cancelled; a new run is required after the read-only Actions secret is configured.
- Registry [PR #78](https://github.com/cdin-editor/registry/pull/78) is open and **Ready for review**, based on Registry main `34e91f26f81cc89489c97b36ad52051af4aca59a`, exact head `00e076dbb4dc19defd59ec1171ecd95de2c68de2`. It makes the cross-repository API credential contract explicit in Registry's normal resolve and Manifest-discovery paths, adds tests and documentation, and preserves the local-shell fallback. Its exact-head CI/Pipeline quality, Docs/YAML, Security and Workspace integrations on Linux, Windows and macOS all pass. No unresolved review threads or submitted reviews remain; the PR is not merged yet.

### Credential contract and observed CI blocker

GitHub Actions' automatic `GITHUB_TOKEN` is scoped to the workflow repository. The cross-repository readers must not assume that this token is suitable for the separate Kernel, Runtime, Backend, Frontend or Registry repositories.

- CDIN `scripts/deps.py` and `scripts/sdl3_artifact.py` read `CDIN_GITHUB_API_TOKEN`, then `GH_TOKEN`; they ignore the automatic Actions `GITHUB_TOKEN` in CI and retain a `GITHUB_TOKEN` fallback for local shells.
- CDIN's Registry bootstrap reads `REGISTRY_GITHUB_API_TOKEN`, then `CDIN_GITHUB_API_TOKEN`, then `GH_TOKEN`; it likewise ignores the automatic Actions token in CI and preserves the local-shell fallback.
- Registry CLI reads `REGISTRY_GITHUB_API_TOKEN`, then explicit `GH_TOKEN`; it ignores the automatic Actions `GITHUB_TOKEN` in CI and preserves the local-shell fallback. Both normal prepare/resolve and Manifest update discovery pass the selected credential into the API client.
- The workflows map Actions secret `CDIN_GITHUB_READ_TOKEN` into the dedicated `CDIN_GITHUB_API_TOKEN` and `REGISTRY_GITHUB_API_TOKEN` variables. Separately, each job exposes its own `github.token` as `GH_TOKEN` for same-repository GitHub CLI operations; job/workflow permissions keep that token read-only. Dependency readers prefer their dedicated cross-repository token and do not use the repo-scoped Actions token for component Release/tag discovery. The read secret is required for hosted CI, sanitizer and Product Acceptance; missing configuration fails at preflight.
- Recommended secret: fine-grained PAT or GitHub App installation token with **Contents: read only** for `cdin-editor/cdin`, `kernel`, `runtime`, `backend`, `frontend` and `registry`. No write permission is required. The connected GitHub integration cannot create repository Actions secrets; the secret must be configured by a repository administrator.

The Product Acceptance run `43649329733` proved that anonymous fallback is insufficient for the parallel matrix: Linux x86_64 GUI-SDL validated the Registry binary/Catalog and Product Definition, resolved the stable Backend/Frontend/Runtime packages, then failed in `prepare` with `GITHUB_RATE_LIMIT_EXHAUSTED` while resolving Kernel tag `v1.2.3`. The workflows were therefore restored to fail-fast preflight when the read token is absent. Local one-off anonymous API use remains possible but is not CI acceptance evidence.

### Latest exact-head workflow state

| Repository / PR | Workflow run | Latest observed state |
|---|---|---|
| CDIN #149 | [CI #43652127757](https://github.com/cdin-editor/cdin/actions/runs/43652127757) | Queued; 11 jobs, not yet verified. |
| CDIN #149 | [Product Acceptance #43652127753](https://github.com/cdin-editor/cdin/actions/runs/43652127753) | All ten installed-product jobs are queued on the current preflight/token-separation head; no pass recorded yet. |
| CDIN #149 | [SDL3 SDK #43652127717](https://github.com/cdin-editor/cdin/actions/runs/43652127717) | Five SDK target jobs queued; the immutable-release check skipped because the SDK Release already exists. |
| Registry #78 | [CI #43649479004](https://github.com/cdin-editor/registry/actions/runs/43649479004) | Passed: Catalog preflight and Pipeline quality. |
| Registry #78 | [Docs/YAML #43649478929](https://github.com/cdin-editor/registry/actions/runs/43649478929) | Passed: YAML lint and Markdown/workflow syntax. |
| Registry #78 | [Security #43649478998](https://github.com/cdin-editor/registry/actions/runs/43649478998) | Passed: secret scanning. |
| Registry #78 | [Workspace native platforms #43649478692](https://github.com/cdin-editor/registry/actions/runs/43649478692) | Linux and Windows passed; macOS remains queued. |

The CDIN run above demonstrates that a missing read token must be configured before the matrix can pass; the latest workflows fail fast with a clear message instead of spending runner time on anonymous rate-limited requests. Registry's duplicate test name and Go token-precedence regressions were also fixed on PR #78. Queued checks are not evidence of success.

### Installation and distribution documentation correction

The active documentation now distinguishes published packages from product acceptance: Kernel 1.2.3 (ABI 1.1.0/logger 0.1.0), Backend/Frontend 1.2.2, Runtime 1.0.0 and SDL3 SDK 3.4.16 are published; Registry's current immutable consumer binary remains v1.0.0 with its known Manifest schema-floor defect, and the corrected immutable v1.0.1 Release is still absent. The normal consumer pin has not been changed to an unpublished commit. The CMake/project version remains 0.2.0.

The installed-prefix archive is a development/CI artifact, not a clean-machine installer or versioned Release. Lua 5.4 remains an environment dependency rather than a bundled runtime. `.github/workflows/release.yml` still verifies main ancestry and deliberately fails closed at the product-readiness gate; do not publish a source ZIP as CDIN 1.0.0.

### Stable release gates — unchanged

1. Publish the immutable Registry `v1.0.1` tag/Release from the merged schema fix and authenticate-discovery fix, with the five target executables, same-tag Catalog, release descriptor and final checksums. Verify every asset against the release descriptor before changing the CDIN consumer pin.
2. Pass CDIN #121/#122/#124 from clean target-specific consumers: cold cache, warm cache, offline replay, no normal source fallback, secure extraction, Manifest provenance and relocated application launch.
3. Pass CDIN #118 live IME and PaneTree end-to-end acceptance against the exact immutable stack. Keep optional capabilities disabled until this passes.
4. Complete CDIN #111: supported interactive TUI/GUI-SDL behavior, production GUI text shaping/font fallback/grapheme/bidi including Persian/Arabic, lifecycle/recovery, extension isolation, performance/soak, security and install/upgrade/uninstall distribution evidence.
5. Only after all gates pass, bump the project/package version, prepare the final release notes/assets, tag `v1.0.0` and publish Stable.

**Release decision: NO-GO for CDIN 1.0.0 Stable.** Do not merge PR #149 merely because artifact publication or source-build jobs pass; do not close #111/#118/#121/#122/#124 from partial evidence.

---

## Current integration update — 2026-11-14 (artifact publication and consumer refresh)

**Authoritative product state: DEVELOPMENT — NOT PRODUCT READY.** This snapshot distinguishes published component/SDK artifacts, CDIN's currently merged main commit, and the in-flight consumer refresh. It supersedes the 2026-11-13 inventory below; older sections remain historical evidence and are not current state.

### Exact repository and release identities

| Area | Immutable identity / observed source | Current finding |
|---|---|---|
| Spec | Stable Release `v1.4.0` tag peels to `868ab19087c0ab4d44fb2b05990fbd6520b6c4fa`; current `main` source SHA `274f84f0ca08378db9c4a5cf6820065256f31d5a` | Registry Data Contract baseline 1.4.0 and ADR-0028 are accepted. The latest stable tag and the newer default-branch source must not be conflated. |
| Kernel | Stable `v1.2.3`, tag commit `2fb09f52dc1a9963cf358ec54d584c520e174e67` | Five target-native SDK archives are published. Kernel ABI 1.1.0 and logger C API 0.1.0 remain separate compatibility identities. |
| Runtime | Stable `v1.0.0`, tag commit `eb48a511ea6d5085db38e501784290d80cb03947` | Platform-neutral Lua module archives, checksums and canonical metadata Release Asset are published. Runtime #16 remains open for downstream clean-consumer verification. |
| Backend | Stable `v1.2.2`, tag commit `41681388d8294efeb371b0d337b426a72c19aeae` | Five target-native CMake packages and canonical `backend-1.2.2.json` metadata are published. Backend #35 remains open for downstream Manifest/install proof. |
| Frontend | Stable `v1.2.2`, tag commit `728406c1e677d601c55b82b4fbf1a77eecfd8581` | Core, TUI and GUI-SDL variants have five-target native package archives and canonical metadata. Frontend #40 remains open for clean-prefix consumption and product proof. |
| Registry | Stable Release `v1.0.0`, tag commit `c5b6900319cebe22f2d035a6c3b23a32f06a48b5`, Release ID `445222506`; PR #75 merge `e4e722f33990828c5d9e37e0c8a0e8d5028d06db`; PR #77 merge `34e91f26f81cc89489c97b36ad52051af4aca59a` | Five native executables, dynamic Catalog, descriptor and `SHA256SUMS` are published. PR #75 fixes the 1.1.0/1.2.0 Manifest feature-floor mismatch. PR #77 adds optional Bearer authentication for GitHub Release discovery with cross-host credential stripping; CI, Security, Docs/YAML, Code Quality and Linux/Windows/macOS Workspace integration passed. The immutable patch Release `v1.0.1` is not yet published; normal CDIN consumers must stay on the verified `v1.0.0` identity until that Release exists and its assets are verified. Registry #71 remains open for clean consumer/offline/replay acceptance. |
| SDL3 SDK | Prerelease tag `sdl3-sdk-v3.4.16`, tag commit `d249122c51acbab7262a6cd1e675922fd043bac7` | Five target archives and checksum sidecars are published. CDIN #124 is now a consumer-verification issue, not an unpublished-Release issue. |
| CDIN | Merged `main` after PR #148: `dc9d6314a8424ef9b1247cbc50af1af11f4e8ba5` | Project/CLI version remains 0.2.0. No `v1.0.0` Stable tag or product Release has been created. |

### CDIN consumer work in progress

- Registry `v1.0.0` consumer proof is still blocked because that immutable binary contains the pre-fix Manifest builder. Upstream [Registry PR #75](https://github.com/cdin-editor/registry/pull/75) is merged at `e4e722f33990828c5d9e37e0c8a0e8d5028d06db`. CDIN source-build metadata is also fixed: the source-built CLI embeds a valid locked SemVer and exact commit. The developer-only source pin now targets the merged patch commit as `1.0.1`; normal consumers remain pinned to the released `1.0.0` binary until a verifiable immutable `v1.0.1` Release is published. Then align both pins and rerun the full target/profile matrix.
- [PR #148](https://github.com/cdin-editor/cdin/pull/148) is merged at `dc9d6314a8424ef9b1247cbc50af1af11f4e8ba5`. It preserves the immutable SDL3 SDK tag when a missing Release must be rebuilt, and makes the live extension/TUI smoke helpers resolve Runtime from the configured CMake package root.
- [PR #149](https://github.com/cdin-editor/cdin/pull/149) is open on the artifact-first consumer branch, based on merged main commit `dc9d6314a8424ef9b1247cbc50af1af11f4e8ba5`. It now pins Registry stable `v1.0.0` and its dynamic Catalog to exact tag commit `c5b6900319cebe22f2d035a6c3b23a32f06a48b5`; selects Backend/Frontend 1.2.2 and Runtime 1.0.0; removes the Backend 1.2.1 hardcode while retaining artifact/target/layout/path validation; pins all five SDL3 SDK assets; declares the GUI-only external SDL3 contract; and sets both stable Product Definitions to reject component prereleases.
- Registry [PR #77](https://github.com/cdin-editor/registry/pull/77) is merged at `34e91f26f81cc89489c97b36ad52051af4aca59a`. It adds optional CLI token forwarding for both normal Catalog prepare and Manifest discovery/replay metadata verification, applies `Authorization: Bearer` only to `api.github.com`, strips it on cross-host redirects, and tests ordinary metadata/asset non-leakage plus header-injection rejection. It uses the job-scoped read-only token already exposed as `GITHUB_TOKEN` by CDIN CI/Product Acceptance.
- PR #149 refreshed its developer Registry pin to the merged authenticated patch commit `34e91f26f81cc89489c97b36ad52051af4aca59a` (version 1.0.1) while leaving the published consumer pin on v1.0.0. The previous CMake/CTest workspace failure is fixed by deriving and explicitly passing `CDIN_REGISTRY_WORKSPACE` from the active TUI/GUI-SDL profile. Before Registry PR #77 merged, CI [run 43636246077](https://github.com/cdin-editor/cdin/actions/runs/43636246077) passed both Linux ARM64 developer/source profiles (Manifest schema 1.2.0, Registry workspace E2E, CMake/CTest, CLI/lifecycle smoke, include boundaries, 68 bootstrap tests and distribution/release tests). The earlier Linux x86_64 GUI-SDL attempt failed from unauthenticated GitHub API rate limiting; the merged Registry auth fix now supplies the existing read-only GITHUB_TOKEN only to api.github.com. A new exact-head CDIN CI matrix is queued against merged Registry commit `34e91f26f81cc89489c97b36ad52051af4aca59a` in [run 43639737276](https://github.com/cdin-editor/cdin/actions/runs/43639737276); do not treat the earlier Linux ARM64 passes or any queued checks as a full exact-head matrix result. Product Acceptance [run 43639737323](https://github.com/cdin-editor/cdin/actions/runs/43639737323) has already confirmed the installed Linux x86_64 GUI-SDL consumer still fails at Registry `v1.0.0` Manifest schema validation (`1.1.0` versus required `1.2.0`). The upstream patch is merged, but Git ref inspection confirms that `refs/tags/v1.0.1` and its GitHub Release do not yet exist; the release workflow can only publish after that immutable tag is pushed.
- Product Acceptance [run 43635884144](https://github.com/cdin-editor/cdin/actions/runs/43635884144) still fails at `make install` on Linux because the consumer lock intentionally pins the only published Registry binary, `v1.0.0`; that immutable executable emits Manifest schema 1.1.0 and Spec correctly requires 1.2.0 for ADR-0028 provenance. The schema fix is merged to Registry main by PR #75, but `v1.0.1` has no Git tag/Release yet. After that tag is pushed and its release descriptor/digests are published, both Registry pins and tests must be updated, then all ten installed-product jobs must pass. Merge of PR #149 and any CDIN Stable release remain blocked until then.
- The Registry consumer pin remains the published immutable `v1.0.0` Release/Catalog pair; the explicit developer source pin is a separate lock section at merged patch commit `34e91f26f81cc89489c97b36ad52051af4aca59a` (version `1.0.1`) so developer CI can test the Manifest and authenticated API fixes before the Release is published. Normal consumer installation still uses only the verified binary; source builds remain explicit developer/CI-only behavior. The Catalog uses six `github-releases-v1` sources rather than duplicated component version entries.
- The GUI-SDL Product Definition declares `org.cdin.sdl3-sdk = 3.4.16`; the TUI Product Definition does not declare SDL3. The SDK lock contains the actual five archive sizes and GitHub API SHA-256 digests. TUI must never download or stage SDL3.

### Optional capabilities and UI limitations

Backend 1.2.2 and Runtime 1.0.0 contain the Protocol/Runtime handling for `ime-composition/1` and `pane-splitter-resize/1`. Frontend 1.2.2 also contains the GUI-SDL paths, but its published normal package build keeps both `CDIN_FRONTEND_GUI_SDL_ENABLE_IME_COMPOSITION` and `CDIN_FRONTEND_GUI_SDL_ENABLE_PANE_SPLITTER` disabled by default. The CDIN live product E2E in #118 has not passed, so these capabilities remain unadvertised. A component capability implementation or Spec vector is not product integration evidence.

The released GUI-SDL renderer still uses SDL diagnostic debug text and does not provide production shaping, font fallback, grapheme layout or bidi. Persian/Arabic editing is not a stable product claim. TUI and GUI-SDL remain experimental product paths; native compilation and a headless document smoke do not prove supported interactive launch/cleanup across all targets.

### Product gates — remain open

- **CDIN #111:** overarching product acceptance: supported TUI/GUI launch, real editing UX, GUI text shaping and Persian/Arabic/bidi, Windows console readiness, extension lifecycle, transport/process recovery, performance/soak, clean installation/upgrade/uninstall, package provenance/signing and complete product distribution.
- **CDIN #118:** live IME preedit/update/cancel/commit exactly-once and live PaneTree Driver/Observer/stale-revision/atomic-flush tests, against the exact immutable selected stack. Keep both optional capabilities disabled until this passes.
- **CDIN #121:** verify clean, offline-capable use of the pinned Registry executable/Catalog without Git or Go on every supported target.
- **CDIN #122:** verify cold-cache, warm-cache and offline artifact-first installation and replay across the five targets and both profiles; prove there is no normal source fallback and extracted products run outside the checkout.
- **CDIN #124:** consume the published SDK from clean prefixes on all five target ABIs; verify CMake configure/link and SDK integrity, and prove TUI never acquires SDL3.
- **Runtime #16, Backend #35, Frontend #40 and Registry #58:** close only after their published identities are consumed by exact CDIN Manifests and clean consumer tests.
- **Registry #71:** Registry stable 1.0.0 is published and the Manifest schema fix is merged. A new immutable patch Release is still required for consumers; clean-consumer, offline-cache, Manifest verification and exact replay remain open.

**Release decision:** CDIN remains DEVELOPMENT — NOT PRODUCT READY. Do not change the product version to 1.0.0, create tag `v1.0.0`, or publish a Stable application Release until #111 and all required target/profile, capability, distribution and recovery acceptance evidence is complete.

---

## Current integration update — 2026-11-13 (post-release audit, 17:15 UTC)

**Authoritative product state: DEVELOPMENT — NOT PRODUCT READY.** This checkpoint supersedes older inventory claims below. It distinguishes newly published component Releases from the versions still selected by CDIN's Product Definitions, Catalog and lock files.

### Current repository heads and published component identities

| Repository | Observed `main` SHA | Latest relevant immutable Release | Integration status |
|---|---|---|---|
| Spec | `274f84f0ca08378db9c4a5cf6820065256f31d5a` | Stable `v1.4.0` | ADR-0028 is accepted. Spec source contains later development work, but no stable `v1.5.0` Release is recorded. |
| Kernel | `2fb09f52dc1a9963cf358ec54d584c520e174e67` | [`v1.2.3`](https://github.com/cdin-editor/kernel/releases/tag/v1.2.3) | Five target-native user/install archives, five `cmake-prefix-v1` Registry archives, checksums and `kernel-1.2.3.json` are published. Package version 1.2.3 remains independent from Kernel C ABI 1.1.0 and logger 0.1.0. CDIN still pins 1.2.1 on main; [CDIN PR #143](https://github.com/cdin-editor/cdin/pull/143) updates the consumer pin and its Build-Info validator. |
| Runtime | `eb48a511ea6d5085db38e501784290d80cb03947` | [`v1.0.0`](https://github.com/cdin-editor/runtime/releases/tag/v1.0.0) | Stable source and platform-neutral Lua module TAR.GZ/ZIP packages, checksums and canonical `runtime-1.0.0.json` are published. Runtime #16 remains open until the exact artifact is staged and consumed by CDIN without a Runtime checkout. |
| Backend | `5d6371e8ca9ce1ee236d961181c259b3dfe72158` | [`v1.2.2`](https://github.com/cdin-editor/backend/releases/tag/v1.2.2) | Five target-native installable packages, descriptors/checksums and canonical `backend-1.2.2.json` are published. Backend #35 remains open for exact downstream Registry/CDIN consumer evidence. |
| Frontend | `b28b8e80b48483c04a33c64832bafcd9da062897` | [`v1.2.2`](https://github.com/cdin-editor/frontend/releases/tag/v1.2.2) | Core, TUI and GUI-SDL packages are published for the five configured targets, with 15 direct package archives and three canonical variant metadata assets. The `v1.2.2` tag resolves to `728406c1e677d601c55b82b4fbf1a77eecfd8581`; main subsequently added only the `ui-presentation/1` capability identifier in PR #59, without requesting/advertising it. Frontend #40 remains open pending exact Registry/CDIN artifact consumption. |
| Registry | `3285f861798f5bfc1479f50b2e920636b4214aae` | Only published executable Release remains `v0.1.0-dev` | The old release has incorrect target mappings and must not be consumed. Registry #53 (ADR-0028 discovery implementation) is closed, but #58 (publish the exact Catalog with the five executables and release descriptor) remains open. [Registry PR #63](https://github.com/cdin-editor/registry/pull/63) refreshes the static Catalog's immutable metadata identities and corrects the Frontend 1.2.2 digests/tag-resolved commit; it is not merged yet. |
| CDIN | `4dc81f84d4187b721b8a84a8fa018aad9ba7a201` | Source-only development Releases such as `v0.0.0-dev.996` | The composition-root/native target-profile matrix is green, but no fixed `latest` product Release or immutable SemVer application Release exists. PR #143 is open to pin Kernel SDK 1.2.3. |
| cdin-x | `bac35ff6ae25acad74875470a6feb24e7605cd0e` | `v0.2.0` | No new bundle identity is required for the current P0 package migration; live manager integration remains a product acceptance item. |

### What CDIN actually selects on main

The published component Releases above are **not yet the dependency set used by the product**. At this checkpoint:

- `deps.lock` still pins Kernel SDK 1.2.1 and logger 0.1.0. PR #143 updates the direct SDK pin to Kernel 1.2.3, preserving ABI 1.1.0/logger 0.1.0, and adapts the consumer validator to Kernel 1.2.3's actual `Target OS`, `Target architecture` and `Target ABI` Build-Info fields.
- The Registry consumer lock still refers to the unsafe `v0.1.0-dev` executable Release and has no verified descriptor size/digest. The normal consumer bootstrap therefore fails closed.
- The TUI and GUI-SDL Product Definitions still select Backend 1.2.1 and Frontend 1.0.2. Runtime selection is still the historical RC2 source candidate.
- The Catalog on Registry main remains the old static snapshot. PR #63 adds canonical Metadata Release Asset URIs and GitHub API SHA-256 values for Backend 1.2.2, Frontend 1.2.2 Core/TUI/GUI-SDL, Kernel 1.2.3 and Runtime 1.0.0. Do not treat those entries as published in the Registry main snapshot until PR #63 merges.
- No `[dependencies.sdl3_sdk]` pin exists in CDIN `deps.lock`. CDIN PR #126 (producer) and PR #141 (staging/path-safety correction) are merged and the five-target SDK builder/consumer checks have run, but no tag-backed SDL3 SDK Release exists. CDIN #124 remains open.

Do not change Product Definitions or the Registry consumer pin to use newly published component versions until the corrected Registry executable, same-tag Catalog/descriptor and required SDL3 SDK Release are immutable and their exact sizes/digests have been verified.

### Verified CDIN CI — useful, but not artifact-first proof

CDIN main CI [run 43440950985](https://github.com/cdin-editor/cdin/actions/runs/43440950985) passed all ten target/profile jobs (Linux x86_64/ARM64, macOS x86_64/ARM64 and Windows x86_64 UCRT64; each with TUI and GUI-SDL) plus ASan/UBSan/leak detection on exact main SHA `4dc81f84d4187b721b8a84a8fa018aad9ba7a201`. The run includes headless protocol/document smokes, extension CLI smoke, POSIX PTY TUI and Windows ConPTY TUI checks.

**This is native build/integration evidence, not a clean consumer artifact-first installation.** The matrix explicitly invokes Registry source-build/developer-component mode and GUI-SDL's SDL3 source-build mode. It does not prove that normal `make install` works without Git/Go or component source checkouts, nor that a published product installer can be downloaded and run outside the build tree.

### P0/product gates — still open

- **CDIN #121 — pinned Registry executable:** blocked on a corrected five-target Registry executable Release plus the exact same-tag Catalog snapshot, descriptor and final checksum inventory; clean bootstrap must not require Git/Go.
- **CDIN #124 — SDL3 SDK consumer:** blocked on the immutable five-target SDK Release, lock pin, digest/path validation and clean-prefix CMake/link tests; TUI must not acquire SDL3.
- **CDIN #122 — artifact-first product installation:** blocked on Registry #121, Runtime #16, Backend #35, Frontend #40, SDL3 #124, Product Definition/lock synchronization, cold/warm/offline install and exact Manifest replay.
- **CDIN #118 — IME and PaneTree:** component implementations and contracts exist, but exact compatible immutable releases have not been selected by CDIN and the live product path has not passed TUI/GUI-SDL native matrices and sanitizers. Keep both optional capabilities unadvertised until it does.
- **CDIN #111 — product release gate:** interactive editing UX, actual GUI-SDL launch/render/input, Windows Console TUI acceptance, Unicode shaping and Persian/Arabic bidi, plugin lifecycle, transport/process recovery, performance/soak baselines, clean install/upgrade/uninstall and real application distribution remain incomplete.
- **Runtime #16, Backend #35, Frontend #40 and Registry #58** remain open until their published immutable package/metadata identities are consumed and verified by the downstream product.

### Product release channels

The latest CDIN source-only development Release is not an application distribution. The rolling fixed `latest` prerelease remains dormant because the dedicated Product Acceptance workflow is absent; the versioned SemVer product workflow correctly refuses publication before that gate exists. No product `latest` or immutable SemVer application Release is claimed.

**Do not close any P0 issue from component Release publication or a green component CI alone.** The product remains DEVELOPMENT — NOT PRODUCT READY.

---

## Current integration update — 2026-11-13 (verified component Release inventory)

**Authoritative product status: DEVELOPMENT — NOT PRODUCT READY.** This checkpoint supersedes the older release-inventory claims below. It distinguishes published GitHub Releases from the versions actually selected by CDIN's current Catalog/Product Definitions/lock. A newer published package is not selected automatically, and a published Metadata asset is not accepted until every URI and digest resolves to the exact asset bytes.

### Current repository heads and release inventory

| Repository | Observed `main` SHA | Latest relevant published identity | Current finding |
|---|---|---|---|
| Spec | `274f84f0ca08378db9c4a5cf6820065256f31d5a` | Stable Release `v1.4.0`; main source/status reports `1.5.0` | ADR-0028 is accepted in main and Registry Data Contract is `1.4.0`. A `v1.5.0` GitHub Release was not found; do not describe the main-source version label as a published tag. |
| Kernel | `2fb09f52dc1a9963cf358ec54d584c520e174e67` | [`v1.2.3`](https://github.com/cdin-editor/kernel/releases/tag/v1.2.3) | Published 2026-11-13 with five target-native CMake-prefix packages, checksums and `kernel-1.2.3.json`. CDIN still pins Kernel 1.2.1 in `deps.lock`. |
| Runtime | `5f37d733b42ad363abd8c26669157ae1bcc55186` | No `v1.0.0-rc.3` Release | RC3 publisher preparation is on main, but the tag/Release and canonical `runtime-1.0.0-rc.3.json` asset are absent. Runtime #16 remains open. |
| Backend | `41681388d8294efeb371b0d337b426a72c19aeae` | [`v1.2.2`](https://github.com/cdin-editor/backend/releases/tag/v1.2.2) | Published 2026-11-13 with five target-native package archives, descriptors/checksums and canonical `backend-1.2.2.json`. CDIN's static Catalog still selects Backend 1.2.1. Backend #35 remains open for downstream release/consumer acceptance. |
| Frontend | `c0e85af949fb9e48314b9007a820563b584b7c5e` | [`v1.2.0`](https://github.com/cdin-editor/frontend/releases/tag/v1.2.0) | Release has three canonical Metadata JSON files but only five target-level aggregate archives; the 15 direct Core/TUI/GUI-SDL package archive basenames referenced by Metadata are absent. Do not use this Release identity for artifact-first Catalog consumption. [Frontend PR #54](https://github.com/cdin-editor/frontend/pull/54) corrects future publishing; the immutable v1.2.0 Release is not rewritten. Frontend #40 remains open. |
| Registry | `5a232b218215d3b9960602e4ffd56e7b20f0607b` | No `v0.2.0-dev.2` Release | The dev.2 publisher and same-tag Catalog/descriptor generation are prepared and the release workflow is pinned. No matching tag/Release or five-target executable/Catalog/descriptor inventory exists. Registry #58 and CDIN #121 remain open. Historical dev.1 is incomplete and must not be rewritten or consumed. |
| CDIN | `8885923b1026ea39c0bfe31834e0fefb153f7fd3` | PR #141 is merged; exact-head CI run [43413582987](https://github.com/cdin-editor/cdin/actions/runs/43413582987), CodeQL and C/C++ analysis passed. | PRs #131, #133, #138, #139, #140 and #141 are merged. The normal Registry and SDL3 consumers still fail closed until their real Releases are published and pinned. Product Acceptance workflow is absent; SemVer product release remains gated. |
| cdin-x | `bac35ff6ae25acad74875470a6feb24e7605cd0e` | Existing bundle release `v0.2.0` | No new cdin-x Release was needed for this P0 checkpoint. |
| Pipeline | `0c2c89c7c64575c6b0f66c78925bdf5638abc5e9` | Immutable workflow/helper revision used by release publishers | Keep the called release workflow ref and `pipeline-ref` equal. Frontend main currently regressed to an older pin; PR #54 restores the common immutable revision. |

### What CDIN actually selects today

The published releases above are **not** the current product dependency set. The current `deps.lock` and Registry static Catalog still select:

- Kernel 1.2.1 (five target asset hashes/sizes in `deps.lock`) and logger 0.1.0.
- Backend 1.2.1 (Registry native `cmake-prefix-v1` artifact).
- Runtime 1.0.0-rc.2 as a source unit.
- Frontend TUI 1.0.2 and GUI-SDL 1.0.2 as source units.
- Registry consumer pin `v0.1.0-dev`, whose target mapping is invalid and whose descriptor digest/size are absent; normal bootstrap fails closed. Registry development source is pinned separately to dev.2.
- SDL3 3.4.16 source archive for explicit development builds; the new five-target `[dependencies.sdl3_sdk]` pin is intentionally absent because no SDK Release exists.

Do not update Product Definitions/Manifest merely because Kernel 1.2.3 and Backend 1.2.2 have appeared. Frontend v1.2.0 is not an admissible candidate until PR #54 publishes a new immutable identity with 15 direct package assets whose basename, size and SHA-256 match the generated Metadata. Runtime, Registry and SDL3 must first publish their own exact tag-bound packages.

### P0/product gates — still open

- CDIN #111: overarching interactive editor, recovery, performance, install/upgrade/uninstall and Product Acceptance gate.
- CDIN #118: live IME and PaneTree end-to-end tests against the exact immutable component stack.
- CDIN #121: verified Registry executable, same-tag Catalog and descriptor Release plus clean/no-Go bootstrap.
- CDIN #122: complete artifact-first install and Manifest replay for TUI/GUI-SDL on all supported targets.
- CDIN #124: published five-target SDL3 SDK and clean-prefix GUI-SDL consumption.
- Runtime #16, Backend #35, Frontend #40 and Registry #58: release-publisher/consumer acceptance remains open.

### Product release channels

CDIN PR #139 separates source-only development snapshots, rolling product `latest`, and immutable SemVer releases. The rolling product channel remains dormant because `.github/workflows/product-acceptance.yml` is not present. The current `release.yml` intentionally refuses SemVer product publication until Product Acceptance exists. A source-only `v0.0.0-dev.*` Release is not an application distribution. No product `latest` or immutable SemVer application Release is claimed.

### Current CI / review checkpoint

- CDIN PR #141 is merged at `8885923b1026ea39c0bfe31834e0fefb153f7fd3`. Its exact-head run [43413582987](https://github.com/cdin-editor/cdin/actions/runs/43413582987) passed all 11 native target/profile and sanitizer jobs; CodeQL and C/C++ analysis also passed. It fixes the SDL3 SemVer pin, macOS temporary-directory alias handling and untrusted destination-path confinement. No SDL3 SDK Release is claimed or created by this fix.
- Frontend PR #54 fixes the v1.2.0 asset-layout defect and restores the immutable Pipeline pin. Its five-target native and quality CI must pass before a new package tag is cut.
- No P0 issue is closed by this checkpoint. Keep IME and PaneTree capability negotiation disabled until #118 passes against the exact selected immutable stack.

Spec anchors: [ADR-0028 publisher contract, lines 19–24](https://github.com/cdin-editor/spec/blob/main/docs/adr/ADR-0028-github-release-metadata-discovery.md#L19-L24); [ADR-0025 immutable artifact delivery, lines 15–21](https://github.com/cdin-editor/spec/blob/main/docs/adr/ADR-0025-immutable-target-artifact-delivery.md#L15-L21).

---

## Current integration update — 2026-11-12 (after Pipeline rolling-release merge)

**Authoritative product status: DEVELOPMENT — not PRODUCT READY.** The native target/profile CI matrix is complete, and the reusable rolling-release infrastructure is merged, but the complete package startup/cleanup and interactive product acceptance gates remain incomplete. No rolling latest or new immutable product/component/SDK Release has been published by this work.

### Current main heads and merged work

| Repository | Current main SHA | Evidence |
|---|---|---|
| Spec | 274f84f0ca08378db9c4a5cf6820065256f31d5a | Spec v1.4.0, ADR-0028 and Registry Data Contract 1.4.0 remain authoritative. |
| Kernel | 36ad2f0e30ef962d230b3f2ddc85065e8a513bbd | Reuse the previously published Kernel SDK 1.2.1/logger 0.1.0 identities. |
| Runtime | e7655862fc6d15fa8546e2bc6d6c792ce742903c | RC3 package preparation is merged; immutable v1.0.0-rc.3 Release assets remain absent. Runtime #16 remains open. |
| Backend | 1b07e4ebf1bbb1870167327b03ff18891490d1d7 | Backend 1.2.2 preparation is merged; immutable v1.2.2 Release assets remain absent. Backend #35 remains open. |
| Frontend | 6eba87329d988b61dafbfa8dd63cf9687315836e | PR #50 is merged; Core/TUI/GUI-SDL metadata is staged under the release-build tree so Pipeline includes all three canonical Metadata assets. Frontend #40 remains open pending its 15 immutable packages and consumer verification. |
| Registry | 9c5a2960c77985a3fb7c7a535635c3f1b6093baa | Registry 0.2.0-dev.2 publisher preparation is merged; its immutable tag/Release and descriptor/Catalog inventory remain absent. Registry #58 remains open. |
| CDIN | bb49dc9939477d892cfd3d9d6d9c2c6c2d889998 | PR #138 merged the five-target × two-profile matrix. Exact tested head cfeac2dfe890d8ebe721e2e38fe39c4db3473548; run 43246685141, attempt 2 passed all ten jobs and ASan/UBSan/leak detection. |
| Pipeline | 0f8c5a460932030b95d6f04b089eaf968df8c064 | PR #33 merged shared root-asset assembly/checksum handling. PR #34 merged the generic rolling prerelease workflow, commit-qualified inventory preparation, remote digest verification, retry-safe uploads and guarded tag promotion. |
| cdin-x | bac35ff6ae25acad74875470a6feb24e7605cd0e | No cdin-x release change was required by this update. |

### Relevant PRs and release workflow state

- CDIN #138 is merged: Linux x86_64/ARM64, macOS x86_64/ARM64 and Windows x86_64 UCRT64, for both TUI and GUI-SDL. Jobs validate actual runner architecture/ABI and upload target/profile-qualified archives.
- Frontend #50 is merged: fixes canonical Core/TUI/GUI-SDL metadata placement so the release assembler includes all three documents.
- Pipeline #33 is merged: shared root-level assets are now included beside target artifacts and enter the common checksum inventory.
- Pipeline #34 is merged: rolling-release.yml provides a separate rolling channel with serialized promotion, exact source workflow/commit identity, ten-pair inventory validation, commit-qualified immutable names, remote digest/size checks, draft retry by Release ID, and cleanup only after publication verification.
- CDIN #139 remains open: every successful CI push (including main) receives a unique source-only development tag/release tied to that exact run SHA. The fixed latest product channel is separate and listens only for a successful Product Acceptance run on main; ordinary build/CLI-smoke CI cannot publish a product. The dedicated Product Acceptance workflow does not yet exist, so the rolling job remains intentionally dormant. Versioned SemVer tags are handled separately by release.yml, which rejects tags whose commits are not reachable from main.
- All three CDIN release channels are wired to the same immutable Pipeline helper commit 0f8c5a460932030b95d6f04b089eaf968df8c064: source-only development releases for every successful CI push, a Product Acceptance-gated rolling latest prerelease, and SemVer tag-backed source releases after main-ancestry verification. Pipeline PR #35 made the rolling publisher's release token optional and CDIN now uses the job-scoped GITHUB_TOKEN with explicit `contents: write` and, for rolling artifact retrieval, `actions: read`. No manually configured CDIN_RELEASE_TOKEN is required for the normal same-repository path; Pipeline retains an optional token override for repositories with stricter organization policies. The earlier credential-validation failures below are historical and predate this change.

### Remaining product gates — do not close yet

- CDIN #111: the ten-job native matrix is closed as a CI coverage gap only. Windows Console TUI startup/input/resize/restore, GUI-SDL launch/render/input and cleanup, extension lifecycle, disconnect/reconnect and process-failure recovery, longer soak/performance baselines, clean-machine install/upgrade/uninstall, signing and immutable product releases remain incomplete.
- CDIN #118: live IME composition and PaneTree splitter resize through Frontend → Protocol → Backend → Runtime → Kernel remain unproven with the exact selected component stack. Keep OPEN.
- CDIN #121: Registry executable/Catalog/descriptor 0.2.0-dev.2 immutable Release is absent. Keep OPEN.
- CDIN #122: Runtime RC3, Backend 1.2.2, Frontend 1.1.1 and Registry dev.2 artifacts are not all published; five-target SDL3 SDK assets and clean-cache/warm-cache/offline installs across all five targets and both profiles are not proven. Keep OPEN.
- CDIN #124: producer CI is not equivalent to consuming a published immutable SDL3 SDK. Keep OPEN.
- Runtime #16, Backend #35, Frontend #40 and Registry #58: package/release metadata preparation exists, but immutable Release assets, metadata digest checks and CDIN artifact-first consumption remain outstanding. Keep each OPEN.

**Status rule:** the ten-target/profile CI result is real native build/integration evidence. It is not proof of a runnable downloaded GUI-SDL/Windows TUI package, full interactive editor acceptance, or artifact-first installation. No P0 issue is marked complete by this update.

---
## Current integration update — 2026-11-12 (post-merge release audit)

**Authoritative product status: DEVELOPMENT.** CDIN `main` is `442f8c47aa13dad3b7d53c86775c44aecf2acaa4`; Registry `main` is `9c5a2960c77985a3fb7c7a535635c3f1b6093baa`. CDIN PRs #131–#134 and Registry PR #60 are merged. Exact PR-head matrices and review/quality checks passed for #134 and #60; the post-merge CDIN and Registry workflows are still queued/in progress and are not counted as passing evidence. The merges advance Registry bootstrap, immutable-release recovery safety, installed-prefix development packaging and the SDL3 publisher permission contract. They do not publish the missing immutable component/SDK Releases or complete live editor acceptance. CDIN #111, #118, #121, #122 and #124 remain open.

### Current repository heads and immutable release state

| Owner | Current `main` head | Current release state relevant to CDIN |
|---|---|---|
| Spec | `274f84f0ca08378db9c4a5cf6820065256f31d5a` | Latest stable remains Spec `v1.4.0`; ADR-0028 and Registry Data Contract 1.4.0 are the applicable discovery contracts. |
| Kernel | `36ad2f0e30ef962d230b3f2ddc85065e8a513bbd` | Reuse the already-published Kernel 1.2.1 SDK selected by CDIN and logger 0.1.0. Kernel 1.2.2 is also published; no new Kernel/logger packaging work is part of this migration. |
| Runtime | `e7655862fc6d15fa8546e2bc6d6c792ce742903c` | Main prepares Runtime `1.0.0-rc.3` and canonical `runtime-1.0.0-rc.3.json` metadata. No RC3 tag/Release exists. RC2 module TAR.GZ/ZIP remain immutable, but the legacy `runtime-1.0.0-rc.2.release.json` name is non-canonical and the Registry RC2 entry has no artifact descriptor. Runtime [#16](https://github.com/cdin-editor/runtime/issues/16) remains open. |
| Backend | `1b07e4ebf1bbb1870167327b03ff18891490d1d7` | Main prepares Backend `1.2.2` and canonical `backend-1.2.2.json` generation after five native package targets. Published 1.2.1 has five native archives and sidecars but no canonical `backend-1.2.1.json`; do not rewrite it. No 1.2.2 tag/Release exists. Backend [#35](https://github.com/cdin-editor/backend/issues/35) remains open. |
| Frontend | `688c981c31b4f891982b7a468470be6e2811a5b4` | Main prepares Frontend `1.1.1`: Core, TUI and GUI-SDL for five native targets (15 archives) plus three canonical ADR-0028 metadata assets. Published 1.1.0 remains source-only. No 1.1.1 tag/Release exists. Frontend [#40](https://github.com/cdin-editor/frontend/issues/40) remains open. |
| Registry | `9c5a2960c77985a3fb7c7a535635c3f1b6093baa` | Immutable `v0.2.0-dev.1` remains at `fea1f631d951d12c5315db82e8a9551779f67905` and has no Release; its historical tag run [42843776467](https://github.com/cdin-editor/registry/actions/runs/42843776467) cancelled `darwin-amd64`, and that workflow predates the ADR-0028 Catalog asset hook. Registry PR [#60](https://github.com/cdin-editor/registry/pull/60) merged at `9c5a2960c77985a3fb7c7a535635c3f1b6093baa` (exact head `0e93157d78be1ccfa8d26789e8c4ca06b5673fd6`), preparing package version `0.2.0-dev.2` without moving/reusing dev.1. Its exact-head CI, immutable Catalog preflight, docs/YAML, secret scan and Pipeline quality checks passed; post-merge docs/YAML [43212750220](https://github.com/cdin-editor/registry/actions/runs/43212750220), security scan [43212749952](https://github.com/cdin-editor/registry/actions/runs/43212749952) and Code Quality [43212749486](https://github.com/cdin-editor/registry/actions/runs/43212749486) passed, while CI [43212749930](https://github.com/cdin-editor/registry/actions/runs/43212749930) remains in progress. No dev.2 tag or Release exists. Registry [#58](https://github.com/cdin-editor/registry/issues/58) remains open. |
| CDIN | `442f8c47aa13dad3b7d53c86775c44aecf2acaa4` | PRs #131–#134 are merged. PR #134's exact head passed all six TUI/GUI-SDL OS/profile jobs, ASan/UBSan/leak detection, all five SDL3 SDK producer targets, CodeQL and Code Quality. Post-merge CI [43212733800](https://github.com/cdin-editor/cdin/actions/runs/43212733800) remains in progress; push Code Quality [43212732384](https://github.com/cdin-editor/cdin/actions/runs/43212732384) and Pipeline quality [43212732177](https://github.com/cdin-editor/cdin/actions/runs/43212732177) passed. PR [#137](https://github.com/cdin-editor/cdin/pull/137) is a narrow follow-up to align the developer-only Registry source pin with dev.2; the normal consumer pin remains fail-closed. No new component or SDL3 SDK Release has been published. |
| cdin-x | `bac35ff6ae25acad74875470a6feb24e7605cd0e` | Published bundle release remains `v0.2.0`; no new dependency release is required by the current P0 migration. |

### Merged CDIN work and exact verification

- **PR [#131](https://github.com/cdin-editor/cdin/pull/131)** — merged at `084cac7f04c9ff22ae47ba5f219c672af6a73b6f`. Final PR head `3664cfd2e9e71b7501dd0476f7d90f1e07e86623` passed native CI [43159800729](https://github.com/cdin-editor/cdin/actions/runs/43159800729), SDL3 SDK producer matrix [43159800733](https://github.com/cdin-editor/cdin/actions/runs/43159800733), Code Quality [43159795983](https://github.com/cdin-editor/cdin/actions/runs/43159795983) and Pipeline quality [43159795278](https://github.com/cdin-editor/cdin/actions/runs/43159795278). Post-merge CI [43161216852](https://github.com/cdin-editor/cdin/actions/runs/43161216852) passed all six native profile/OS jobs and ASan/UBSan/leak detection. The bootstrap verifies Registry tag/descriptor/Catalog/asset identities, executable architecture and exact-pin offline cache; it stages Backend/Runtime/Frontend package forms and keeps TUI SDL-free. It remains fail-closed while required immutable Releases are absent.
- **PR [#132](https://github.com/cdin-editor/cdin/pull/132)** — merged at `5817bc8652490ac3d677fd44187ae1078692f03b`. The legacy `v0.3.0-alpha.1` recovery resolves the annotated tag to immutable commit `e4c5fb26659f9a00cf11163ae132ebe40e7e0157`, creates a Release only when absent and refuses to delete, replace, retag or rewrite an existing Release. The tag still has no GitHub Release. Release workflow run [43162367947](https://github.com/cdin-editor/cdin/actions/runs/43162367947) and the latest post-merge push attempt [43212767513](https://github.com/cdin-editor/cdin/actions/runs/43212767513) both failed at credential validation before publication because `CDIN_RELEASE_TOKEN` is not configured. The exact historical log requested a repository secret backed by a fine-grained token with **Contents: Read and write** and **Workflows: Read and write**. That blocker is superseded by the later job-scoped GITHUB_TOKEN implementation; the historical attempt itself still created no tag or Release.
- **PR [#133](https://github.com/cdin-editor/cdin/pull/133)** — merged at `4ab73f8dbcea619ce2e0f6fa050d7afbd23ff348`. Exact PR head `50b2e075f668b3834466d7e8dc8204420f110d38` passed all six Linux/macOS/Windows TUI/GUI-SDL jobs, ASan/UBSan/leak detection and extracted-archive smoke in [CI run 43205140132](https://github.com/cdin-editor/cdin/actions/runs/43205140132); CodeQL, Code Quality [43205131652](https://github.com/cdin-editor/cdin/actions/runs/43205131652) and Pipeline quality [43205131118](https://github.com/cdin-editor/cdin/actions/runs/43205131118) passed. Six installed-prefix bundles were uploaded as CI artifacts: Linux TUI (759,909 bytes), Linux GUI-SDL (3,949,591), macOS TUI (646,309), macOS GUI-SDL (3,502,392), Windows TUI (687,963) and Windows GUI-SDL (4,779,131). These are CI artifacts, not public GitHub Releases or clean-machine installers. I downloaded and inspected the Linux TUI and GUI-SDL artifacts: their outer ZIPs contain the package TAR.GZ, SHA-256 sidecar and machine-readable manifest; each TAR digest matches both the sidecar and manifest. The Linux TUI TAR is 763,158 bytes (`153416d51419120599035ceaa0591894a0010e5e6d1c9db85ae2bc7a2c498203`) and contains no SDL3 paths; the Linux GUI-SDL TAR is 3,968,467 bytes (`0793452b3f4dc466060eaf8f2be4585bfd87b3ed3ef6fda05239fdc2766af1a4`) and contains SDL3 headers, static library and CMake/pkg-config metadata. Both manifests bind source commit `50b2e075f668b3834466d7e8dc8204420f110d38`, Linux x86_64, the profile and run `43205140132`. However, the current `BUILD-INFO.json` still selects Backend 1.2.1 as an artifact while Frontend 1.0.2 and Runtime RC2 are source-delivered; the Registry CLI identity is `0.2.0-dev.1`, and its Catalog metadata URI is a runner-local `file://` path, not a durable immutable Catalog URL. These development bundles must not be promoted or reused as release provenance. The extracted smoke verifies `cdin --version` and `cdin --check`; it does not prove interactive TUI/window startup or stable product readiness. Lua 5.4 remains an external host dependency.
- **PR [#134](https://github.com/cdin-editor/cdin/pull/134)** — merged at `442f8c47aa13dad3b7d53c86775c44aecf2acaa4` from exact head `45fa2ca85519aea9ee68f766c100037fab87de26`. The SDL3 tag-publisher job now grants `actions: read` for its own `gh run download` plus `contents: write` for Release publication. The exact-head CI [43210101165](https://github.com/cdin-editor/cdin/actions/runs/43210101165) passed all six native TUI/GUI-SDL product jobs and ASan/UBSan/leak detection; SDL3 producer [43210101188](https://github.com/cdin-editor/cdin/actions/runs/43210101188) passed Linux x86_64/ARM64, macOS x86_64/ARM64 and Windows x86_64. CodeQL [43210091970](https://github.com/cdin-editor/cdin/actions/runs/43210091970) and Code Quality [43210091955](https://github.com/cdin-editor/cdin/actions/runs/43210091955) passed on the exact commit. The tag-only publish job was skipped on the PR event as expected; no SDK tag or Release was created.

### Current pull requests

- **CDIN [#137](https://github.com/cdin-editor/cdin/pull/137)** — open, exact head `3f7d5266d527df2c8249ce54f8d362fce8a4209a`. It updates only the developer-only Registry source pin to the merged Registry `0.2.0-dev.2` commit/version and guards that identity in tests; the normal consumer pin and absent release descriptor digest remain unchanged. Exact-head CI is queued; the SDL3 producer matrix and Code Quality are in progress.
- The previous documentation PR [#135](https://github.com/cdin-editor/cdin/pull/135) was closed as superseded because its base predated CDIN #134 and Registry #60; this refreshed snapshot is based on current CDIN `main`.

### Immutable release candidates — prepared, not published

| Owner | Intended next identity | Required real Release contents |
|---|---|---|
| Runtime | `v1.0.0-rc.3` | Platform-neutral Lua module TAR.GZ/ZIP, checksums and canonical `runtime-1.0.0-rc.3.json` from the exact tag commit; extracted Lua 5.4 consumer test. |
| Backend | `v1.2.2` | Five target-native CMake-prefix packages, per-package descriptors/checksums and canonical `backend-1.2.2.json` in the same Release. |
| Frontend | `v1.1.1` | Fifteen Core/TUI/GUI-SDL target/variant archives, descriptors/checksums and three canonical variant metadata assets. |
| Registry | `v0.2.0-dev.2` | Five correctly mapped native executables, exact same-tag Catalog snapshot, `registry-release-0.2.0-dev.2.json` descriptor and final checksums. The existing dev.1 tag remains immutable and has no Release. |
| SDL3 SDK | `sdl3-sdk-v3.4.16` | Five target SDK archives and SHA-256 sidecars; clean extracted CMake consumer. |

Candidate refs checked on 2026-11-12: Runtime `v1.0.0-rc.3`, Backend `v1.2.2`, Frontend `v1.1.1`, Registry `v0.2.0-dev.2`, CDIN `latest` and SDL3 `sdl3-sdk-v3.4.16` are absent. Registry `v0.2.0-dev.1` and CDIN `v0.3.0-alpha.1` tags exist but neither has a GitHub Release. CDIN's latest existing versioned prerelease remains the older `v0.2.1-beta.10`; it is not the requested rolling `latest` channel.

No candidate tag above is created by this update. Existing historical tags/releases remain immutable. CDIN's current Kernel/logger package identities are reused; no new Kernel or logger packaging work is introduced.

### Product integration blockers and issue disposition

- **CDIN #121 — Registry bootstrap:** the consumer implementation is merged, but Registry `0.2.0-dev.2` and its executable/Catalog/descriptor Release do not exist. The immutable dev.1 tag's old workflow did not publish and lacks the current metadata hook. Do not use invalid `v0.1.0-dev` assets. Keep #121 open until exact release bytes are downloaded, target-verified and reused offline on all supported targets without Git or Go.
- **CDIN #122 — artifact-first install:** consumer code is present, but Runtime RC3, Backend 1.2.2 and Frontend 1.1.1 have not been published; Registry dev.2 and the SDL3 SDK Release are also absent. Normal `make install` resolves with artifact-only delivery and fails closed on the current source-delivered Runtime RC2/Frontend 1.0.2 entries; it does not silently build those components. The contributor-only `stack-dev`/`stack-gui-dev` paths retain explicit source builds. The current Catalog's Backend 1.2.1 artifact is not enough to make the product install complete. Clean-cache, warm-cache and offline package installation across Linux x86_64/ARM64, macOS x86_64/ARM64 and Windows UCRT64 x86_64 are not yet proven. Keep #122 open.
- **CDIN #124 — SDL3 SDK:** five-target producer builds/consumer tests passed on PR #134's exact head, and the publisher now has both `actions: read` and `contents: write`. Its publish job was skipped because the event was a pull request, not a tag. Until the immutable SDK Release is present and the extracted CMake consumer is verified from that Release, GUI-SDL artifact installation remains fail-closed; TUI must never request SDL3. Keep #124 open.
- **Runtime #16, Backend #35, Frontend #40 and Registry #58:** publisher implementations and candidate versions are prepared in the owning repositories, but the exact candidate Releases and target assets have not been published. Registry #58's release preparation is now merged at `9c5a2960c77985a3fb7c7a535635c3f1b6093baa`; its dev.2 tag/Release and same-tag Catalog/descriptor assets are still absent. Keep each issue open until its own immutable Release inventory and package-consumer evidence pass.
- **CDIN #118 — IME/PaneTree:** no compatible immutable Runtime/Backend/Frontend set has been published and pinned. Keep IME composition and PaneTree splitter capabilities absent/unadvertised until exact compatible Release Metadata is selected and live Driver/Observer IME and splitter E2E passes on TUI and GUI-SDL across native platforms with sanitizer coverage.
- **CDIN #111 — product integration:** PR #133 provides real installed-prefix development bundles, but they are not public installers. Supported interactive launch/FE-019 readiness and shutdown, complete editing behavior, Unicode shaping/bidi including Persian/Arabic, IME, PaneTree, plugin permission/failure lifecycle, process/session recovery, representative performance/soak budgets, clean-machine dependency closure, install/upgrade/uninstall and the rolling `latest` plus immutable SemVer product release workflows remain open. Keep #111 open.

**No P0 issue checkbox is marked complete and no P0 issue is closed by these merges.** A merged publisher, passing component CI or a development CI artifact is not a substitute for the exact immutable release, selected Manifest identity and product acceptance evidence.

---

## Previous integration update — 2026-11-11 (superseded)



**Authoritative product status: DEVELOPMENT.** This section supersedes earlier 2026-11-11 snapshots. It records the state after the Runtime, Backend, Frontend and SDL3 publisher-preparation changes merged to their default branches. Publisher implementation and green component CI are not equivalent to a published immutable release, an artifact-first product install, or a usable application distribution.

### Current repository heads and release state

| Owner | Current `main` head | Immutable release state relevant to CDIN |
|---|---|---|
| Spec | `274f84f0ca08378db9c4a5cf6820065256f31d5a` | Latest stable tag remains Spec `v1.4.0`; current `main` contains subsequent Data Contract 1.4.0 clarification for withdrawn-release history and provenance-gated Resolution Report 1.2.0. |
| Kernel | `36ad2f0e30ef962d230b3f2ddc85065e8a513bbd` | Kernel `v1.2.2` remains published with Linux x86_64/ARM64, macOS x86_64/ARM64 and Windows x86_64 packages. Kernel PR [#6](https://github.com/cdin-editor/kernel/pull/6) is merged and adds the flat `cmake-prefix-v1` package + immutable Registry metadata publisher for future tags; it does not rewrite historical Releases, and no new Registry metadata Release has been published yet. |
| Runtime | `e7655862fc6d15fa8546e2bc6d6c792ce742903c` | Runtime PR [#25](https://github.com/cdin-editor/runtime/pull/25) merged RC3 preparation and canonical ADR-0028 publisher changes. No `v1.0.0-rc.3` tag/Release exists; RC2 is immutable and its old metadata asset name is non-canonical. Runtime [#16](https://github.com/cdin-editor/runtime/issues/16) remains open. |
| Backend | `1b07e4ebf1bbb1870167327b03ff18891490d1d7` | Backend PR [#38](https://github.com/cdin-editor/backend/pull/38) merged 1.2.2 release preparation, external consumer/version checks and ADR-0028 metadata generation. Published `v1.2.1` predates canonical metadata publication; no `v1.2.2` Release/metadata asset exists. Backend [#35](https://github.com/cdin-editor/backend/issues/35) remains open. Backend [#25](https://github.com/cdin-editor/backend/issues/25) is closed as completed based on its earlier package evidence; that does not complete #35. |
| Frontend | `688c981c31b4f891982b7a468470be6e2811a5b4` | Frontend PR [#49](https://github.com/cdin-editor/frontend/pull/49) merged Core/TUI/GUI-SDL variant release preparation for 1.1.1. Published `v1.1.0` remains a source-only release; no 1.1.1 target/variant packages or three canonical metadata assets exist. Frontend [#40](https://github.com/cdin-editor/frontend/issues/40) remains open/reopened. |
| Registry | `ff317e458a57dd9d8b8a2be8f7439ba860c99f10` | Generic ADR-0028 discovery is implemented and Registry [#53](https://github.com/cdin-editor/registry/issues/53) is closed. The only published executable Release is still `v0.1.0-dev`; Linux AMD64/ARM64 and macOS AMD64/ARM64 assets have duplicate digests and cannot be trusted as target-specific executables. Main identifies `0.2.0-dev.1`, but no matching Release exists. Registry [#58](https://github.com/cdin-editor/registry/issues/58) remains open for the five-target executable + same-commit Catalog/descriptor Release. |
| CDIN | `ea95b548f885a00d77bdc63bda13b6ae462924e5` | CDIN PR [#129](https://github.com/cdin-editor/cdin/pull/129) merged SDL3 SDK target ABI, static-link, license and real linked-version consumer verification. The five-target SDK matrix passed on its PR head; `sdl3-sdk-v3.4.16` tag/Release and SDK assets remain absent. CDIN [#124](https://github.com/cdin-editor/cdin/issues/124) remains open. |
| cdin-x | `bac35ff6ae25acad74875470a6feb24e7605cd0e` | `0.3.0` breaking-change documentation is on main; the published bundle release remains `v0.2.0`. |

### Product integration blockers

- **Registry executable (#121):** CDIN `deps.lock` still pins the old Registry source revision `cdcf86ed6a8788bf20fa0bcd821bb91242ba09a4`. `scripts/registry.py` clones Registry, requires Git and Go, runs `go test ./...` and builds the executable locally. It has no verified immutable Registry CLI/Catalog release pin. Do not replace this with the broken `v0.1.0-dev` assets or point at an unpublished `0.2.0-dev.1`.
- **Artifact-first components (#122):** `scripts/build_stack.py` still builds Kernel/Backend/Frontend from collected source and builds the CDIN composition root. The normal `make install` graph is therefore not yet a consumer artifact-first install. Runtime, Backend and Frontend canonical release metadata assets and artifacts must be published and consumed before product pins can move.
- **SDL3 SDK (#124):** the SDK producer is hardened and its five target-native build/consumer matrix passed on the PR head, but there are no published SDK Release assets. The current GUI developer build still downloads and builds the SDL source archive. TUI remains SDL-free.
- **Live IME/PaneTree (#118):** Product Definitions still pin Backend 1.2.0 and Frontend 1.0.2, and no RC3 Runtime or compatible immutable component set has been published. Keep IME composition and PaneTree splitter capabilities disabled/unadvertised until exact release metadata is pinned and live Driver/Observer E2E passes.
- **Product distribution (#111):** CDIN Releases are still the older `0.2.1-beta.*` series. There is no fixed `latest` rolling prerelease with verified runnable TUI and GUI-SDL product packages, nor a new immutable SemVer product release. Existing source snapshots are not application distributions.
- **User-facing editor readiness (#111):** the E2E documentation still records experimental TUI and GUI-SDL smokes, not supported release-ready interfaces. Full Unicode shaping, bidi and Persian/Arabic editing; complete multi-pane rendering; live extension permission/failure isolation; reconnect/process recovery; representative performance/soak baselines; and clean-machine install/upgrade/uninstall remain open.

### Current work in progress

- CDIN PR [#130](https://github.com/cdin-editor/cdin/pull/130) replaces the developer SDL3 source path's unrestricted `tarfile.extractall()` with the existing bounded extractor and adds traversal regression tests. It is a source-archive security fix, not completion of the prebuilt SDK consumer or #124.
- CDIN PR [#128](https://github.com/cdin-editor/cdin/pull/128) updates this status record; its status must remain synchronized with the merged release-preparation work and current CI evidence.

**Do not close #111, #118, #121, #122 or #124 on the basis of merged publisher code or a successful component CI run.** Each issue requires its own exact release, integration and acceptance evidence.

---

## Current integration update — 2026-11-10

**Authoritative current state:** the Composition Root foundation is on `main`; the component/asset merges below expand that foundation but do not complete the product/release epic.

- Composition Root PR #110 merged at `e2ea9f74bf247a1b1104cded53255ac4a34551a0`.
- Backend UI-presentation/1 validation PR [Backend #33](https://github.com/cdin-editor/backend/pull/33) merged at `785aedc1fc7d649e1e702bbaa700142683b5d1e6`. Its exact-head Linux/macOS/Windows protocol CI, Runtime integration, native stress (ASan/UBSan/TSan), quality and docs checks passed.
- Frontend byte-anchored line-window PR [Frontend #46](https://github.com/cdin-editor/frontend/pull/46) merged at `abcd1b087718b9c9fc866d38121c31222a7bc4f7`. This is a narrow transport/model capability, not completion of Frontend #15.
- CDIN SDL3 SDK producer PR [#126](https://github.com/cdin-editor/cdin/pull/126) merged at `f12f1fca4ca1d4fb5060a802549596085e3172d2`. On exact tested head `0e1a074311e0489662e6a2896d0c5aef6c459372`, all five target-native SDK builds and clean CMake consumer links passed; CDIN's seven CI jobs, seven pre-release product jobs, CodeQL and Pipeline quality passed. The main-branch push CI is separately running; the PR evidence is complete.
- SDL3 SDK release is **not yet published**. The publisher expects tag `sdl3-sdk-v3.4.16`; CDIN #124 remains open and `scripts/build_stack.py::install_sdl3` still downloads/extracts/builds the SDL source tarball.
- The artifact-first migration #122 remains **OPEN**. Registry #121 is blocked by the existing `v0.1.0-dev` executable assets having incorrect ARM mappings. Runtime #16 needs an immutable source/package identity decision because RC2 metadata pins an older source revision than current Runtime main; the pinned RC2 source also predates `package-modules.py` and `test-module-package.py`, so its original tag workflow cannot produce the new module artifact without an explicit external build-recipe change. Backend #25 needs its 1.2.1 binary assets/metadata; Frontend #40 still publishes source-only release archives instead of Core/TUI/GUI-SDL target packages.
- Do not advertise `ime-composition/1` or `pane-splitter-resize/1` on the currently pinned product candidates. CDIN #118 records the mismatch between Registry-selected immutable component source revisions and current component mainlines. New immutable Backend/Frontend/Runtime candidates and Product/Catalog pins must precede live product E2E.
- Product integration epic [#111](https://github.com/cdin-editor/cdin/issues/111) remains OPEN. The current issue body begins with the updated status correction; historical candidate sections are kept for traceability, not as current branch state.

The earlier verification sections below describe the 2026-11-08 Registry-integrated source-build candidate and remain historical evidence for that exact package/source set. They must not be interpreted as evidence that the artifact-first migration, IME/PaneTree product capability gates, or release packaging are complete.

---

## Current integration verification — 2026-11-08

**Status: VERIFIED INTEGRATION CANDIDATE.** CDIN Composition Root [PR #110](https://github.com/cdin-editor/cdin/pull/110) was merged to `main` at `e2ea9f74bf247a1b1104cded53255ac4a34551a0`. The exact tested source head was `a937947ce2a2ec06e6eed549672a585b10e2c3fb`; [CI run 42447891569](https://github.com/cdin-editor/cdin/actions/runs/42447891569) completed successfully.

### Immutable dependency set

The pinned Registry Catalog is `2a611eca830c0f235dacab04a1d006a8fd46e586`. It retains previous metadata identities and adds the immutable Frontend 1.0.1 TUI/GUI-SDL and Runtime RC2 entries.

| Component | Resolved package | Relevant contract |
| --- | --- | --- |
| Kernel | `1.2.1` | Kernel ABI `1.1.0` |
| Backend | `1.2.0` | Runtime Host API `1.0.0`; Frontend Protocol `1.0.0` |
| Runtime | `1.0.0-rc.2` | Provides `org.cdin.runtime-extension-contract@1.0.0` |
| Frontend TUI | `1.0.1` | Requires Frontend Protocol `1.0.0` |
| Frontend GUI-SDL | `1.0.1` | Requires Frontend Protocol `1.0.0` |

Backend's existing Runtime dependency range selects RC2. `allow_prerelease: true`
remains deliberate and transitional; do not switch to stable-only until a
stable Runtime package is published. Previously published Frontend 1.0.0 and
Runtime RC1 metadata, digests and source pins remain unchanged.

### Exact-head verification

All seven required jobs in [run 42447891569](https://github.com/cdin-editor/cdin/actions/runs/42447891569) passed:

- Linux, macOS and Windows TUI product profiles.
- Linux, macOS and Windows GUI-SDL + TUI fallback profiles.
- Full-stack AddressSanitizer, UndefinedBehaviorSanitizer and leak-detection job.

In each of the six native profile/OS jobs, the Registry CLI ran its Go suite,
Catalog/Product Definition schema validation, resolve, prepare, Manifest
replay, Manifest verification and workspace E2E. The resolver selected the
five exact package versions in the table above; older Frontend 1.0.0
candidates were rejected by the explicit 1.0.1 constraints. Runtime startup
logged `version=1.0.0-rc.2`, matching the Resolved Manifest, on Linux,
macOS and Windows in both profiles.

The native tests also passed the GUI-SDL live-session smoke, document
text/paste, undo/redo, atomic save, close/open and exact-byte persistence,
filesystem failure/recovery, byte-preservation fixtures, multi-session
Driver/Observer promotion, detach/reattach, abrupt peer loss with queued UI
work, same-session reconnect, lease reacquisition and exact Backend-owned
document content recovery. Compiler-resolved include checks found no private
component source/build headers. Full-stack ASan/UBSan/leak detection passed.

### Measured, but not release-grade, performance evidence

The CI benchmark runs ten iterations of the named `cdin --check`
headless-composition-root smoke and records p50/p95/p99 wall time plus sampled
peak RSS. It is not per-keystroke/input-to-visible or save latency, is not a
representative editing workload, and is not a soak or release baseline.
Allocator peak, operation-level budgets, repeatable editing workload and
documented soak/leak acceptance remain open in issue #111. Raw benchmark and
source-snapshot artifacts were attached to the native workflow.

### Remaining product/release gates

The CI success validates the integrated composition slice; it does not make
CDIN a stable editor release. Issue [#111](https://github.com/cdin-editor/cdin/issues/111)
remains open for FE-019 lost-wakeup/readiness and Windows CTRL-event stress,
supported non-experimental launch, live plugin capability/permission and
failure-lifecycle tests, Backend/Runtime process failure recovery, soak and
operation-level performance baselines, clean-machine application installers,
signed release artifacts and component Catalog publication automation.

The JavaScript/TypeScript CodeQL analyzer still reports no source on this
repository. C/C++, Python, Actions and the top-level CodeQL check pass; the
post-merge Default Setup language-selection adjustment is tracked in
[CDIN #113](https://github.com/cdin-editor/cdin/issues/113) and requires
repository Settings access. No fake JS/TS source or legacy website has been
reintroduced.

Cross-repository status: Runtime #7, Backend #19, Spec #16 and Spec #23 are
closed. Frontend #24 has its 1.0.1 package identity, immutable metadata,
Catalog entries and full CDIN matrix verified; its formal tag/release decision
remains open. Frontend #15 and Spec #14, #20, #21 and #25 remain open as
presentation, IME, splitter-resize and byte-anchor contract gates.

---

## Registry integration update — 2026-11-07
## Cross-repository version synchronization — 2026-11-08

The Registry Catalog snapshot pinned by this candidate is
`2a611eca830c0f235dacab04a1d006a8fd46e586`. It preserves the previous
immutable entries and adds:

- Backend `1.2.0` (existing)
- Kernel `1.2.1` (existing)
- Runtime `1.0.0-rc.2` with the provider contract
  `org.cdin.runtime-extension-contract@1.0.0`
- Frontend TUI `1.0.1`
- Frontend GUI-SDL `1.0.1`

The exact Frontend and Runtime metadata URI/digest pairs are stored in the
Catalog at that pinned commit. The Product Definitions select Frontend
`1.0.1`; Backend `1.2.0` resolves Runtime RC2 through its declared
dependency range. The Resolved Manifest remains authoritative for every
selected package and source revision. This sync PR deliberately does not
change Backend or Kernel package identities.

The exact current-head Linux/macOS/Windows TUI/GUI-SDL product matrix and
full-stack ASan/UBSan/leak job must pass before this cross-repository update
is accepted. A prior successful run against Frontend 1.0.0 / Runtime RC1 is
historical evidence only. Runtime prerelease selection remains enabled until
a stable Runtime release exists; it must not be disabled merely because RC2
is now selected.


The Composition Root implementation is merged to `main` in [PR #110](https://github.com/cdin-editor/cdin/pull/110) and uses the Registry-based component selection and source handoff described by [Registry integration](registry.md) and [Spec ROOT-010](https://github.com/cdin-editor/spec/blob/main/docs/components/cdin.md#L31-L31).

- Kernel, Runtime, Backend and Frontend own immutable release metadata in their component repositories. Frontend TUI and GUI-SDL are separately declared variants.
- CDIN contains only the TUI and GUI-SDL Product Definitions. The versioned Catalog Index now lives in the pinned Registry checkout at `catalogs/cdin-components/catalog-index.json`; the CDIN repository no longer stores component metadata URIs, repository URLs or a Catalog Index.
- The GUI-SDL product resolves both the TUI base adapter and GUI-SDL adapter, matching the current executable composition.
- Registry is pinned as a host build tool, runs its Go tests, validates the product/catalog documents, resolves and prepares sources, verifies and replays the Manifest. It is not a runtime dependency.
- Component versions and source revisions are read from the Resolved Manifest; component entries have been removed from `deps.lock`.
- The native CI matrix now includes TUI and GUI-SDL product profiles on Linux, macOS and Windows. The sanitizer job uses the GUI-SDL superset profile, exercising TUI, GUI-SDL and headless paths together.

**Status: VERIFIED INTEGRATION CANDIDATE.** The Registry pin and package selectors passed the exact-head six-job native matrix and full-stack ASan/UBSan/leak verification in [run 42447891569](https://github.com/cdin-editor/cdin/actions/runs/42447891569). The Runtime prerelease allowance remains transitional. A separate Catalog publisher/release publication workflow remains outstanding.

## Current verification update — 2026-11-07

PR #110 was merged to `main` on 2026-11-08 at `e2ea9f74bf247a1b1104cded53255ac4a34551a0`; its exact tested head was `a937947ce2a2ec06e6eed549672a585b10e2c3fb`.

- Frontend PR #19 is merged at `1373715c23eb965445caa926de3a99d9c0246f81`; Registry selects this immutable source through the Frontend Release Metadata referenced by its Catalog Index rather than a component entry in CDIN's `deps.lock`.
- Runtime sandbox capability-denial unit coverage is in Runtime commit `e2f19e279e3194a6615ce213331639fde4f42e87`; Runtime CI run [42315040626](https://github.com/cdin-editor/runtime/actions/runs/42315040626) passed Linux, Windows, macOS, Pipeline quality and docs/workflow validation.
- CDIN's trusted extension CLI and PTY/ConPTY fixtures were corrected after the prior run exposed invalid Python triple-quoted Lua source. Current CLI/PTY/ConPTY fixtures now use one line-continuation backslash; the accidental duplicate ConPTY source block and stale capability sentinel were removed.
- The multi-session smoke now verifies exact Backend-owned document bytes survive abrupt peer loss and a new Protocol client reconnecting to the same Backend session (commit `6eb58fd`). This test is not accepted until the current matrix passes.
- Current native + ASan/UBSan/leak matrix: [CDIN run 42447891569](https://github.com/cdin-editor/cdin/actions/runs/42447891569) passed all six profile/OS jobs and the full-stack sanitizer job on the exact tested head.
- Frontend SDL renderer device-loss recovery is verified in Frontend CI [42315157831](https://github.com/cdin-editor/frontend/actions/runs/42315157831); the broader GUI-SDL and IME release work remains open in [Frontend Issue #15](https://github.com/cdin-editor/frontend/issues/15).

The interactive TUI launch remains experimental/fail-closed. Do not mark FE-019, Windows ConPTY, plugin lifecycle/capability integration, document reconnect recovery, or product release gates complete until current CDIN test evidence is inspected.


# Integration status and release gates

This document reports capabilities exercised by the CDIN Composition Root, not merely features exposed by a component. A green component build does not prove that the complete editor is usable.

The product epic and acceptance criteria are tracked in [issue #111](https://github.com/cdin-editor/cdin/issues/111). The current integration candidate is developed on `feature/complete-composition-root-rewrite` through [PR #110](https://github.com/cdin-editor/cdin/pull/110), which remains Draft. The current branch includes the merged Frontend ConPTY correction and the immutable dependency pin recorded below.

## Current verification update — 2026-11-07

### Frontend ConPTY correction

- Frontend [PR #19](https://github.com/cdin-editor/frontend/pull/19) merged at `1373715c23eb965445caa926de3a99d9c0246f81`.
- Frontend CI [run 42312049293](https://github.com/cdin-editor/frontend/actions/runs/42312049293) passed all five jobs: Linux native TUI, macOS native TUI, Windows native TUI, SDL3 production adapter/installed consumer, and Pipeline quality.
- CDIN `deps.lock` pins that exact merge commit. The pin update is [commit ab9d854](https://github.com/cdin-editor/cdin/commit/ab9d85455c78200e2cccd7df50e5f65bbf70b6c9).
- CDIN full-stack + sanitizer verification for that exact pin is [run 42312594183](https://github.com/cdin-editor/cdin/actions/runs/42312594183). At the time of this document update, its Linux, macOS, Windows and ASan/UBSan/leak-detection jobs are still running. The Windows `cdin_tui_live_conpty_smoke` must pass before the cross-repository ConPTY gate is checked off.

### Current verified boundary

- The previous CDIN candidate passed the headless editing/persistence workflow, POSIX PTY, multiple Frontend Driver/Observer roles, detach/reattach lease reacquisition, byte-preservation fixtures, filesystem failure recovery, compiler-resolved include graph, reproducible source snapshot and Linux ASan/UBSan/leak detection in [run 42182694691](https://github.com/cdin-editor/cdin/actions/runs/42182694691).
- GUI-SDL live-session text input and exact-byte save smoke passed on Linux/macOS/Windows in [run 42310020078](https://github.com/cdin-editor/cdin/actions/runs/42310020078). That run used the prior Frontend pin and is not a substitute for the new run above. GUI-SDL remains experimental; complete PaneTree rendering, IME, shaping/bidi/Persian, device-loss recovery and full session recovery are still open.
- The previous CDIN ConPTY failure was isolated to the readiness wait using a different handle from the terminal adapter's `CONIN## Current integration verification — 2026-11-08

**Status: VERIFIED INTEGRATION CANDIDATE.** CDIN Composition Root [PR #110](https://github.com/cdin-editor/cdin/pull/110) was merged to `main` at `e2ea9f74bf247a1b1104cded53255ac4a34551a0`. The exact tested source head was `a937947ce2a2ec06e6eed549672a585b10e2c3fb`; [CI run 42447891569](https://github.com/cdin-editor/cdin/actions/runs/42447891569) completed successfully.

### Immutable dependency set

The pinned Registry Catalog is `2a611eca830c0f235dacab04a1d006a8fd46e586`. It retains previous metadata identities and adds the immutable Frontend 1.0.1 TUI/GUI-SDL and Runtime RC2 entries.

| Component | Resolved package | Relevant contract |
| --- | --- | --- |
| Kernel | `1.2.1` | Kernel ABI `1.1.0` |
| Backend | `1.2.0` | Runtime Host API `1.0.0`; Frontend Protocol `1.0.0` |
| Runtime | `1.0.0-rc.2` | Provides `org.cdin.runtime-extension-contract@1.0.0` |
| Frontend TUI | `1.0.1` | Requires Frontend Protocol `1.0.0` |
| Frontend GUI-SDL | `1.0.1` | Requires Frontend Protocol `1.0.0` |

Backend's existing Runtime dependency range selects RC2. `allow_prerelease: true`
remains deliberate and transitional; do not switch to stable-only until a
stable Runtime package is published. Previously published Frontend 1.0.0 and
Runtime RC1 metadata, digests and source pins remain unchanged.

### Exact-head verification

All seven required jobs in [run 42447891569](https://github.com/cdin-editor/cdin/actions/runs/42447891569) passed:

- Linux, macOS and Windows TUI product profiles.
- Linux, macOS and Windows GUI-SDL + TUI fallback profiles.
- Full-stack AddressSanitizer, UndefinedBehaviorSanitizer and leak-detection job.

In each of the six native profile/OS jobs, the Registry CLI ran its Go suite,
Catalog/Product Definition schema validation, resolve, prepare, Manifest
replay, Manifest verification and workspace E2E. The resolver selected the
five exact package versions in the table above; older Frontend 1.0.0
candidates were rejected by the explicit 1.0.1 constraints. Runtime startup
logged `version=1.0.0-rc.2`, matching the Resolved Manifest, on Linux,
macOS and Windows in both profiles.

The native tests also passed the GUI-SDL live-session smoke, document
text/paste, undo/redo, atomic save, close/open and exact-byte persistence,
filesystem failure/recovery, byte-preservation fixtures, multi-session
Driver/Observer promotion, detach/reattach, abrupt peer loss with queued UI
work, same-session reconnect, lease reacquisition and exact Backend-owned
document content recovery. Compiler-resolved include checks found no private
component source/build headers. Full-stack ASan/UBSan/leak detection passed.

### Measured, but not release-grade, performance evidence

The CI benchmark runs ten iterations of the named `cdin --check`
headless-composition-root smoke and records p50/p95/p99 wall time plus sampled
peak RSS. It is not per-keystroke/input-to-visible or save latency, is not a
representative editing workload, and is not a soak or release baseline.
Allocator peak, operation-level budgets, repeatable editing workload and
documented soak/leak acceptance remain open in issue #111. Raw benchmark and
source-snapshot artifacts were attached to the native workflow.

### Remaining product/release gates

The CI success validates the integrated composition slice; it does not make
CDIN a stable editor release. Issue [#111](https://github.com/cdin-editor/cdin/issues/111)
remains open for FE-019 lost-wakeup/readiness and Windows CTRL-event stress,
supported non-experimental launch, live plugin capability/permission and
failure-lifecycle tests, Backend/Runtime process failure recovery, soak and
operation-level performance baselines, clean-machine application installers,
signed release artifacts and component Catalog publication automation.

The JavaScript/TypeScript CodeQL analyzer still reports no source on this
repository. C/C++, Python, Actions and the top-level CodeQL check pass; the
post-merge Default Setup language-selection adjustment is tracked in
[CDIN #113](https://github.com/cdin-editor/cdin/issues/113) and requires
repository Settings access. No fake JS/TS source or legacy website has been
reintroduced.

Cross-repository status: Runtime #7, Backend #19, Spec #16 and Spec #23 are
closed. Frontend #24 has its 1.0.1 package identity, immutable metadata,
Catalog entries and full CDIN matrix verified; its formal tag/release decision
remains open. Frontend #15 and Spec #14, #20, #21 and #25 remain open as
presentation, IME, splitter-resize and byte-anchor contract gates.

---

## Registry integration update — 2026-11-07
## Cross-repository version synchronization — 2026-11-08

The Registry Catalog snapshot pinned by this candidate is
`2a611eca830c0f235dacab04a1d006a8fd46e586`. It preserves the previous
immutable entries and adds:

- Backend `1.2.0` (existing)
- Kernel `1.2.1` (existing)
- Runtime `1.0.0-rc.2` with the provider contract
  `org.cdin.runtime-extension-contract@1.0.0`
- Frontend TUI `1.0.1`
- Frontend GUI-SDL `1.0.1`

The exact Frontend and Runtime metadata URI/digest pairs are stored in the
Catalog at that pinned commit. The Product Definitions select Frontend
`1.0.1`; Backend `1.2.0` resolves Runtime RC2 through its declared
dependency range. The Resolved Manifest remains authoritative for every
selected package and source revision. This sync PR deliberately does not
change Backend or Kernel package identities.

The exact current-head Linux/macOS/Windows TUI/GUI-SDL product matrix and
full-stack ASan/UBSan/leak job must pass before this cross-repository update
is accepted. A prior successful run against Frontend 1.0.0 / Runtime RC1 is
historical evidence only. Runtime prerelease selection remains enabled until
a stable Runtime release exists; it must not be disabled merely because RC2
is now selected.


The Composition Root implementation is merged to `main` in [PR #110](https://github.com/cdin-editor/cdin/pull/110) and uses the Registry-based component selection and source handoff described by [Registry integration](registry.md) and [Spec ROOT-010](https://github.com/cdin-editor/spec/blob/main/docs/components/cdin.md#L31-L31).

- Kernel, Runtime, Backend and Frontend own immutable release metadata in their component repositories. Frontend TUI and GUI-SDL are separately declared variants.
- CDIN contains only the TUI and GUI-SDL Product Definitions. The versioned Catalog Index now lives in the pinned Registry checkout at `catalogs/cdin-components/catalog-index.json`; the CDIN repository no longer stores component metadata URIs, repository URLs or a Catalog Index.
- The GUI-SDL product resolves both the TUI base adapter and GUI-SDL adapter, matching the current executable composition.
- Registry is pinned as a host build tool, runs its Go tests, validates the product/catalog documents, resolves and prepares sources, verifies and replays the Manifest. It is not a runtime dependency.
- Component versions and source revisions are read from the Resolved Manifest; component entries have been removed from `deps.lock`.
- The native CI matrix now includes TUI and GUI-SDL product profiles on Linux, macOS and Windows. The sanitizer job uses the GUI-SDL superset profile, exercising TUI, GUI-SDL and headless paths together.

**Status: VERIFIED INTEGRATION CANDIDATE.** The Registry pin and package selectors passed the exact-head six-job native matrix and full-stack ASan/UBSan/leak verification in [run 42447891569](https://github.com/cdin-editor/cdin/actions/runs/42447891569). The Runtime prerelease allowance remains transitional. A separate Catalog publisher/release publication workflow remains outstanding.

## Current verification update — 2026-11-07

PR #110 was merged to `main` on 2026-11-08 at `e2ea9f74bf247a1b1104cded53255ac4a34551a0`; its exact tested head was `a937947ce2a2ec06e6eed549672a585b10e2c3fb`.

- Frontend PR #19 is merged at `1373715c23eb965445caa926de3a99d9c0246f81`; Registry selects this immutable source through the Frontend Release Metadata referenced by its Catalog Index rather than a component entry in CDIN's `deps.lock`.
- Runtime sandbox capability-denial unit coverage is in Runtime commit `e2f19e279e3194a6615ce213331639fde4f42e87`; Runtime CI run [42315040626](https://github.com/cdin-editor/runtime/actions/runs/42315040626) passed Linux, Windows, macOS, Pipeline quality and docs/workflow validation.
- CDIN's trusted extension CLI and PTY/ConPTY fixtures were corrected after the prior run exposed invalid Python triple-quoted Lua source. Current CLI/PTY/ConPTY fixtures now use one line-continuation backslash; the accidental duplicate ConPTY source block and stale capability sentinel were removed.
- The multi-session smoke now verifies exact Backend-owned document bytes survive abrupt peer loss and a new Protocol client reconnecting to the same Backend session (commit `6eb58fd`). This test is not accepted until the current matrix passes.
- Current native + ASan/UBSan/leak matrix: [CDIN run 42447891569](https://github.com/cdin-editor/cdin/actions/runs/42447891569) passed all six profile/OS jobs and the full-stack sanitizer job on the exact tested head.
- Frontend SDL renderer device-loss recovery is verified in Frontend CI [42315157831](https://github.com/cdin-editor/frontend/actions/runs/42315157831); the broader GUI-SDL and IME release work remains open in [Frontend Issue #15](https://github.com/cdin-editor/frontend/issues/15).

The interactive TUI launch remains experimental/fail-closed. Do not mark FE-019, Windows ConPTY, plugin lifecycle/capability integration, document reconnect recovery, or product release gates complete until current CDIN test evidence is inspected.


# Integration status and release gates

This document reports capabilities exercised by the CDIN Composition Root, not merely features exposed by a component. A green component build does not prove that the complete editor is usable.

The product epic and acceptance criteria are tracked in [issue #111](https://github.com/cdin-editor/cdin/issues/111). The current integration candidate is developed on `feature/complete-composition-root-rewrite` through [PR #110](https://github.com/cdin-editor/cdin/pull/110), which remains Draft. The current branch includes the merged Frontend ConPTY correction and the immutable dependency pin recorded below.

## Current verification update — 2026-11-07

### Frontend ConPTY correction

- Frontend [PR #19](https://github.com/cdin-editor/frontend/pull/19) merged at `1373715c23eb965445caa926de3a99d9c0246f81`.
- Frontend CI [run 42312049293](https://github.com/cdin-editor/frontend/actions/runs/42312049293) passed all five jobs: Linux native TUI, macOS native TUI, Windows native TUI, SDL3 production adapter/installed consumer, and Pipeline quality.
- CDIN `deps.lock` pins that exact merge commit. The pin update is [commit ab9d854](https://github.com/cdin-editor/cdin/commit/ab9d85455c78200e2cccd7df50e5f65bbf70b6c9).
- CDIN full-stack + sanitizer verification for that exact pin is [run 42312594183](https://github.com/cdin-editor/cdin/actions/runs/42312594183). At the time of this document update, its Linux, macOS, Windows and ASan/UBSan/leak-detection jobs are still running. The Windows `cdin_tui_live_conpty_smoke` must pass before the cross-repository ConPTY gate is checked off.

### Current verified boundary

- The previous CDIN candidate passed the headless editing/persistence workflow, POSIX PTY, multiple Frontend Driver/Observer roles, detach/reattach lease reacquisition, byte-preservation fixtures, filesystem failure recovery, compiler-resolved include graph, reproducible source snapshot and Linux ASan/UBSan/leak detection in [run 42182694691](https://github.com/cdin-editor/cdin/actions/runs/42182694691).
- GUI-SDL live-session text input and exact-byte save smoke passed on Linux/macOS/Windows in [run 42310020078](https://github.com/cdin-editor/cdin/actions/runs/42310020078). That run used the prior Frontend pin and is not a substitute for the new run above. GUI-SDL remains experimental; complete PaneTree rendering, IME, shaping/bidi/Persian, device-loss recovery and full session recovery are still open.
-  read handle. Frontend PR #19 aligned the wait and read handles and restores the original standard input handle on teardown. The exact current CDIN Windows TUI/GUI-SDL jobs passed in run 42447891569; interactive launch remains experimental until FE-019 readiness and CTRL-event stress gates pass.
- PR #110 remains Draft. No supported release-mode interactive launch, complete plugin capability policy, process recovery, product-grade performance/soak evidence or native application installers are claimed.

## 1. Verified in CDIN

| Capability | Status | Evidence |
| --- | --- | --- |
| Registry component selection and immutable workspace | VERIFIED | Exact Catalog pin, Product Definitions, source collection, Resolved Manifest and workspace replay/verify pass on all six native product jobs in run 42447891569. |
| Registry release/contract resolution and package compatibility | VERIFIED | Exact versions/contract metadata resolve on all six native jobs; Runtime startup reports `1.0.0-rc.2`, matching the Resolved Manifest. |
| Backend lifecycle | VERIFIED | `--check` calls Backend create/start/pump/shutdown/destroy and routes Backend log callbacks into the CDIN logger. |
| Headless Frontend Protocol | PASS on Linux/macOS/Windows | HELLO/HELLO_ACK, ATTACH, ordered UI snapshot, `ui.flush`/ACK, queue release and resize are exercised over the public Frontend session API. |
| Document editing workflow | PASS on Linux/macOS/Windows | `document.new/open/close`, text and binary paste, undo/redo, atomic save and version-pinned line readback run through Frontend → Backend → Runtime → Kernel. |
| Byte preservation | PASS on Linux/macOS/Windows | Fixtures cover NUL, invalid UTF-8, BOM, LF-only and mixed CRLF/LF/CR data; saved and reopened bytes are compared exactly. |
| Filesystem failure recovery | PASS on Linux/macOS/Windows | Missing-file read and failed atomic save are exercised; the in-memory document remains intact and a subsequent valid save succeeds. |
| CLI validation | PASS | Help/version, invalid values, unknown options and fail-closed frontend selections are covered by executable-level CTest. A help assertion now checks the advertised `headless|tui` choices. |
| Architecture check unit tests | PASS on Linux/macOS/Windows | Six tests cover installed-header allow, private source/build header deny, compiler probe flag handling and include-trace parsing. |
| Compiler-resolved include graph | PASS on Linux/macOS/Windows | Compiler include tracing covered all four CDIN translation units on each platform and found no private component source/build headers. |
| Source snapshot and hash | PASS on Linux/macOS/Windows | Deterministic source ZIP, archive safety/CRC checks and SHA-256 sidecar validated on each native runner. This is a source archive, not an application installer. |

### Current candidate update — 2026-11-07

The current CDIN PR #110 head is `f347f5085e5c32a14fda09e2a4971cc90d981800`. [CI run 42296140965](https://github.com/cdin-editor/cdin/actions/runs/42296140965) failed on Linux, macOS, Windows and the Linux sanitizer job at the same compile step: `src/integration/gui_sdl.c` includes `integration/frontend_smoke.h`, but the `cdin` target did not add the repository `src/` directory to its private include path. The pinned Kernel, Backend and Frontend component builds/tests reached completion before that CDIN compile failure. The CMake target include path is being corrected; do not mark this run or GUI E2E as PASS.

The Frontend pin is `552eedd14e3971e2b39d706804d4af57f8b2dc38` (Frontend PR #17 candidate). [Frontend CI run 42295241142](https://github.com/cdin-editor/frontend/actions/runs/42295241142) passed Linux, macOS, Windows and Pipeline quality. Its SDL3 job passed all 12 tests under AddressSanitizer, installed the `cdin::frontend_ui_gui_sdl` package and built the clean-prefix consumer. This verifies the standalone Frontend package only.

Backend PR #18 head `b24102fa61461cc8efc696d81d7a582d53297989` passed [Linux Live Runtime integration 42291308024](https://github.com/cdin-editor/backend/actions/runs/42291308024), [native resource/sanitizer matrix 42291307713](https://github.com/cdin-editor/backend/actions/runs/42291307713) and [Python Code Quality 42291301523](https://github.com/cdin-editor/backend/actions/runs/42291301523). The new resolver integration test runs in the Linux Live Runtime job; its execution on macOS and Windows is still an explicit follow-up, so Backend Issue #14 must remain open for that matrix.

### Previous fully completed native evidence

[Historical CDIN CI run 42182694691](https://github.com/cdin-editor/cdin/actions/runs/42182694691) passed on exact branch HEAD `6166fd2034194c3a8b5b13d4baa1d81adce3b14d`; it remains historical evidence for the TUI/headless candidate and does not validate the newer GUI-enabled SHA.

- Linux, macOS and Windows pinned-stack build/E2E jobs all completed successfully. Linux and macOS each passed 19/19 Frontend tests and 11/11 root CDIN CTest cases, including `cdin_tui_live_pty_smoke`; Windows passed 18/18 Frontend tests and 11/11 root CDIN CTest cases (the POSIX-only PTY test is not run on Windows).
- All three native logs report `Frontend multi-session smoke passed: Driver/Observer, negotiated promotion, detach/reattach lease reacquisition and input`. The test uses two independent public Frontend sessions against one Backend; it also verifies that an Observer cannot send input.
- All three logs confirm the document workflow, exact-byte fixtures (NUL, invalid UTF-8, BOM, LF-only, mixed CRLF/LF/CR), missing-file and failed-atomic-save recovery, and successful recovery save.
- Compiler-resolved include graph passed on all three platforms: four CDIN translation units, no component source/build headers. The six architecture policy tests passed.
- Linux ASan/UBSan/leak-detection job passed. The Backend dependency's companion Live Runtime, ASan/UBSan, ThreadSanitizer and Linux/macOS/Windows stress checks passed on Backend PR #13 head `60ccca7254ba6907f2c99f21adf45355966f2238`; PR #13 is now merged at `3764128a13051c1a16683ef201a391b026a93e6f`.
- Deterministic source archives passed archive/CRC validation and SHA-256 verification on native runners. Linux/macOS/Windows source artifacts are not native application installers.
- CodeQL Default Setup passed C/C++, Python and Actions analysis in [run 42182689616](https://github.com/cdin-editor/cdin/actions/runs/42182689616). The separate Code Quality workflow passed Python but failed its JavaScript/TypeScript job because this repository has no JS/TS source; that language selection is a repository setting.

The CI's short headless benchmark recorded p50/p95/p99 of 21.0/32.2/39.5 ms and sampled peak RSS 3.64 MB on Linux; 57.9/89.8/97.1 ms and 4.90 MB on macOS; and 74.0/74.7/74.9 ms and 7.08 MB on Windows. These are measurements of this small headless smoke workload, not product performance budgets, allocator peaks or long-running soak evidence.

## 2. Experimental TUI status

The POSIX path is present in `src/integration/frontend_smoke.c` and is deliberately gated by `CDIN_ENABLE_EXPERIMENTAL_TUI=1`. Without the opt-in, the launcher returns status 3 and prints that interactive launch remains gated. The CI PTY harness sets the opt-in explicitly.

The live path opens the terminal, installs SIGWINCH/SIGTERM/SIGINT wakeup handling, attaches a Frontend Protocol session, applies and ACKs the initial snapshot, creates a scratch document, then runs the Frontend TUI event loop with bounded terminal and Backend draining, resize handling, rendering and orderly teardown. The PTY test checks title/render, input, SIGWINCH interruption, save+quit with pending UI work, separate SIGTERM shutdown, startup failure and restoration of terminal flags/modes.

Frontend PR [#11](https://github.com/cdin-editor/frontend/pull/11) fixed the earlier version-pinned line-request lifecycle defect and merged as `e29df5118e7b822912724b15c0c963b0b99f2f8a`. The current candidate also includes [Frontend PR #14](https://github.com/cdin-editor/frontend/pull/14), merged as `eaadc442e04020b0dd209f89c1b94cdb1d3aa7b3`; it exposes a newly granted Driver role during `ATTACH_SENT` while keeping input APIs gated until `ATTACHED`. Backend [PR #12](https://github.com/cdin-editor/backend/pull/12) is merged and implements capability-gated lease reacquisition. Backend [PR #13](https://github.com/cdin-editor/backend/pull/13) corrects the per-connection event-sequence assertion and is now merged at `3764128a13051c1a16683ef201a391b026a93e6f`; CDIN `deps.lock` has been refreshed to this actual merge commit. The two-Frontend integration path now passes on the current CDIN candidate in run 42182694691.

Windows TUI remains fail-closed for supported release-mode launch; the current ConPTY smoke passes on the exact Linux/macOS/Windows matrix but FE-019 readiness/CTRL-event stress is still open. GUI-SDL is behind `CDIN_ENABLE_EXPERIMENTAL_GUI_SDL=1`; its live-session, editing and save smoke pass on the full native matrix and sanitizer job, but this does not establish a production Unicode renderer or stable GUI release.

## 3. Architecture and security checks

### Compiler-resolved include graph

`scripts/check_include_graph.py` consumes the generated CMake `compile_commands.json` and asks the configured compiler to emit its resolved include trace (`-E -H`). It rejects headers resolved from component source checkouts or private component build trees and allows headers from the installed component prefix. `scripts/check_boundaries.py` also runs the six Python policy tests.

This is stronger than checking literal `#include` spellings, but it is not a proof of every cross-component semantic dependency rule. The current native matrix verified the graph for all four CDIN translation units on Linux, macOS and Windows.

### GitHub Code Quality

The separate GitHub Code Quality dynamic workflow still attempts JavaScript/TypeScript analysis even though this repository has no JavaScript/TypeScript source. Its Python job passes; the JS/TS job fails after extracting YAML-only configuration files. This selection is controlled by repository Settings → Security → Code quality, not by the checked-in Pipeline configuration. Deselect JavaScript/TypeScript there and retain Python.

### CodeQL

The repository uses GitHub CodeQL Default Setup. The custom advanced workflow was removed to avoid conflicting SARIF uploads while Default Setup is enabled. Run 42182689616 passed C/C++, Python and Actions analysis on the current SHA. The separate Code Quality dynamic workflow is distinct: Python passed, while JS/TS failed because there is no JS/TS source. Deselect JavaScript/TypeScript in Settings → Security → Code quality; this cannot be changed by a source commit.

### Artifact provenance

The reproducible source snapshot and trusted-main provenance flow are source-distribution evidence only. PR jobs do not receive attestation permissions; the trusted-main job is intentionally skipped for pull requests. A source ZIP is not a runnable application installer or release package.

## 4. Not complete

| Area | Status | Remaining work |
| --- | --- | --- |
| Live experimental TUI on POSIX | PASS on Linux/macOS | The current PTY smoke passes initial render, input, SIGWINCH, save/quit, signal shutdown, startup failure and terminal restoration. Launch remains opt-in with `CDIN_ENABLE_EXPERIMENTAL_TUI=1`; this is not a supported release-mode launch. |
| Windows TUI | EXPERIMENTAL SMOKE PASS / LAUNCH GATED | The exact current Windows TUI and GUI-SDL jobs passed ConPTY/Console input, document and save smoke in run 42447891569. Supported non-experimental launch remains gated on FE-019 wakeup/CTRL-event stress and full product acceptance. |
| GUI-SDL | LIVE SESSION SMOKE PASS / PRODUCT INCOMPLETE | Exact current run 42447891569 passed the GUI-SDL product matrix on Linux/macOS/Windows, including SDL live-session, document input/save and multi-session reconnect smoke. Interactive launch remains experimental; renderer is ASCII/debug text and IME/Unicode/presentation product gates remain open. |
| Runtime/plugin lifecycle | HEADLESS LIVE SMOKE PASS ON LINUX/MACOS; FULL RELEASE ACCEPTANCE OPEN | CDIN accepts `--extension-root` and repeated `--load-extension`; `cdin_trusted_extension_cli_smoke` creates a temporary extension and verifies its real Lua init/unload sentinels through the trusted Backend C API. This CTest passed on Linux/macOS in run `42199285019`; Linux ASan/UBSan/leak detection passed. The TUI launcher also calls the same trusted load/unload helpers, but no dedicated TUI-plus-extension PTY assertion is present. Capability allow/deny, failed-init/runtime failure isolation and Windows integration remain unverified. Runtime PR #6 and Backend PR #16 are merged; `deps.lock` now pins their merge commits. |
| Multiple Frontends and recovery | CONTROLLED RECONNECT VERIFIED / FAILURE RECOVERY OPEN | Exact run 42447891569 passes Driver/Observer promotion, detach/reattach, abrupt peer loss with queued UI work, same-session reconnect, lease reacquisition and exact Backend-owned document recovery across Linux/macOS/Windows. Backend/Runtime process failure, owner-loop wakeup stress, partial startup and repeated shutdown remain open. |
| Performance | PARTIAL / NOT A BASELINE | Short headless smoke reports per-platform sampled RSS and p50/p95/p99; allocator peak, defined editing workloads, input-to-visible/save latency, budgets and soak/leak workload remain open. |
| Application installers | NOT IMPLEMENTED | Native Linux/macOS/Windows packages, runtime discovery, clean-machine install/upgrade/uninstall and checksums/provenance. |
| Stable release | NOT READY | Requires all interactive, recovery, security, performance and packaging gates above. |

Historical note: this sentence predates the Registry handoff implementation. The current Catalog ownership and build path are described in the Registry integration section at the top of this document.

## 5. Ordered release gates

1. Complete the Windows ConPTY path: deliver terminal bytes through the opened CONIN$ handle, verify Frontend Protocol mutations and UI ACK/redraw, then assert exact save bytes and restoration. Keep Windows launch fail-closed until that test passes.
2. Fix the current CDIN GUI-SDL compile include path; pass the live Backend/Runtime SDL smoke, native matrix and sanitizer. Then complete text rendering/IME/pane capabilities before enabling a supported GUI release.
3. Finish trusted-extension release acceptance: make the real Lua init/unload smoke pass on all native platforms; test unknown/denied names plus initialization/runtime/unload failure cleanup; add a TUI-plus-extension PTY assertion; and document the administrator-controlled extension root. Runtime PR #6 and Backend PR #16 are merged, but capability policy and Windows validation are not yet green.
4. Exercise transport disconnect/reconnect with work pending, Backend/Runtime failure recovery, partial startup and repeated start/stop.
5. Define named editing workloads; collect allocator peak where available, input-to-visible/save latency, p50/p95/p99, raw per-platform results and a documented soak/leak run. The current benchmark is only a short headless smoke.
6. Produce Linux/macOS/Windows application installers and validate clean-machine dependency discovery, launch, basic editing, upgrade and uninstall; sign artifacts and verify embedded licenses/assets.
7. In Settings → Security → Code quality, deselect JavaScript/TypeScript and retain Python. CodeQL already passed C/C++, Python and Actions on the current SHA.
8. Keep CDIN PR #110 under independent review. Backend PR #13 is merged; the current dependency pin now uses its merge commit.

PR #110 is merged. Issue #111 remains open; this work proves the tested integration slice, not a stable editor release.

The epic remains open until these release gates are verified. Configured workflows, partial output or a green component suite must not be marked as product-level PASS.


## Dependency merge and current verification — 2026-11-06

Runtime PR [#6](https://github.com/cdin-editor/runtime/pull/6) is merged at `d2acb6f174edf127c3bf59e8e5d4aedcbef0d490`; Backend PR [#16](https://github.com/cdin-editor/backend/pull/16) is merged at `bdb3d17e1330b3fc5d2a4906ec212b3aa32905c1`. CDIN `deps.lock` now pins those merge commits (their source trees match the tested PR heads). Frontend remains pinned to PR #16's candidate SHA `8b4714d6e3501bc0e9387bd8c7cd233806ab18cc` while its ConPTY work remains open.

On the same component source trees, [CDIN run 42199285019](https://github.com/cdin-editor/cdin/actions/runs/42199285019) passed Linux and macOS native build/E2E and Linux ASan/UBSan/leak detection. Both POSIX runners passed all 16 root CTests, including `cdin_trusted_extension_cli_smoke` and `cdin_tui_live_pty_smoke`, and the compiler-resolved include graph. Windows failed before CTest while compiling Backend `src/runtime/extension_resolver.c`: GCC 16.2 reports two `-Wtype-limits` diagnostics as errors at the DWORD-to-`size_t` allocation guards (lines 190 and 686). The Windows resolver build is therefore **NOT PASS**.

The new merge-SHA CDIN run [42224282657](https://github.com/cdin-editor/cdin/actions/runs/42224282657) is currently running. Do not mark the native matrix complete until its Windows job passes or the compiler-guard issue is fixed and the rerun is inspected. CDIN PR #110 remains Draft; issue #111 remains open.


## GUI-SDL composition candidate

The candidate uses the immutable Frontend PR #17 source revision `552eedd14e3971e2b39d706804d4af57f8b2dc38` and the checksum-pinned SDL3 3.4.16 archive recorded in `deps.lock`. `scripts/build_stack.py` builds and installs SDL3, builds the Frontend SDL target, then configures CDIN with `CDIN_ENABLE_GUI_SDL=ON`. The CDIN executable owns the in-process transport callbacks and Backend lifecycle; the Frontend SDL library owns SDL window/events/rendering and the semantic model. No Backend, Runtime or Kernel private headers are added to the Frontend package.

The live-session smoke is intentionally a CI test path, not a second editor implementation: it attaches the GUI Driver Session, creates a temporary document through Runtime, pushes a deterministic SDL text event and Ctrl+S key event, and checks the saved bytes. The test is bounded and removes its temporary file on teardown. It does not prove production text shaping, full GUI interactions, reconnect or installer readiness.


## Follow-up automation work — 2026-11-13 20:55 local

The refreshed Catalog inventory is now merged in Registry via [PR #63](https://github.com/cdin-editor/registry/pull/63). The following implementation PRs have been opened; none is treated as product acceptance until its checks and downstream runs complete:

- [Registry PR #64](https://github.com/cdin-editor/registry/pull/64) creates/verifies the immutable `v0.2.0-dev.3` tag against the exact successful main CI commit and invokes the existing pinned cross-platform release producer. The Registry Release itself has not yet been published.
- [CDIN PR #143](https://github.com/cdin-editor/cdin/pull/143) pins the published Kernel 1.2.3 SDK and validates all five target asset identities/metadata.
- [CDIN PR #145](https://github.com/cdin-editor/cdin/pull/145) adds the missing artifact-first Product Acceptance matrix. It uses normal consumer installation, forbids Registry/SDL3 source builds, validates the extracted installed distribution and publishes the ten target/profile artifacts consumed by the rolling `latest` workflow.
- [CDIN PR #146](https://github.com/cdin-editor/cdin/pull/146) adds immutable SDL3 SDK release publication after trusted main CI, with a preflight to avoid rebuilding an existing SDK release.

At the time of this update, the GitHub Actions runs for these PRs are queued; Code Quality for PR #145 has passed. No Registry `v0.2.0-dev.3` Release, SDL3 SDK Release, artifact-first Product Acceptance run, or rolling product `latest` has been verified. CDIN's checked-in Product Definitions and Registry/SDL3 pins therefore remain blockers. The epic and all downstream acceptance issues remain open.
