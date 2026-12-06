# CDIN

The composition root for the CDIN editor components.

CDIN owns declarative Product Definitions and an immutable Product Catalog
Index. The independently maintained Registry tool validates that Catalog,
resolves the component graph, and acquires verified artifacts or explicitly
permitted developer source. Each Catalog entry binds a public Release Metadata
URL to its exact SHA-256. CDIN then builds, packages and launches the product.

## Components

| Component | Responsibility |
| --- | --- |
| **Kernel** | Document bytes, edits, versions, snapshots and undo/redo. |
| **Runtime** | Lua editor behavior: commands, keymaps, configuration and plugins. |
| **Backend** | Sessions, OS services, Runtime host and Frontend Protocol server. |
| **Frontend** | Input adapters, semantic UI presentation, layout and rendering. |
| **Registry** | Build-time release resolution, immutable artifact/source acquisition and Resolved Manifest; never a runtime dependency. |
| **CDIN** | Product Definitions, immutable Product Catalog, build, packaging, launcher and process lifecycle. |

## Current status

**CDIN 1.0.0 Stable is not ready.** The artifact-first dependency stack is now merged and passes the exact clean installed-product target/profile matrix. This is a major integration milestone, not proof that the editor's interactive UX, Unicode behavior, recovery, security, performance and distribution are Stable.

### Published immutable component identities

- **Kernel:** stable `v1.2.3`, Kernel ABI `1.1.0`, logger C API `0.1.0`; five target-native SDK archives.
- **Runtime:** stable `v1.0.0`, platform-neutral Lua module TAR.GZ/ZIP, checksums and canonical `runtime-1.0.0.json` metadata.
- **Backend:** stable `v1.2.2`, five target-native CMake development packages, descriptors/checksums and canonical `backend-1.2.2.json`.
- **Frontend:** stable `v1.2.2`, Core/TUI/GUI-SDL packages for five maintained targets, three canonical variant metadata assets and checksums.
- **Registry:** stable `v1.0.1`, five native executables, generic same-tag Catalog, descriptor and `SHA256SUMS`; exact tag commit `ed7c8fbe5513b6b0d6eb76d31191c696b98f8d27`.
- **SDL3 SDK:** `sdl3-sdk-v3.4.16`, five target-native prebuilt SDK archives and SHA-256 sidecars. It is an optional dependency of GUI-SDL only.

### Merged artifact-first integration

