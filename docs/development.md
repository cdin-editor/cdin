# Developer guide

This guide is for contributors changing the Composition Root. It covers the repository layout, Registry handoff, build loop, test evidence and component release metadata.

The [Architecture](architecture.md) document describes ownership and runtime behavior. The [User guide](user-guide.md) describes the CLI from a user's point of view.

## 1. Repository layout

| Path | Responsibility |
| --- | --- |
| `AGENTS.md` | Mandatory architecture and engineering rules. |
| `deps.lock` | Immutable non-component dependencies and build-tool revisions; component versions are selected by Registry. |
| `CMakeLists.txt` | Composition Root executable, package discovery and installation rules. |
| `src/main.c` | CLI dispatch and Backend lifecycle composition. |
| `src/cli/` | Small launcher argument parser. |
| `src/diagnostics/` | CDIN logger adapter and Backend log callback. |
| `include/cdin/` | Private headers shared by launcher modules. |
| `scripts/deps.py` | Download, validate and atomically install the pinned Kernel 1.2.3 + logger 0.1.0 SDK Release package. |
| `scripts/registry.py` | Acquire the pinned Registry Release binary/Catalog by default; validate, resolve, prepare, verify and replay the component workspace. Its explicit `--source-build` switch is for Registry development only. |
| `scripts/registry_version.py` | Read package versions from the Resolved Manifest for CMake package checks. |
| `scripts/build_stack.py` | Artifact-only consumer orchestration; source-delivered components are accepted only under the explicit developer/CI opt-in. |
| `scripts/check_boundaries.py` | Source-boundary guard plus architecture unit tests and compiler-resolved include audit. |
| `scripts/check_include_graph.py` | Trace compiler-resolved headers from `compile_commands.json`; reject private component source/build headers. |
| `src/integration/gui_sdl.c` | CDIN-owned Backend/Frontend Protocol transport and GUI-SDL process lifecycle composition. |
| `scripts/tui_pty_smoke.py` | Exercise the experimental POSIX TUI through a real pseudo-terminal. |
| `scripts/assert_cli.py` | Executable-level CLI output and exit-status check. |
| `scripts/package.py` | Source archive creation. |
| `pipeline.toml` | Shared local/CI task graph. |
| `psx.yml` | Repository structure rules. |
| `.gix/config` | Branch-flow configuration. |
| `tests/e2e/` | Executable and product E2E scope, including gaps. |
| `tests/bench/` | Resource and soak benchmark plan. |
| `docs/` | Architecture, user and contributor documentation. |

Registry prepares immutable component source units under `.deps/registry-workspace-<profile>/`. A private build staging copy is materialized under `.deps/src/`; installed build dependencies are under `.deps/install/`. All are generated and ignored. They are not copied into `src/`.

## 2. Prerequisites

The Composition Root build needs a C11 compiler and linker, CMake 3.22 or newer, Make, `pkg-config`, PUC Lua 5.4 development files and Python 3.11 or newer. The normal consumer path is designed not to require Git or Go: Registry and component packages are acquired as pinned Release artifacts. Git and Go 1.27.3 or newer are required only by the explicit hybrid developer/CI source path (`make registry-dev`, `make stack-dev`, or `make stack-gui-dev`).

### GNU/Linux

On Debian or Ubuntu:

```sh
sudo apt-get update
sudo apt-get install build-essential cmake make pkg-config \
  liblua5.4-dev python3 python3-pip

# Only for the explicit hybrid developer/CI source-build path:
sudo apt-get install git golang
```

### macOS

Install Xcode Command Line Tools, Homebrew and the build dependencies:

```sh
xcode-select --install
brew install cmake make pkg-config lua@5.4
export PATH="$(brew --prefix lua@5.4)/bin:$PATH"
export PKG_CONFIG_PATH="$(brew --prefix lua@5.4)/lib/pkgconfig:$PKG_CONFIG_PATH"
```

### Windows

Use the MSYS2 **UCRT64** environment. Install the MinGW-w64 toolchain, CMake, Make, pkgconf, Lua 5.4, Python and Python pip from the UCRT64 repository. Git and Go are needed only for the explicit developer source-build targets:

