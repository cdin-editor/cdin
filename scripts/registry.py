#!/usr/bin/env python3
"""Resolve, prepare, verify and replay the immutable CDIN component workspace."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import platform
import re
import shutil
import subprocess
import sys
import tempfile
import tomllib
from pathlib import Path

try:
    from .build_paths import build_root, deps_root
    from .registry_artifact import acquire_registry_artifact
except ImportError:  # Direct execution: scripts/ is sys.path[0].
    from build_paths import build_root, deps_root
    from registry_artifact import acquire_registry_artifact

ROOT = Path(__file__).resolve().parents[1]
LOCK = ROOT / "deps.lock"
REGISTRY_SOURCE = deps_root(ROOT) / "tools" / "registry"
REGISTRY_CATALOG = ROOT / "registry" / "catalog-index.json"
REGISTRY_BUILD = build_root(ROOT) / "tools"
WORKSPACE_ROOT = deps_root(ROOT)
# Keep Registry's private metadata/API cache separate from the executable
# distribution cache: Registry secures its cache tree recursively.
REGISTRY_CACHE = WORKSPACE_ROOT / "cache" / "registry"
REGISTRY_METADATA_CACHE = WORKSPACE_ROOT / "cache" / "registry-metadata"


def run(
    command: list[str], *, cwd: Path = ROOT, env: dict[str, str] | None = None
) -> None:
    print("+", " ".join(command), flush=True)
    subprocess.run(command, cwd=cwd, env=env, check=True)


def registry_go_environment() -> dict[str, str]:
    """Use the canonical Go proxy by default, with an explicit local override.

    The Registry module pins its Go toolchain in go.mod. Go downloads that
    toolchain through GOPROXY, so inheriting an unreliable third-party proxy
    can make an otherwise valid Registry build fail before tests start.
    """
    environment = os.environ.copy()
    environment["GOPROXY"] = os.environ.get(
        "CDIN_GOPROXY", "https://proxy.golang.org,direct"
    )
    environment.setdefault("GOTOOLCHAIN", "auto")
    return environment


def run_registry_go(command: list[str]) -> None:
    try:
        run(command, cwd=REGISTRY_SOURCE, env=registry_go_environment())
    except subprocess.CalledProcessError as error:
        raise RuntimeError(
            "Registry Go command failed. The pinned Go toolchain is selected "
            "from go.mod; check network access to proxy.golang.org or set "
            "CDIN_GOPROXY to a reachable Go module proxy."
        ) from error


def profile_name(value: str) -> str:
    if value not in {"tui", "gui-sdl"}:
        raise ValueError(f"unsupported Frontend variant: {value}")
    return value


def load_lock() -> dict:
    return tomllib.loads(LOCK.read_text(encoding="utf-8"))



def verify_product_catalog() -> Path:
    """Verify CDIN's immutable product Catalog before invoking Registry."""
    pin = load_lock().get("tooling", {}).get("cdin_catalog", {})
    relative_path = pin.get("path")
    expected_sha256 = pin.get("sha256")
    if relative_path != "registry/catalog-index.json":
        raise RuntimeError("deps.lock must pin the CDIN product Catalog at registry/catalog-index.json")
    if not isinstance(expected_sha256, str) or re.fullmatch(r"[0-9a-f]{64}", expected_sha256) is None:
        raise RuntimeError("deps.lock CDIN product Catalog SHA-256 pin is invalid")
    catalog = ROOT / relative_path
    if catalog.is_symlink() or not catalog.is_file():
        raise RuntimeError(f"pinned CDIN product Catalog is missing or unsafe: {catalog}")
    if not catalog.resolve(strict=True).is_relative_to(ROOT.resolve()):
        raise RuntimeError("pinned CDIN product Catalog resolves outside the repository")
    data = catalog.read_bytes()
    if not data or len(data) > 8 * 1024 * 1024:
        raise RuntimeError("pinned CDIN product Catalog is empty or exceeds the 8 MiB limit")
    actual_sha256 = hashlib.sha256(data).hexdigest()
    if actual_sha256 != expected_sha256:
        raise RuntimeError("CDIN product Catalog SHA-256 mismatch")
    document = json.loads(data)
    if document.get("catalog_id") != "cdin-components" or not isinstance(document.get("entries"), list):
        raise RuntimeError("pinned CDIN product Catalog must contain the cdin-components entries model")
    if "release_sources" in document:
        raise RuntimeError("CDIN product Catalog must use immutable entries, not GitHub Release discovery")
    return catalog