CDIN PR [#149](https://github.com/cdin-editor/cdin/pull/149) merged to `main` at `62efb87caeeba4da09c2e821107915b78909c505`. CDIN now uses its own static, digest-pinned Product Catalog and the immutable published component artifacts; normal product installation does not clone component repositories or build component sources. Registry is a build-time tool, not a Runtime dependency. The TUI Product Definition does not acquire SDL3.

Exact-head verification for the merged implementation:
- Native CI [run 47574944523](https://github.com/cdin-editor/cdin/actions/runs/47574944523): **11/11 jobs passed**, including ASan/UBSan/leak detection.
- Installed Product Acceptance [run 47574944471](https://github.com/cdin-editor/cdin/actions/runs/47574944471): **10/10 target/profile jobs passed** across Linux x86_64/ARM64, macOS x86_64/ARM64 and Windows UCRT64 × TUI/GUI-SDL.
- SDL3 SDK [run 47574944494](https://github.com/cdin-editor/cdin/actions/runs/47574944494): **5/5 SDK target jobs passed**.

Completed release-consumer issues: Runtime [#16](https://github.com/cdin-editor/runtime/issues/16), Backend [#35](https://github.com/cdin-editor/backend/issues/35), Frontend [#40](https://github.com/cdin-editor/frontend/issues/40) and CDIN [#124](https://github.com/cdin-editor/cdin/issues/124) are closed with release/consumer evidence. Dependabot PRs [#150](https://github.com/cdin-editor/cdin/pull/150), [#151](https://github.com/cdin-editor/cdin/pull/151) and [#152](https://github.com/cdin-editor/cdin/pull/152) are merged. Registry's separate CLI acceptance [#71](https://github.com/cdin-editor/registry/issues/71) remains open.

### Remaining product and release gates

- **CDIN #111:** parent Stable gate remains open. TUI/GUI-SDL supported interactive behavior, production text rendering, Unicode shaping, font fallback, grapheme layout, BiDi/Persian/Arabic, extension/process recovery, security, performance/soak, upgrade/rollback/uninstall and final distribution still require evidence.
- **CDIN #118 / Runtime #31:** PR [#153](https://github.com/cdin-editor/cdin/pull/153) is merged; exact CI [47617454200](https://github.com/cdin-editor/cdin/actions/runs/47617454200) passed 11/11 for basic IME preedit/cancel/commit/duplicate rejection and PaneTree stale-revision/unknown-split/Observer cases. Remaining IME cases include captured selection/focus validation, Escape/focus loss, view/document switch, stale document version, Driver revocation and detach/reconnect/shutdown. The successful Driver resize of a real split and atomic result/layout/`ui.flush` is also still unproven: Runtime PRs #34/#36 are merged, but immutable Runtime v1.1.0 has not been published or pinned by CDIN. Optional capabilities stay disabled/unadvertised.
- **CDIN #121:** Registry 1.0.1 is pinned and consumed. Remaining proof includes the full no-Git/no-Go clean bootstrap, exact-pin offline/warm cache acceptance across targets and the specific WSL consumer path.
- **CDIN #122:** artifact-first installation and Manifest replay pass the 10-way clean product matrix. Explicit warm-cache/offline complete-install coverage across all target/profile combinations remains to be demonstrated.
- **Registry #71:** Registry 1.0.1 publication is complete; its independent 1.x CLI-contract, schema/conformance, transactional workspace/cancellation, cache concurrency/GC/offline, Manifest verification/replay and documentation acceptance remain open.
- **Frontend #15:** GUI-SDL still owns the missing production renderer and text-shaping work. CDIN must not duplicate it in the Composition Root.

**Release decision: NO-GO for CDIN 1.0.0 Stable.** A green install matrix and published component packages are necessary, not sufficient. Do not tag or publish the application until #111 and all dependent acceptance gates pass.

## Build

Consumer build requirements: C11 compiler, CMake 3.22+, Make, Python 3.11+,
`pkg-config` and Lua 5.4 development files. Git and Go 1.27.3+ are needed only
for the explicit hybrid developer/CI source-build targets.

```sh
git clone https://github.com/cdin-editor/cdin.git
cd cdin
make install                       # normal artifact-only TUI consumer path
CDIN_FRONTEND_VARIANT=gui-sdl make install
make stack-dev                      # explicit hybrid developer/CI TUI path
make stack-gui-dev                  # explicit hybrid developer/CI GUI-SDL path
./.deps/install/bin/cdin --help
./.deps/install/bin/cdin --version
./.deps/install/bin/cdin --check
```

On Windows, use `.deps/install/bin/cdin.exe` from MSYS2 UCRT64.

**Current release readiness:** CDIN PR #149 is merged. Exact-head Native CI passed 11/11, installed Product Acceptance passed 10/10, and SDL3 SDK CI passed 5/5. These are clean product-consumer results; explicit full warm/offline make-install coverage and WSL no-Go verification remain separate open checks. The `*-dev` targets remain explicit contributor/CI source-build paths and are not part of the normal consumer install.

## Documentation

[User guide](docs/user-guide.md) ·
[Installation](docs/installation.md) ·
[Architecture](docs/architecture.md) ·
[Developer guide](docs/development.md) ·
[Architecture audit](docs/architecture/audit.md) ·
[Spec traceability](docs/architecture/traceability.md) ·
[Dependency matrix](docs/development/dependency-matrix.md) ·
[Registry integration](docs/development/registry.md) ·
[Installed distributions](docs/development/distribution.md) ·
[Integration status](docs/development/integration-status.md) ·
[Tooling](docs/development/tooling.md)

## Related

[Specification](https://github.com/cdin-editor/spec) ·
[Registry](https://github.com/cdin-editor/registry) ·
[Kernel](https://github.com/cdin-editor/kernel) ·
[Runtime](https://github.com/cdin-editor/runtime) ·
[Backend](https://github.com/cdin-editor/backend) ·
[Frontend](https://github.com/cdin-editor/frontend)

## License

GPL-3.0-or-later. See [LICENSE](LICENSE) and [NOTICE](NOTICE).
