# Registry integration

CDIN uses Registry as an independent build-time dependency resolver and artifact/source workspace preparer. Registry is not linked into the editor executable and is never a component runtime dependency.

The normative boundary is defined by the [Spec Registry contracts](https://github.com/cdin-editor/spec/blob/main/docs/architecture/registry-contracts.md), [ADR-0025 — Immutable Target Artifact Delivery](https://github.com/cdin-editor/spec/blob/main/docs/adr/ADR-0025-immutable-target-artifact-delivery.md), [ADR-0028 — GitHub Release Metadata Discovery](https://github.com/cdin-editor/spec/blob/main/docs/adr/ADR-0028-github-release-metadata-discovery.md), and the [module ownership boundaries](https://github.com/cdin-editor/spec/blob/main/docs/architecture/module-boundaries.md).

## Current artifact-first and static product Catalog status — 2026-12-06

The artifact-first integration is merged into CDIN `main` via [PR #149](https://github.com/cdin-editor/cdin/pull/149) at commit `62efb87caeeba4da09c2e821107915b78909c505`. The current Product Definitions and `deps.lock` select immutable, digest-verified component artifacts; the normal consumer does not clone component source repositories or build Registry/component source.

### Current immutable inputs

- Kernel/logger SDK 1.2.3 / logger C API 0.1.0.
- Runtime module package 1.0.0.
- Backend 1.2.2 native development packages.
- Frontend Core/TUI/GUI-SDL 1.2.2 packages.
- Registry 1.0.1 executable bundle with five target binaries, generic same-tag Catalog, descriptor and checksums.
- SDL3 SDK 3.4.16 with five target-native SDK archives; GUI-SDL only.

CDIN separately owns the static `entries` Catalog at `registry/catalog-index.json`, pinned by `tooling.cdin_catalog` in `deps.lock`. It binds six selected component/variant metadata URLs to exact SHA-256 values. CDIN does not copy the Registry checkout's generic bundle Catalog into product resolution and does not use `release_sources` discovery for these pinned product versions.

### Exact product evidence

- CDIN Native CI [run 47574944523](https://github.com/cdin-editor/cdin/actions/runs/47574944523): 11/11 jobs passed, including ASan/UBSan/leak.
- CDIN Installed Product Acceptance [run 47574944471](https://github.com/cdin-editor/cdin/actions/runs/47574944471): 10/10 target/profile jobs passed.
- CDIN SDL3 SDK matrix [run 47574944494](https://github.com/cdin-editor/cdin/actions/runs/47574944494): 5/5 target jobs passed.

The product matrix proves the selected artifacts are downloaded/verified, staged, configured/linked and used by installed product checks for both profiles. TUI does not acquire SDL3. The matrix does not complete the entire Registry 1.x product issue or CDIN Stable gates.

### Issue disposition

- CDIN #121 and #122 remain open for complete warm/offline make-install acceptance, WSL/no-Go and other clean-consumer details.
- Registry #58's old development Release-consumer milestone is superseded by Registry v1.0.1 and is closed.
- Registry #71 remains open for its independent CLI compatibility/document-schema, transactional Workspace, cancellation, cache concurrency/GC/offline, Manifest verification/replay and documentation acceptance.
- CDIN #111/#118 remain product-level gates; Registry package acceptance does not imply live editor readiness.

### Immutable CDIN product Catalog

CDIN's Product Definitions pin exact component versions for the current stable component package set. A dynamic Catalog would therefore repeat work without changing the selected graph, while requiring every native CI job to enumerate cross-repository Releases and tags. Instead, CDIN owns `registry/catalog-index.json` as its immutable product Catalog. The six `entries` bind the selected Backend, Frontend variants, Kernel and Runtime metadata to canonical public GitHub Release asset URLs and exact SHA-256 digests.

`deps.lock` pins the Catalog file path and SHA-256. `scripts/registry.py` verifies that pin, rejects symlinks and paths outside the repository, and rejects a `release_sources` Catalog before invoking Registry. Registry validates the Catalog schema and verifies each metadata payload against its declared SHA-256 before parsing or resolving dependencies. The native CI, sanitizer and Product Acceptance workflows therefore need no cross-repository PAT or GitHub App credential and do not call the GitHub Release API during product resolution.

The Registry v1.0.1 distribution still carries and verifies its own same-tag generic Catalog as part of the immutable release descriptor. That bundle Catalog is not the product input passed to the CDIN Registry invocation. Same-repository `GH_TOKEN` is kept separate for ordinary GitHub CLI operations.

## Ownership

- **Spec** owns the Registry data contracts, schemas, compatibility rules and conformance vectors.
- **Registry** owns generic Catalog validation, SemVer/dependency/contract resolution, GitHub Release discovery, immutable artifact/source acquisition, cache verification and Manifest replay. It must not contain CDIN-specific repository mappings.
- **Each component repository** owns its package artifacts and Component Release Metadata publication.
- **CDIN** owns Product Definitions, the pinned Registry/Catalog inputs, Composition Root orchestration, product integration and product distribution.
- **cdin-x** owns the extension ecosystem. CDIN must not implement a second extension manager.

Registry is not a runtime dependency. No component imports or links Registry.

## Catalog models and ADR-0028

A Catalog Index uses exactly one of the two supported models:

1. Static `entries`, preserving compatibility with existing immutable Catalog snapshots.
2. Dynamic `release_sources`, declaring one source per component/variant/repository. Registry enumerates the complete eligible GitHub Release inventory and resolves the highest compatible SemVer; it does not use the most recently published release or the first API result.

A single Catalog document must not mix `entries` and `release_sources`. Static `entries` are the correct model when a product intentionally pins a finite immutable set of component versions. CDIN uses this model because both Product Definitions constrain the current product to exact component versions. Dynamic `release_sources` remains appropriate for consumers that explicitly want Registry to discover the highest compatible published SemVer across component Releases; it is not required for CDIN product acceptance.

For each new versioned component release, its owning repository generates Component Release Metadata from the exact tag commit after package artifacts and checksums exist, then uploads the JSON as an asset on that GitHub Release. It is not committed under a per-version `registry/releases/` source-tree path.

Canonical asset names:

- Default variant: `<component-id>-<version>.json`.
- Non-default variant: `<component-id>-<variant>-<version>.json`, for example `frontend-tui-1.1.1.json`.

The metadata's `publication` object binds the exact repository URI, release tag, full tag-resolved commit and metadata asset basename. Registry's runtime discovery verifies the metadata asset's digest/size and publication identity before resolving the component. Package descriptors separately bind immutable artifact URI, target, format, layout, source/toolchain provenance, SHA-256 and exact byte size.

Registry validates those publication identities before a candidate reaches the normal SemVer/dependency/contract resolver. A moved tag, missing/duplicate asset, missing digest, size/digest mismatch, invalid source revision, malformed metadata, ambiguous release identity or exhausted pagination/retry budget is a hard failure. A corrupted discovered release must not silently fall back to a source build. Resolved Manifests preserve the exact release/asset identity so replay does not discover a newer version.

## Immutable Registry executable bootstrap

The normal Registry executable path is artifact-first. CDIN's `deps.lock` must pin all of the following under `[tooling.registry]` before the consumer path can run:

- Registry repository URI.
- Full immutable source commit SHA and Registry SemVer.
- Exact release tag (`v<version>`).
- SHA-256 and exact byte size of `registry-release-<version>.json`.

The bootstrap selects one of the five supported executable targets:

| Target ID | Required binary asset |
|---|---|
| `linux-amd64` | `registry-linux-amd64` |
| `linux-arm64` | `registry-linux-arm64` |
| `darwin-amd64` | `registry-darwin-amd64` |
| `darwin-arm64` | `registry-darwin-arm64` |
| `windows-amd64` | `registry-windows-amd64.exe` (MSYS2 UCRT64) |

It downloads the descriptor directly from the pinned public Release URL and verifies its lock-pinned SHA-256 and exact size. The descriptor must bind the repository, version, tag and full source commit from `deps.lock`, and must list exactly five target binaries with their digests and sizes. The bootstrap downloads the Catalog and selected executable from the same public Release URL, verifies their bytes against the descriptor, and inspects the executable's ELF/Mach-O/PE architecture. No Release or Git-ref REST API lookup is needed.

The cache key binds the Registry version, target, and descriptor digest. Every cache hit is re-verified. Offline use is allowed only for a previously verified cache of the exact same pin and target. Corrupt or incomplete cache content is never executed or reused. The normal bootstrap does not clone the Registry source repository, install Go, run Registry Go tests or compile Registry on the consumer machine.

**Historical state (superseded 2026-11-16):** The old `v0.1.0-dev`/`0.2.0-dev.1` warning below predates the stable Registry `v1.0.1` Release. The separate `v1.0.0` schema-floor defect was fixed in `v1.0.1`. Current consumer status and exact pins are documented above; do not substitute `latest` or an unpublished source commit.

## Developer source mode

Registry source builds are available only as an explicit developer operation:

```sh
make registry-dev
make registry-gui-dev
```

These targets use the pinned Registry source revision and pass the separate `--developer-source-components` policy to exercise deliberate source-delivery builds. The immutable Runtime 1.0.0 and Frontend 1.2.2 package Releases are now published and consumed by the ordinary artifact-first path; source delivery is no longer a fallback for missing releases. Developer source targets require Git and Go 1.27.3 or newer. The Pipeline source task uses the same explicit opt-in; it is not the ordinary consumer bootstrap.

Merged CDIN main pins the published Kernel 1.2.3 plus logger 0.1.0 SDK and Backend 1.2.2 native `cmake-prefix-v1` artifacts, stages them into CDIN's private prefix and checks Kernel ABI plus Manifest identity. PR #149 is merged at `62efb87caeeba4da09c2e821107915b78909c505`; the exact-head consumer matrix passed 10/10.

Merged CDIN main consumes the published Runtime 1.0.0 Lua module package and Frontend Core/TUI/GUI-SDL 1.2.2 artifacts. The five-target SDL3 SDK 3.4.16 Release is published and pinned for GUI-SDL only; TUI remains SDL-free. Clean-prefix consumption, target compatibility and installed-product checks passed in Product Acceptance 10/10. CDIN #124 is closed for the SDL3 package/consumer scope; warm/offline full-install acceptance remains under #121/#122.

Registry `v1.0.1` and its same-tag Catalog/descriptor are published and pinned in merged CDIN main. The ordinary consumer bootstrap validates the lock-pinned descriptor, Catalog and selected target executable from public Release URLs. The cold installed-product matrix and Manifest replay passed 10/10; PR #155 adds a second full installation using verified warm caches only, to close the remaining offline/cache acceptance tracked by CDIN #121/#122.

## Product profiles

- `registry/product-definition.tui.yaml` selects the shared Kernel, Runtime and Backend contracts plus Frontend TUI.
- `registry/product-definition.gui-sdl.yaml` selects the shared Core and GUI-SDL adapter, with TUI fallback where defined by the Product Definition.
- Core is resolved and installed once. TUI never acquires SDL3. SDL3 is exclusive to GUI-SDL.
- Product Definitions are updated only to immutable component releases that have verified package assets and compatible API/ABI/Protocol/Host API identities.

Do not update profile pins to an unmerged PR branch or to a component main SHA that has no published release metadata. Do not expose IME or PaneTree capabilities until the exact pinned stack passes product-level live E2E tests.

## Commands

Consumer Registry executable acquisition:

```sh
make registry
make registry-gui
CDIN_OFFLINE=1 make registry
```

The current hybrid developer stack (explicit Registry source mode):

```sh
make deps
make registry-dev
make stack-dev
make check
```

On current CDIN `main`, `make registry` uses the Registry v1.0.1 executable bundle and CDIN's separately pinned static Product Catalog. PR #149 merged this consumer path and the exact installed-product matrix passed 10/10. The full offline/warm-cache make-install and WSL/no-Go acceptance details remain tracked by CDIN #121/#122.

For a GUI-SDL source-development stack, use `make registry-gui-dev` and the explicit SDL3 developer-source opt-in provided by the GUI stack target. Ordinary GUI-SDL consumer installation must use the pinned prebuilt SDK and must not build SDL3 from source.

The resolved Registry Manifest is authoritative for selected component versions and exact source/artifact identities. CDIN must not maintain a second component-version map. Product Definitions provide the consumer-specific roots and policies; the generic Registry remains independent.

## Verification and current product readiness

The Registry artifact bootstrap has isolated tests for target selection, canonical public Release URLs, descriptor/source identity, Catalog pairing, executable architecture, cache corruption and offline reuse. The full Registry executable tests remain in the Registry repository's own release workflow; ordinary consumer installation does not run them.

A valid Registry resolution is not proof that CDIN is integrated or usable. CDIN still needs to:

- Consume real immutable Registry, component and SDL3 SDK releases from a clean prefix.
- Verify package digests and identities and securely extract the artifacts.
- Build only the Composition Root in the normal artifact-first path.
- Complete live IME and PaneTree tests against the exact compatible stack.
- Validate Unicode shaping, bidi, Persian/Arabic editing, TUI and GUI-SDL behavior.
- Verify extension capability isolation, process/session recovery, performance/soak and cross-platform installation/upgrade/uninstall.

Publisher code, a successful component CI run, or a source snapshot must not be reported as a release-ready CDIN application.