def registry_pin(*, development: bool = False) -> tuple[str, str]:
    entry = load_lock()["tooling"]["registry"]
    if development:
        entry = entry.get("development")
        if not isinstance(entry, dict):
            raise RuntimeError("deps.lock is missing the exact Registry development source pin")
    return entry["repository"], entry["revision"]


def checkout_registry(*, development: bool = False) -> None:
    repository, revision = registry_pin(development=development)
    REGISTRY_SOURCE.parent.mkdir(parents=True, exist_ok=True)
    if not REGISTRY_SOURCE.exists():
        run(["git", "clone", "--no-checkout", repository, str(REGISTRY_SOURCE)])
    run(["git", "-C", str(REGISTRY_SOURCE), "fetch", "--depth", "1", "origin", revision])
    run(["git", "-C", str(REGISTRY_SOURCE), "checkout", "--detach", "--force", revision])
    actual = subprocess.check_output(
        ["git", "-C", str(REGISTRY_SOURCE), "rev-parse", "HEAD"], text=True
    ).strip()
    if actual != revision:
        raise RuntimeError(f"Registry source pin mismatch: expected {revision}, found {actual}")


def registry_source_build_ldflags(version: str, revision: str) -> str:
    """Bind a source-built Registry CLI to the exact locked release identity."""
    if re.fullmatch(
        r"(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)"
        r"(?:-(?:dev(?:\.[0-9]+)?|(?:alpha|beta|rc)\.[0-9]+))?",
        version,
    ) is None:
        raise RuntimeError(f"pinned Registry source version is not valid SemVer: {version!r}")
    if re.fullmatch(r"[0-9a-f]{40}", revision) is None:
        raise RuntimeError("pinned Registry source revision must be a full lowercase commit SHA")
    return (
        "-X github.com/cdin-editor/registry/internal/buildinfo.Version="
        + version
        + " -X github.com/cdin-editor/registry/internal/buildinfo.Commit="
        + revision
    )


def build_registry(
    *,
    run_tests: bool = True,
    source_build: bool = False,
    offline: bool = False,
) -> Path:
    if not source_build:
        pin = load_lock()["tooling"]["registry"]
        binary, release_catalog = acquire_registry_artifact(
            pin,
            cache_root=REGISTRY_CACHE,
            offline=offline,
        )
        print(f"Verified Registry executable: {binary}", flush=True)
        print(f"Verified Registry release-bundle Catalog: {release_catalog}", flush=True)
        return binary

    if shutil.which("git") is None or shutil.which("go") is None:
        raise RuntimeError(
            "Registry source builds are developer-only and require Git and Go 1.27.3 or newer"
        )
    development_pin = load_lock()["tooling"]["registry"]["development"]
    _, revision = registry_pin(development=True)
    version = development_pin.get("version")
    if not isinstance(version, str):
        raise RuntimeError("deps.lock Registry development pin is missing its SemVer version")
    ldflags = registry_source_build_ldflags(version, revision)
    if run_tests or not REGISTRY_SOURCE.exists():
        checkout_registry(development=True)
    else:
        actual = subprocess.check_output(
            ["git", "-C", str(REGISTRY_SOURCE), "rev-parse", "HEAD"], text=True
        ).strip()
        if actual != revision:
            checkout_registry(development=True)
    if run_tests:
        run_registry_go(["go", "test", "./..."])
    REGISTRY_BUILD.mkdir(parents=True, exist_ok=True)
    binary = REGISTRY_BUILD / ("registry.exe" if os.name == "nt" else "registry")
    stamp = REGISTRY_BUILD / "registry-source.sha"
    stamp_value = revision + "\n" + version + "\n"
    if (
        run_tests
        or not binary.is_file()
        or not stamp.is_file()
        or stamp.read_text(encoding="utf-8") != stamp_value
    ):
        run_registry_go([
            "go", "build", "-trimpath", "-ldflags", ldflags,
            "-o", str(binary), "./cmd/registry",
        ])
        stamp.write_text(stamp_value, encoding="utf-8")
    return binary