```sh
pacman -S --needed base-devel mingw-w64-ucrt-x86_64-toolchain \
  mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-pkgconf \
  mingw-w64-ucrt-x86_64-lua54 mingw-w64-ucrt-x86_64-python \
  mingw-w64-ucrt-x86_64-python-pip

# Only for the explicit hybrid developer/CI source-build path:
pacman -S --needed git mingw-w64-ucrt-x86_64-go
```

Use the `lua54` package rather than the unversioned `lua` package. The CI build selects `/ucrt64/include/lua5.4` and `/ucrt64/lib/liblua5.4.dll.a` explicitly so Lua 5.5 cannot be selected accidentally. The normal Registry binary bootstrap does not require Go. Install the UCRT64 Go package only when using the explicit Registry source-build targets. MSVC is not currently a verified build target.

### WSL

When the checkout is on a Windows-mounted drive such as `/mnt/d/code/cdin`, keep the source tree and `.git` there and redirect generated build state to the WSL Linux filesystem with `CDIN_WORK_ROOT`:

```sh
cd /mnt/d/code/cdin
export CDIN_WORK_ROOT="$HOME/.cache/cdin-work"
make install
```

CDIN then keeps the Registry workspace, SDK/component caches, install prefix, CMake build trees and generated distributions under `$CDIN_WORK_ROOT`; source files and Git metadata remain in the original checkout. The override must be an absolute path outside the source checkout. Unset it to return to the historical repository-local `.deps`, `build` and `dist` layout. This avoids invoking Registry's Linux `renameat2(RENAME_NOREPLACE)` publisher on DrvFS without weakening its atomic no-overwrite guarantee. Generic Registry DrvFS compatibility remains tracked in [Registry #82](https://github.com/cdin-editor/registry/issues/82).

## 3. Resolve, build and test the component stack

There are two intentionally separate paths.

**Normal consumer path (artifact-only):**

```sh
make install
# or choose the GUI-SDL profile:
CDIN_FRONTEND_VARIANT=gui-sdl make install
```

