# Dependency and delivery matrix

## Pre-Beta merged artifact-first baseline — 2026-12-06

CDIN PR [#149](https://github.com/cdin-editor/cdin/pull/149) merged to `main` at `62efb87caeeba4da09c2e821107915b78909c505`. This table records the dependency baseline before Beta candidate PR [#162](https://github.com/cdin-editor/cdin/pull/162); the candidate Catalog/lock state is documented separately below.

| Component / environment | Current identity | Delivery and scope | Immutable source / release identity | Acceptance state |
| --- | --- | --- | --- | --- |
| Kernel | Package `1.2.3`; C ABI `1.1.0` | Five target-specific SDK archives, with the separately versioned logger SDK | [Kernel v1.2.3](https://github.com/cdin-editor/kernel/releases/tag/v1.2.3), tag commit `2fb09f52dc1a9963cf358ec54d584c520e174e67` | Published and consumed in the exact 10-way CDIN installed-product matrix. |
| m-mdy-m/log.c | C API `0.1.0` | Bundled with the Kernel SDK; not a private Backend dependency | Kernel v1.2.3 SDK assets | Existing package baseline reused and verified. |
| Runtime | `main`: package `1.0.0`; Beta PR #162 candidate: package `1.1.0`; Host API / Extension Contract remain `1.0.0` | Platform-neutral Lua 5.4 module archive; Registry artifact | [Runtime v1.1.0](https://github.com/cdin-editor/runtime/releases/tag/v1.1.0), tag commit `d000ede41f67af0d4cd01863ed84c3b467a2144e`; metadata asset `runtime-1.1.0.json`, SHA-256 `6ea662b5986f8d05969e9b95bb1b285f7f60b1f5a6ccffd8c2677652df71d5b9` | Runtime v1.1.0 is published; PR #162 proposes the immutable Catalog pin. Its exact-head ten-way Product Acceptance is queued, not passed. CDIN #118 still needs real Driver resize and atomic publication E2E. |
| Backend | Package `1.2.2`; Runtime Host API `1.0.0` | Five target-native `cmake-prefix-v1` development packages; Registry artifact | [Backend v1.2.2](https://github.com/cdin-editor/backend/releases/tag/v1.2.2), tag commit `41681388d8294efeb371b0d337b426a72c19aeae`; canonical `backend-1.2.2.json` metadata | Published, staged and linked in the 10-way consumer matrix. Backend #35 is closed. |
| Frontend Core | Package `1.2.2`; Frontend Protocol `1.0.0` | Shared native package, resolved and installed once per product profile | [Frontend v1.2.2](https://github.com/cdin-editor/frontend/releases/tag/v1.2.2), tag commit `728406c1e677d601c55b82b4fbf1a77eecfd8581`; canonical `frontend-core-1.2.2.json` | Published and consumed; shared Core closure is tested. Frontend #40 is closed for packaging/consumer scope. |
| Frontend TUI | Package `1.2.2` | Native TUI adapter; no SDL3 dependency | Same Frontend v1.2.2 tag; `frontend-tui-1.2.2.json` | Published and consumed; full editor UX remains under Frontend #15/CDIN #111. |
| Frontend GUI-SDL | Package `1.2.2` | Native GUI adapter; external SDL3 SDK is GUI-only | Same Frontend v1.2.2 tag; `frontend-gui-sdl-1.2.2.json` | Published and consumed; production renderer/text shaping remains incomplete under Frontend #15. |
| Registry consumer | CLI/package `1.0.1` | Five native executables plus same-tag generic Catalog and descriptor; CDIN separately owns its static Product Catalog | [Registry v1.0.1](https://github.com/cdin-editor/registry/releases/tag/v1.0.1), tag commit `ed7c8fbe5513b6b0d6eb76d31191c696b98f8d27`; descriptor SHA-256 `c37a1902afe6d41291b0f29d6970408d70dae239881307533673ceaf85634403`, size 1,633 bytes | Published, pinned and consumed. CDIN #121 and Registry #71 remain open for broader offline/CLI conformance acceptance. |
| Registry developer source | `1.0.1` source pin | Explicit contributor/CI source-build path only; not the normal consumer path | Same exact source commit as Registry v1.0.1: `ed7c8fbe5513b6b0d6eb76d31191c696b98f8d27` | Developer build is distinct from consumer artifact delivery. |
| SDL3 SDK | `3.4.16` | Five target-specific prebuilt SDKs; GUI-SDL only | [SDK Release](https://github.com/cdin-editor/cdin/releases/tag/sdl3-sdk-v3.4.16), tag commit `d249122c51acbab7262a6cd1e675922fd043bac7`; exact archives and sidecars pinned in `deps.lock` | Published, pinned and consumed. CDIN #124 is closed. |

CDIN's Product Catalog is `registry/catalog-index.json`, with six static `entries` bound to immutable metadata URLs/digests and SHA-256 pinned by `tooling.cdin_catalog` in `deps.lock` (Catalog digest `16384288f38191a069f9837d178a3cbeed6c1c5dde91d6c5ae71928ccea4f224`). It is product-owned input; the Registry bundle Catalog is a separate verified release asset.

### Exact product matrix evidence

- Native CI [47574944523](https://github.com/cdin-editor/cdin/actions/runs/47574944523): 11/11 passed, including ASan/UBSan/leak.
- Installed Product Acceptance [47574944471](https://github.com/cdin-editor/cdin/actions/runs/47574944471): 10/10 target/profile jobs passed.
- SDL3 SDK [47574944494](https://github.com/cdin-editor/cdin/actions/runs/47574944494): 5/5 target jobs passed.

Cold installed-product acceptance is verified. Complete warm/offline make-install acceptance and the WSL-specific no-Go bootstrap remain tracked by CDIN #121/#122.

## Version and contract boundaries

| Identity | Current value | Notes |
| --- | --- | --- |
| Specification | Stable `v1.5.0`; Registry Data Contract `1.4.0` | ADR-0028 is accepted. The Spec tag and evolving Spec `main` source are distinct identities. |
| Kernel C ABI | `1.1.0` | Independent of Kernel package `1.2.3`. |
| Logger C API | `0.1.0` | Independent of Kernel package version. |
| Runtime Host API | `1.0.0` | Backend-to-Runtime contract; not the Runtime package version. |
| Runtime Extension Contract | `1.0.0` | Runtime package `1.0.0` does not determine this value. |
| Frontend Protocol | `1.0.0` | Backend/Frontend wire compatibility is checked separately from package SemVer. |
| Lua C API | `5.4.0` | External host dependency declared by both Product Definitions. |
| SDL3 SDK | `3.4.16` | GUI-SDL external environment contract only. |
| CDIN project | `main`: `0.2.0`; Beta PR #162: CMake base `0.3.0`, full product SemVer `0.3.0-beta.1` | The installable Beta candidate is prerelease only; do not label it `1.0.0` Stable. The CLI, archive filename and manifests must agree on the full Beta version. |

## Product profile dependency closure

- **TUI:** Kernel/logger SDK, Runtime, Backend, Frontend Core and Frontend TUI. It must not download, build, link or stage SDL3.
- **GUI-SDL:** the same common dependencies plus Frontend GUI-SDL and the pinned SDL3 SDK. Frontend Core is resolved and installed once even though the profile has multiple Frontend adapters.
- Both Product Definitions set `allow_prerelease: false`. Registry resolves component dependencies and contract compatibility from the immutable entries Catalog; CDIN consumes the exact Resolved Manifest. The Catalog is the product-owned input map, with each entry bound to an exact metadata URL and digest.

Runtime is a transitive Backend dependency selected from the Registry Catalog. Frontend Core is a shared adapter dependency. Kernel and logger are provisioned through the existing target SDK lock, not repackaged by CDIN.

## Registry and artifact-delivery policy

The pre-Beta merged-main baseline used the checked-in static Catalog at `registry/catalog-index.json`, pinned by `tooling.cdin_catalog.sha256` in `deps.lock`. Its six `entries` bound Backend 1.2.2, Frontend Core/TUI/GUI-SDL 1.2.2, Kernel 1.2.3 and Runtime 1.0.0 metadata to exact public Release URLs and GitHub-published SHA-256 digests. Beta candidate PR #162 advances the Runtime entry to immutable v1.1.0 metadata and updates the Catalog digest in `deps.lock` as one change. Registry validates the Catalog schema, downloads only those declared metadata bytes, verifies each digest, then performs dependency/contract resolution. The Catalog file is content-pinned and verified before every Registry invocation. The generic dynamic Catalog bundled with Registry v1.0.1 remains verified as part of the immutable Registry bundle, but CDIN does not pass it to product resolution.

ADR-0028 `release_sources` remains available to consumers that intentionally follow new releases dynamically. CDIN product definitions pin exact versions, so discovery adds no value to the current product configuration and would add unnecessary cross-repository API calls. Component publishers continue to generate canonical metadata JSON as GitHub Release Assets; new per-version metadata files must not be added under component `registry/releases/` directories.

Normal installation must use the immutable Registry executable and artifact-delivered component packages. Registry/component source builds and SDL3 source compilation remain explicit developer/producer workflows only. A selected artifact that fails identity, digest, layout or extraction validation must fail closed; it must not trigger a source fallback.

## Product Catalog integrity and CI network access

The product Catalog is an ordinary version-controlled CDIN input, not a runtime lookup service. Its exact path and SHA-256 are pinned in `deps.lock`; `scripts/registry.py` rejects a missing, modified, symlinked, oversized or dynamic (`release_sources`) Catalog before launching Registry. Every metadata URL is a canonical public GitHub Release asset URL, and Registry independently checks the downloaded metadata against the Catalog SHA-256 before parsing it.

Because CI consumes this immutable `entries` Catalog, it does not enumerate component GitHub Releases or resolve tags through `api.github.com`. The native CI, sanitizer and Product Acceptance workflows require no cross-repository PAT or GitHub App token. Same-repository `GH_TOKEN` remains available only for same-repository GitHub CLI operations. Archive downloads and package extraction remain subject to the existing URL, size, digest, target and safe-extraction checks.

## Current readiness boundary

Registry v1.0.1 is published from exact commit `ed7c8fbe5513b6b0d6eb76d31191c696b98f8d27`. Its five target executables, generic same-tag Catalog, `registry-release-1.0.1.json`, and `SHA256SUMS` are present in the immutable [v1.0.1 Release](https://github.com/cdin-editor/registry/releases/tag/v1.0.1). CDIN PR #149 merged and pins the executable bundle and separately pins its product-owned Catalog at SHA-256 `16384288f38191a069f9837d178a3cbeed6c1c5dde91d6c5ae71928ccea4f224` (1,902 bytes). Exact-head Native CI passed 11/11, Product Acceptance passed 10/10 and SDL3 SDK verification passed 5/5. These are published-and-consumed inputs; the remaining artifact-first gates are warm/offline full-install validation in CDIN #121/#122, tracked by PR #155.

CDIN main contains the merged lock, Product Definitions and bootstrap path. Exact-head product acceptance passed all ten target/profile jobs, with Manifest verify/replay and installed extraction. The remaining warm/offline full-install acceptance is tracked in CDIN #121/#122. CDIN #118 and #111 separately gate live IME/PaneTree behavior, supported TUI/GUI-SDL interaction, Unicode shaping and Persian/Arabic text, lifecycle/recovery, performance, security and real product distributions.

**Current product state: DEVELOPMENT / NOT PRODUCT READY.** No CDIN `v1.0.0` Stable tag or Release is authorized by the evidence recorded here.


## Beta candidate — PR #162 (not merged)

The next intended installable product candidate is `v0.3.0-beta.1`. It keeps the current `main` identities distinct from the candidate:

| Identity | Merged `main` | Beta PR #162 candidate |
| --- | --- | --- |
| CDIN project / product version | CMake project `0.2.0` | CMake numeric base `0.3.0`; full `CDIN_PRODUCT_VERSION=0.3.0-beta.1` |
| Runtime package | `1.0.0` | Immutable `1.1.0` metadata pin |
| Runtime Host API / Extension Contract | `1.0.0` | `1.0.0` (unchanged) |
| Product Acceptance | Earlier clean-install graph passed 10/10 | Latest PR run [47643905243](https://github.com/cdin-editor/cdin/actions/runs/47643905243) created 10 jobs; queued at last inspection |

The candidate is not accepted until those ten jobs complete successfully, Native CI and SDL3 pass on the same head, and the archived distribution manifests and checksums are verified. The final publishable Beta bundles must then be rebuilt by a manual Product Acceptance dispatch on the exact merged `main` SHA with `product_version=0.3.0-beta.1`; Pipeline #41 promotes only that run and requires the `v0.3.0-beta.1` tag to point to the same SHA. See [CDIN Beta readiness #156](https://github.com/cdin-editor/cdin/issues/156), [PR #162](https://github.com/cdin-editor/cdin/pull/162) and [Pipeline #41](https://github.com/m-mdy-m/pipeline/issues/41).