def paths(profile: str) -> tuple[Path, Path, Path]:
    product = ROOT / "registry" / f"product-definition.{profile}.yaml"
    workspace = WORKSPACE_ROOT / f"registry-workspace-{profile}"
    replay = WORKSPACE_ROOT / f"registry-replay-{profile}"
    return product, workspace, replay


def detect_target_tuple(
    *,
    system: str | None = None,
    machine: str | None = None,
    libc: tuple[str, str] | None = None,
    mac_version: str | None = None,
    msystem: str | None = None,
) -> dict[str, str]:
    """Return the exact ABI tuple supported by the published CDIN packages."""
    system = system or platform.system()
    machine = (machine or platform.machine()).strip().lower()
    architecture = {
        "amd64": "x86_64",
        "x86_64": "x86_64",
        "x64": "x86_64",
        "aarch64": "arm64",
        "arm64": "arm64",
    }.get(machine)
    if architecture is None:
        raise RuntimeError(f"unsupported Registry artifact architecture: {machine!r}")

    normalized_system = system.strip().lower()
    if normalized_system == "linux":
        libc = libc or platform.libc_ver()
        libc_name, libc_version = libc
        if libc_name.lower() not in {"glibc", "gnu libc"}:
            raise RuntimeError(
                f"unsupported Linux C runtime {libc_name!r}; CDIN artifacts require glibc >= 2.39"
            )
        match = re.match(r"^(\d+)\.(\d+)", libc_version)
        if not match:
            raise RuntimeError(f"cannot determine Linux glibc version: {libc_version or 'unknown'}")
        detected_glibc = tuple(map(int, match.groups()))
        if detected_glibc != (2, 39):
            raise RuntimeError(
                f"CDIN Linux distributions must be built against the pinned glibc 2.39 baseline; "
                f"this host provides {libc_version or 'unknown'}. Use an Ubuntu 24.04 build runner."
            )
        return {"os": "linux", "architecture": architecture, "abi": "gnu-glibc-2.39"}

    if normalized_system in {"darwin", "macos"}:
        mac_version = mac_version if mac_version is not None else platform.mac_ver()[0]
        match = re.match(r"^(\d+)(?:\.(\d+))?", mac_version)
        if not match or int(match.group(1)) < 15:
            raise RuntimeError(
                f"macOS {mac_version or 'unknown'} is older than the supported macOS 15 baseline"
            )
        return {"os": "darwin", "architecture": architecture, "abi": "macos-15"}

    if normalized_system in {"windows", "win32"}:
        if architecture != "x86_64":
            raise RuntimeError("CDIN currently publishes only Windows x86_64 UCRT64 packages")
        msystem = msystem if msystem is not None else os.environ.get("MSYSTEM", "")
        if msystem.upper() != "UCRT64":
            raise RuntimeError(
                "Windows package staging requires the MSYS2 UCRT64 environment (MSYSTEM=UCRT64)"
            )
        return {"os": "windows", "architecture": "x86_64", "abi": "windows-ucrt64"}

    raise RuntimeError(f"unsupported Registry artifact operating system: {system!r}")


def create_effective_product_definition(
    source: Path,
    destination: Path,
    target: dict[str, str],
    *,
    delivery_mode: str,
) -> Path:
    """Create a private host-specific Product Definition copy for resolution."""
    content = source.read_text(encoding="utf-8")
    if re.search(r"(?m)^resolution\s*:", content):
        raise RuntimeError(f"checked-in Product Definition already declares resolution: {source}")
    content, substitutions = re.subn(
        r'''(?m)^schema_version:\s*["']?1\.0\.0["']?\s*$''',
        'schema_version: "1.1.0"',
        content,
        count=1,
    )
    if substitutions != 1:
        raise RuntimeError(f"unsupported Product Definition schema version in {source}")
    if delivery_mode not in {"artifact", "artifact-or-source"}:
        raise RuntimeError(f"unsupported Product Definition delivery mode: {delivery_mode}")
    content = content.rstrip() + (
        "\n\nresolution:\n"
        f"  delivery_mode: {delivery_mode}\n"
        "  target:\n"
        f"    os: {target['os']}\n"
        f"    architecture: {target['architecture']}\n"
        f"    abi: {target['abi']}\n"
    )
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_text(content, encoding="utf-8", newline="\n")
    return destination