This path does not clone component repositories or build component sources. Registry resolves only the published, digest-pinned artifacts; CDIN stages their verified packages and builds the Composition Root. Merged `main` still consumes Runtime 1.0.0. Beta candidate [PR #162](https://github.com/cdin-editor/cdin/pull/162) updates the static Catalog and `deps.lock` to the immutable Runtime 1.1.0 metadata asset/digest; its exact-head Product Acceptance has created ten jobs, but all are queued and no pass is claimed. The candidate sets CMake's numeric project base to `0.3.0` and passes full `CDIN_PRODUCT_VERSION=0.3.0-beta.1` through the build and packaging path. The normal consumer path still fails closed on missing/mismatched assets and never silently falls back to source delivery.

**Current hybrid developer/CI path:**

```sh
make stack-dev
make stack-gui-dev
```

The developer targets build/test the pinned Registry source and explicitly allow source delivery for components whose package Releases are not published yet.

The current `main` consumer profile reuses Kernel 1.2.3 plus logger C API 0.1.0, Runtime 1.0.0, Backend 1.2.2, Frontend Core/TUI/GUI-SDL 1.2.2, Registry 1.0.1 and (GUI-SDL only) SDL3 SDK 3.4.16. Beta candidate PR #162 changes only the product Catalog's Runtime pin to immutable v1.1.0; package version 1.1.0 remains separate from Host API/Extension Contract 1.0.0. The Beta candidate uses project base `0.3.0` and full product version `0.3.0-beta.1`. The normal `make install` path resolves and stages exact artifacts; it builds only the CDIN Composition Root.

The explicit `*-dev` targets remain for contributors and CI that need a Registry source build or deliberate source-delivery overrides. They are separate from normal consumer installation; do not infer missing artifact publication from their continued existence.

CDIN #122 remains open only for final cold/warm/offline full-install acceptance across all targets/profiles and proof that the normal path remains source-free. CDIN #121 remains open for its complete no-Git/no-Go bootstrap and WSL-specific checks.

The Product Definition and Resolved Manifest, not `deps.lock`, are authoritative for component versions and source revisions. `deps.lock` retains non-component dependency pins and the exact Registry Release pin. See [Registry integration](development/registry.md).

To prepare a Registry workspace without compiling the stack:

```sh
make deps
make registry
```

Choose the Frontend variant with:

```sh
CDIN_FRONTEND_VARIANT=tui make registry
CDIN_FRONTEND_VARIANT=gui-sdl make registry
make stack-gui
```

On Windows PowerShell, the same Makefile entry point selects native `python`. With native Windows CPython, the Kernel SDK installer passes native absolute Windows paths to PowerShell and does not require `cygpath`. The Registry artifact selector also requires `MSYSTEM=UCRT64`; adding MSYS2 binaries to `PATH` alone does not set this environment marker. For a standard MSYS2 installation, initialize the PowerShell session before running `make registry`, `make build` or `make install`:

```powershell
$env:MSYSTEM = "UCRT64"
$env:PATH = "C:\msys64\ucrt64\bin;C:\msys64\usr\bin;$env:PATH"
```

Adjust `C:\msys64` if MSYS2 is installed elsewhere, and ensure the UCRT64 compiler, CMake, Make, pkgconf and Lua 5.4 tools are actually installed in that environment. The MSYS2 UCRT64 terminal sets `MSYSTEM` automatically. When invoking MSYS2 Python from a POSIX-path environment, `cygpath` must be available (normally through MSYS2 `usr/bin`). When your Python installation is exposed only through the Python launcher, use `make PYTHON="py -3" install`.

Registry source builds honor `CDIN_GOPROXY`. The default is `https://proxy.golang.org,direct`, so a broken inherited `GOPROXY` setting such as an unreliable third-party mirror does not silently break the pinned Go toolchain download. The normal binary bootstrap does not invoke Go. For a private mirror used by the developer source-build path, set `CDIN_GOPROXY` explicitly.

Registry refuses to overwrite an existing workspace or replay destination. Remove the generated `.deps/registry-workspace-<profile>` and `.deps/registry-replay-<profile>` directories (or use `make clean`) before preparing the same profile again.

## 4. Local task graph

Install the pinned developer tools:

```sh
python3 -m pip install \
  "git+https://github.com/m-mdy-m/pipeline.git@79169afc4f9f74ee46c52be2bf6974f8544c7db1"

go install github.com/m-mdy-m/psx/cmd/psx@e4f12e85725e1ebd44c7f3a4e18fcbaa893b30df
go install github.com/m-mdy-m/gix/cmd/gix@9f0867923177cef3cd36d980cc2b356a35bee507
```

Then run:

```sh
psx check
gix doctor
pipeline run check
```

For a release candidate, use `pipeline run pre-release`. This task depends on the complete `check` graph, reproducible `package`, Registry bootstrap/artifact tests, SDL3 source-safety tests and dedicated pre-release manifest tests. It verifies the exact Registry component/variant graph, Kernel/logger/Lua environment-provider contracts, immutable source and selected-artifact provenance, Catalog/release metadata identities and the source archive checksum before writing `dist/cdin-pre-release.json`. The report preserves the selected artifact descriptors and does not claim that a source snapshot is an installable application.

The GitHub development pre-release workflow runs after each successful pushed-commit CI run, creates a unique `v0.0.0-dev.<run-number>` tag for that exact verified commit and invokes the reusable source-release publisher in the same trusted workflow run. It publishes a source-only snapshot; it does not depend on a tag-push event starting a second workflow. A pushed `v*` version tag uses the separate tag-backed release workflow, which requires the exact tagged commit to be reachable from `main`, re-runs CI for that commit and extracts the matching Keep a Changelog section. Tag creation and Release publication use the calling jobs' scoped `GITHUB_TOKEN`: `contents: write` for tags and Releases, and `actions: read` plus `contents: write` for the separate rolling product publisher. The rolling `latest` channel is independent and requires a successful Product Acceptance workflow on `main`; ordinary CI/build smoke cannot publish an application. No `CDIN_RELEASE_TOKEN` secret is required for the normal same-repository path. The reusable Pipeline publisher retains an optional token override for organizations that enforce stricter token policies. The source-only pre-release is not an application installer.

Pipeline is the standard local/CI entry point. Its tasks are declared in `pipeline.toml`; GitHub Actions should set up the native toolchain and invoke Pipeline rather than implement a second build graph.

For a faster iteration after all components are installed, use CMake directly:

```sh
cmake -S . -B "${CDIN_WORK_ROOT:-$PWD}/build/standalone" \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_INSTALL_PREFIX="${CDIN_WORK_ROOT:-$PWD}/.deps/install" \
  -DCDIN_RUNTIME_SOURCE_DIR="${CDIN_WORK_ROOT:-$PWD}/.deps/src/runtime" \
  -DCDIN_REGISTRY_WORKSPACE="${CDIN_WORK_ROOT:-$PWD}/.deps/registry-workspace-tui" \
  -DCDIN_REGISTRY_PROFILE=tui \
  -DCDIN_BACKEND_PACKAGE_VERSION="$(python3 scripts/registry_version.py backend)" \
  -DCDIN_FRONTEND_PACKAGE_VERSION="$(python3 scripts/registry_version.py frontend --variant tui)" \
  -DCDIN_ENABLE_GUI_SDL=OFF
cmake --build "${CDIN_WORK_ROOT:-$PWD}/build/standalone" --parallel
ctest --test-dir "${CDIN_WORK_ROOT:-$PWD}/build/standalone" --output-on-failure
```

This does not rebuild or retest the pinned component repositories. Use `make stack` or `pipeline run check` before treating a change as integration-verified.

## 5. What the tests cover

The root CTest suite checks CLI help/version, invalid/missing values and fail-closed modes. The headless integration test uses the public Frontend session API to negotiate, attach, verify the initial snapshot/flush/ACK and resize, then create/edit/paste/undo/redo/save/close/open and compare exact bytes through the real Backend/Runtime/Kernel stack. The TUI Product Definition runs the headless and POSIX TUI/PTY coverage without SDL. The GUI-SDL Product Definition resolves the TUI base plus GUI-SDL adapter and runs `cdin_gui_sdl_live_session_smoke` with SDL dummy video, deterministic text input, Runtime Ctrl+S and exact-byte save.

The file-fixture smoke covers NUL, invalid UTF-8, BOM, LF-only and mixed CRLF/LF/CR data. The filesystem-failure smoke covers missing-file read, failed atomic save, preservation of in-memory bytes and successful recovery.

The TUI PTY smoke exercises the opt-in experimental TUI, rendered input, signal/resize handling and terminal restoration. Both product profiles run in the full five-target Linux/macOS/Windows matrix; the sanitizer job runs the GUI-SDL superset profile, including the TUI fallback. CDIN main's merged artifact-first candidate passed exact-head Native CI 11/11 in [run 47574944523](https://github.com/cdin-editor/cdin/actions/runs/47574944523) and Installed Product Acceptance 10/10 in [run 47574944471](https://github.com/cdin-editor/cdin/actions/runs/47574944471). The later live IME/PaneTree integration PR #153 also passed its exact-head 11/11 matrix in [run 47617454200](https://github.com/cdin-editor/cdin/actions/runs/47617454200) and is merged. The separate warm/offline second-install gate is being added in PR #155 and must pass before #121/#122 are closed.

See [E2E verification](../tests/e2e/README.md) for per-platform evidence and remaining scenarios.

## 6. Sanitizers and resource testing

The CI workflow has an Ubuntu full-stack ASan/UBSan job with leak detection. The merged CDIN artifact-first implementation passed this gate in [run 47574944523](https://github.com/cdin-editor/cdin/actions/runs/47574944523); the merged live IME/PaneTree integration passed it again in [run 47617454200](https://github.com/cdin-editor/cdin/actions/runs/47617454200). These exact-head results supersede the earlier PTY failure snapshots below; those older failures remain historical evidence, not current status.

A CDIN process memory benchmark and long-running soak test are not implemented. The real headless document workflow is integration coverage, not a performance measurement. See [Resource and soak benchmarks](../tests/bench/README.md). Do not treat queue capacity or a short smoke as memory measurement.

## 7. Publishing or selecting a component release

Component maintainers own their `registry/releases/*.json` documents. A release metadata document must declare the stable component/variant identity, SemVer package version, dependencies, contract declarations and full immutable source commit. Publish metadata at an immutable URL and calculate SHA-256 over the exact bytes.

The Catalog Index publisher adds an entry with the metadata URI and digest. CDIN changes its Product Definition or Catalog Index input only after checking the component release and its compatibility evidence. Never add a component source revision to `deps.lock` or let CDIN independently discover a release.

After a selection change:

1. Validate the Product Definition and Catalog Index with the pinned Registry.
2. Run resolve, prepare, manifest verify and replay.
3. Build and test the complete product from the prepared workspace.
4. Update the dependency matrix, Registry documentation and traceability evidence.
5. Keep old Manifests immutable for reproducibility.

Do not use a floating branch, invent a package version or update a published metadata document in place.

## 8. C code and resource ownership

New native code uses C11 and the warning set in the root CMake configuration: `-Wall -Wextra -Wshadow -Wconversion -Wstrict-prototypes -Wformat=2 -Wpedantic -Werror` (or the MSVC equivalent).

Keep Composition Root code small. A resource created by CDIN must have one cleanup path. Preserve the logger callback's context until Backend has been destroyed. Do not add document, session, queue or rendering state here. Use the compiler-resolved include audit alongside source-level boundary checks; neither replaces component ownership review.

## 9. Git and pull requests

The active branch is `feature/complete-composition-root-rewrite`. Use Gix according to `.gix/config`. Keep commits focused and descriptive. Do not force-push or merge the PR without explicit authorization.

Before submitting a change, record the actual commands run and their results. List unavailable platform checks, benchmarks and workflows as `NOT RUN`, with a reason.


## Beta candidate version identity

The next intended installable release is `v0.3.0-beta.1`, not `v1.0.0-beta` or `v0.1.0-beta`. The current `main` branch remains at project version `0.2.0`; Beta PR #162 moves the CMake numeric base to `0.3.0`. The full prerelease version is carried separately using `CDIN_PRODUCT_VERSION`:

- branch/developer builds default to `cdin 0.3.0`;
- the `release/**` Beta candidate build sets `CDIN_PRODUCT_VERSION=0.3.0-beta.1`;
- the CLI `--version`, installed archive filename and machine-readable distribution manifest must all report the same full version.

The configure helper and pinned-stack builder validate SemVer and reject numeric prerelease identifiers with leading zeroes. A Beta tag must not be created until exact-head Product Acceptance and the versioned artifact publisher are ready.

## Product Acceptance concurrency and offline environment

Product Acceptance must create exactly ten installed-product jobs: five supported targets multiplied by TUI and GUI-SDL. It uses a static Bash shell and lets the MSYS2 setup action initialize UCRT64 on Windows. Offline verification sets the uppercase proxy variables only (`HTTP_PROXY`, `HTTPS_PROXY`, `ALL_PROXY`, `NO_PROXY`); do not add lowercase aliases in the same step because names collide on case-insensitive Windows environments. Each run has its own concurrency identity; only obsolete pull-request revisions may cancel older PR matrices.

A queued ten-job matrix is not a pass. Require all ten jobs to complete and their artifacts to verify before reporting installed-product acceptance.


### Producing the final Beta artifact set

The Product Acceptance run on the release-branch PR is a **pre-merge gate only**. Do not promote its artifacts. Once the PR is merged and the exact accepted commit is on `main`, manually dispatch **Product Acceptance** from that `main` ref with:

```text
product_version = 0.3.0-beta.1
```

That run builds and verifies the ten installed-product bundles with the full Beta version embedded in the CLI, archive filenames and distribution manifests. Record its run ID, attempt and exact source SHA. The immutable `v0.3.0-beta.1` tag must then point to the same SHA, and Pipeline #41 promotes only that exact successful workflow-dispatch run. The ordinary push-to-`main` matrix uses the numeric project version and is not the final Beta artifact set.