def verify_backend_artifact(
    backend: dict,
    workspace: Path,
    target: dict[str, str],
) -> Path:
    """Validate the selected Backend package without pinning a package release number.

    Registry owns SemVer/dependency/contract selection. CDIN validates that the
    selected Manifest entry is an immutable target-native Backend package with
    the expected public package layout; a new compatible Backend release must
    not require a source-code edit to this composition root.
    """
    version = backend.get("version")
    if not isinstance(version, str) or not version:
        raise RuntimeError("Registry Manifest is missing the selected Backend version")
    if backend.get("delivery") != "artifact":
        raise RuntimeError(
            f"CDIN requires Backend {version} as a verified Registry artifact; "
            "refusing a silent source fallback"
        )
    selected_artifact = backend.get("selected_artifact")
    if not isinstance(selected_artifact, dict):
        raise RuntimeError("Registry Manifest is missing Backend's selected artifact")
    if selected_artifact.get("kind") != "native-development-package":
        raise RuntimeError("Backend selected artifact is not a native development package")
    if selected_artifact.get("layout") != "cmake-prefix-v1":
        raise RuntimeError("Backend package does not declare the cmake-prefix-v1 layout")
    if selected_artifact.get("target") != target:
        raise RuntimeError(
            f"Backend artifact target {selected_artifact.get('target')} does not match host {target}"
        )
    expected_path = "components/backend/default/package"
    if selected_artifact.get("workspace_path") != expected_path:
        raise RuntimeError("Backend package workspace path is not canonical")
    backend_package = workspace / expected_path
    if backend_package.is_symlink() or not backend_package.is_dir():
        raise RuntimeError(f"Registry Backend package is missing or unsafe: {backend_package}")
    return backend_package


def expected_frontend_variants(
    profile: str,
    components: list[dict],
) -> set[str]:
    """Return the resolved Frontend dependency closure for one product profile.

    Manifest v1.1 can represent a mixed product delivery set while each
    Frontend variant is artifact-delivered. Detect shared Core from the
    selected Frontend entries themselves, not a product-wide delivery flag.
    """
    if profile not in {"tui", "gui-sdl"}:
        raise ValueError(f"unsupported Frontend product profile: {profile}")
    required = {"tui"} if profile == "tui" else {"tui", "gui-sdl"}
    frontend_entries = [
        item for item in components
        if item.get("component_id") == "frontend"
    ]
    artifact_delivery = any(
        item.get("delivery") == "artifact"
        or isinstance(item.get("selected_artifact"), dict)
        for item in frontend_entries
    )
    return required | ({"core"} if artifact_delivery else set())


def verify_workspace(
    binary: Path,
    profile: str,
    target: dict[str, str],
    *,
    developer_source_components: bool,
    workspace: Path | None = None,
) -> None:
    if workspace is None:
        _, workspace, _ = paths(profile)
    manifest_path = workspace / "registry-manifest.json"
    if not manifest_path.is_file():
        raise RuntimeError(f"Registry workspace is missing: {manifest_path}")
    run([str(binary), "manifest", "verify", "--input", str(manifest_path)])
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    required = {"runtime", "backend", "frontend"}
    selected = {item["component_id"] for item in manifest["components"]}
    if selected != required:
        raise RuntimeError(f"Registry selected {sorted(selected)}, expected {sorted(required)}")
    frontend_variants = {
        item["variant"] for item in manifest["components"]
        if item["component_id"] == "frontend"
    }
    expected_variants = expected_frontend_variants(profile, manifest["components"])
    if frontend_variants != expected_variants:
        raise RuntimeError(
            f"Registry selected Frontend variants {sorted(frontend_variants)}, "
            f"expected {sorted(expected_variants)}"
        )

    by_key = {
        (item["component_id"], item["variant"]): item
        for item in manifest["components"]
    }
    backend = by_key[("backend", "default")]
    verify_backend_artifact(backend, workspace, target)

    for key, component in by_key.items():
        if key[0] == "backend":
            continue

        delivery = component.get("delivery", "source")
        if delivery == "source":
            if not developer_source_components:
                raise RuntimeError(
                    f"normal CDIN installation requires a published artifact for {key}; "
                    "source fallback is disabled. Use the explicit developer source mode only "
                    "for contribution/CI validation."
                )
            units = component.get("source_units", [])
            if len(units) != 1:
                raise RuntimeError(f"CDIN developer adapter expects one source unit for {key}")
            for source in units:
                materialized = workspace / source["workspace_path"]
                if not materialized.is_dir():
                    raise RuntimeError(f"Registry source unit is missing: {materialized}")
            continue

        if delivery != "artifact":
            raise RuntimeError(f"Registry selected an unsupported delivery mode for {key}: {delivery}")
        artifact = component.get("selected_artifact")
        if not isinstance(artifact, dict):
            raise RuntimeError(f"Registry Manifest is missing the selected artifact for {key}")
        expected_path = f"components/{key[0]}/{key[1]}/package"
        if artifact.get("workspace_path") != expected_path:
            raise RuntimeError(f"Registry artifact workspace path is not canonical for {key}")
        package = workspace / expected_path
        if not package.is_dir():
            raise RuntimeError(f"Registry artifact package is missing for {key}: {package}")
        if artifact.get("kind") == "native-development-package":
            if artifact.get("target") != target:
                raise RuntimeError(f"native artifact target does not match the CDIN host for {key}")



def registry_prepare_command(
    binary: Path,
    product: Path,
    catalog: Path,
    workspace: Path,
    *,
    cache_dir: Path | None = None,
    offline: bool = False,
) -> list[str]:
    """Build one cached Registry prepare invocation for a product workspace.

    Offline mode is passed to Registry itself, not just the executable
    bootstrap. This makes its Catalog metadata and artifact fetchers enforce
    exact-pin cache-only access during a complete consumer installation.
    """
    cache_root = REGISTRY_METADATA_CACHE if cache_dir is None else cache_dir
    command = [
        str(binary),
        "prepare",
        "--product", str(product),
        "--catalog", str(catalog),
        "--allow-host", "raw.githubusercontent.com",
        "--allow-host", "github.com",
        "--cache-dir", str(cache_root),
        "--output", str(workspace),
    ]
    if offline:
        command.append("--offline")
    return command


def registry_replay_command(
    binary: Path,
    manifest: Path,
    replay: Path,
    *,
    cache_dir: Path | None = None,
    offline: bool = False,
) -> list[str]:
    """Build one Manifest replay invocation using the same verified cache."""
    cache_root = REGISTRY_METADATA_CACHE if cache_dir is None else cache_dir
    command = [
        str(binary),
        "manifest", "replay",
        "--input", str(manifest),
        "--output", str(replay),
        "--allow-host", "github.com",
        "--cache-dir", str(cache_root),
    ]
    if offline:
        command.append("--offline")
    return command


def prepare(
    profile: str,
    binary: Path,
    *,
    developer_source_components: bool,
    offline: bool = False,
) -> None:
    source_product, workspace, replay = paths(profile)
    catalog = verify_product_catalog()
    if workspace.exists() or replay.exists():
        raise RuntimeError(
            f"Registry output already exists for {profile}; remove {workspace} and {replay} "
            "explicitly before preparing again"
        )
    target = detect_target_tuple()
    WORKSPACE_ROOT.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory(
        prefix=f"registry-product-{profile}-",
        dir=WORKSPACE_ROOT,
    ) as temporary:
        product = create_effective_product_definition(
            source_product,
            Path(temporary) / "product-definition.yaml",
            target,
            delivery_mode="artifact-or-source" if developer_source_components else "artifact",
        )
        run([str(binary), "validate", "product-definition", str(product)])
        run([str(binary), "validate", "catalog-index", str(catalog)])
        # Registry prepare performs Catalog loading, resolution and workspace
        # preparation in one operation. A separate resolve command repeats the
        # full public GitHub Release scan and doubles API traffic.
        run(registry_prepare_command(
            binary, product, catalog, workspace, offline=offline
        ))
        verify_workspace(
            binary,
            profile,
            target,
            developer_source_components=developer_source_components,
        )

        manifest_path = workspace / "registry-manifest.json"
        run(registry_replay_command(
            binary, manifest_path, replay, offline=offline
        ))
        replay_manifest = replay / "registry-manifest.json"
        run([str(binary), "manifest", "verify", "--input", str(replay_manifest)])
        original = manifest_path.read_bytes()
        replayed = replay_manifest.read_bytes()
        if original != replayed:
            raise RuntimeError("Registry replay produced a different Resolved Manifest")

        # Materialize only source-delivered components in the source build area.
        # Backend's verified package remains in the Registry workspace.
        source_root = deps_root(ROOT) / "src"
        source_root.mkdir(parents=True, exist_ok=True)
        for component in json.loads(original.decode("utf-8"))["components"]:
            component_id = component["component_id"]
            if component_id not in {"runtime", "backend", "frontend"}:
                continue
            if component.get("delivery") == "artifact":
                stale = source_root / component_id
                if stale.exists():
                    shutil.rmtree(stale)
                continue
            if component_id == "frontend" and component["variant"] != profile:
                continue
            units = component.get("source_units", [])
            if len(units) != 1:
                raise RuntimeError(
                    f"CDIN build adapter expects one source unit for {component_id}; "
                    "update the adapter explicitly for multi-source releases"
                )
            source_unit = units[0]
            source = workspace / source_unit["workspace_path"]
            destination = source_root / component_id
            if destination.exists():
                shutil.rmtree(destination)
            shutil.copytree(source, destination)
    resolved_components = json.loads(original.decode("utf-8"))["components"]
    backend_versions = [
        item["version"] for item in resolved_components
        if item["component_id"] == "backend" and item["variant"] == "default"
    ]
    if len(backend_versions) != 1:
        raise RuntimeError("Resolved Manifest does not contain exactly one Backend version")
    print(
        f"Registry workspace ready: {workspace} "
        f"(backend={backend_versions[0]}, target={target}, "
        f"developer_source_components={developer_source_components})",
        flush=True,
    )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--profile", choices=("tui", "gui-sdl"),
                        default=os.environ.get("CDIN_FRONTEND_VARIANT", "tui"))
    parser.add_argument("--verify-workspace", action="store_true",
                        help="verify an already prepared workspace without resolving again")
    parser.add_argument("--workspace", type=Path, default=None,
                        help="explicit Registry workspace directory to verify; defaults to the profile workspace")
    parser.add_argument("--source-build", action="store_true",
                        help="developer-only: clone, test and compile Registry from its pinned source")
    parser.add_argument(
        "--developer-source-components",
        action="store_true",
        help="developer/CI-only: allow source delivery for Runtime and Frontend when artifacts are not published",
    )
    parser.add_argument("--offline", action="store_true",
                        help="require verified caches for the Registry executable, metadata and artifact delivery; no source delivery")
    args = parser.parse_args()
    profile = profile_name(args.profile)
    offline = args.offline or os.environ.get("CDIN_OFFLINE", "").lower() in {"1", "true", "yes"}
    binary = build_registry(
        run_tests=not args.verify_workspace,
        source_build=args.source_build,
        offline=offline,
    )
    if args.verify_workspace:
        verify_workspace(
            binary,
            profile,
            detect_target_tuple(),
            developer_source_components=args.developer_source_components,
            workspace=args.workspace,
        )
    else:
        prepare(
            profile,
            binary,
            developer_source_components=args.developer_source_components,
            offline=offline,
        )
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, RuntimeError, subprocess.CalledProcessError, KeyError, ValueError) as error:
        print(f"registry: {error}", file=sys.stderr)
        raise SystemExit(1)
