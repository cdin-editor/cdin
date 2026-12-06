#!/usr/bin/env python3
"""Build and verify the pinned CDIN component stack in dependency order."""
from __future__ import annotations
import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
import hashlib
import json
import stat
import urllib.request
import tomllib
from pathlib import Path

try:
    from .build_paths import build_root, deps_root
    from .package_sdl3_sdk import safe_extract as safe_extract_sdl3_source
    from .sdl3_artifact import install_sdl3_sdk
except ImportError:  # Direct execution: scripts/ is sys.path[0].
    from build_paths import build_root, deps_root
    from package_sdl3_sdk import safe_extract as safe_extract_sdl3_source
    from sdl3_artifact import install_sdl3_sdk

ROOT = Path(__file__).resolve().parents[1]
DEPS = deps_root(ROOT) / "src"
PROFILE = "tui"
WORKSPACE = deps_root(ROOT) / "registry-workspace-tui"
PREFIX = deps_root(ROOT) / "install"
SDK_PREFIX = deps_root(ROOT) / "sdk"
BUILD = build_root(ROOT) / "stack"
LOCK = ROOT / "deps.lock"


PRODUCT_SEMVER = re.compile(
    r"^(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)"
    r"(?:-([0-9A-Za-z-]+(?:\.[0-9A-Za-z-]+)*))?"
    r"(?:\+([0-9A-Za-z-]+(?:\.[0-9A-Za-z-]+)*))?$"
)


def product_version_cmake_option(env: dict[str, str]) -> list[str]:
    """Pass the full release tag version to CDIN, without a leading Git tag v."""
    value = env.get("CDIN_PRODUCT_VERSION", "").strip()
    if not value:
        # A reused CMake build directory may still cache a previous prerelease.
        # Remove that override so CMake falls back to project(VERSION) again.
        return ["-UCDIN_PRODUCT_VERSION"]
    if value.startswith("v"):
        value = value[1:]
    match = PRODUCT_SEMVER.fullmatch(value)
    if match is None:
        raise RuntimeError(f"CDIN_PRODUCT_VERSION is not valid SemVer: {value!r}")
    prerelease = match.group(4)
    if prerelease and any(
        identifier.isdigit() and len(identifier) > 1 and identifier.startswith("0")
        for identifier in prerelease.split(".")
    ):
        raise RuntimeError(
            f"CDIN_PRODUCT_VERSION has a numeric prerelease identifier with a leading zero: {value!r}"
        )
    return [f"-DCDIN_PRODUCT_VERSION={value}"]


def run(command: list[str], *, cwd: Path = ROOT, env: dict[str, str] | None = None) -> None:
    print("+", " ".join(command), flush=True)
    subprocess.run(command, cwd=cwd, env=env, check=True)


def pkg_env(*, additional_prefixes: tuple[Path, ...] = ()) -> dict[str, str]:
    result = os.environ.copy()
    prefixes = [PREFIX, *additional_prefixes]
    pkgconfig = [
        str(path)
        for prefix in prefixes
        for path in (prefix / "lib" / "pkgconfig", prefix / "lib64" / "pkgconfig")
    ]
    current_pkgconfig = result.get("PKG_CONFIG_PATH")
    if current_pkgconfig:
        pkgconfig.append(current_pkgconfig)
    result["PKG_CONFIG_PATH"] = os.pathsep.join(pkgconfig)

    cmake_prefixes = [str(path) for path in prefixes]
    current_cmake_prefix = result.get("CMAKE_PREFIX_PATH")
    if current_cmake_prefix:
        cmake_prefixes.append(current_cmake_prefix)
    result["CMAKE_PREFIX_PATH"] = os.pathsep.join(cmake_prefixes)
    if os.name == "nt":
        # Windows does not use the executable's RPATH. The Kernel package
        # installs cdin_kernel.dll into PREFIX/bin, while CTest launches the
        # CDIN build-tree executable from BUILD/cdin. Make installed component
        # runtime DLLs discoverable for both CTest and the installed smoke test.
        runtime_dirs = [str(PREFIX / "bin"), str(PREFIX / "lib")]
        current_path = result.get("PATH")
        if current_path:
            runtime_dirs.append(current_path)
        result["PATH"] = os.pathsep.join(runtime_dirs)
    return result


def _stage_install_prefix(
    package: Path,
    prefix: Path,
    *,
    component: str,
    required_files: tuple[str, ...],
) -> None:
    """Merge one verified CMake install prefix without overwriting other SDKs."""
    try:
        info = package.lstat()
    except OSError as error:
        raise RuntimeError(f"{component} package is unavailable: {package}") from error
    if stat.S_ISLNK(info.st_mode) or not stat.S_ISDIR(info.st_mode):
        raise RuntimeError(f"{component} package root must be a real directory")

    for relative in required_files:
        path = package / relative
        if path.is_symlink() or not path.is_file():
            raise RuntimeError(f"{component} package is missing a regular required file: {relative}")

    prefix = Path(os.path.abspath(prefix))
    ancestor = prefix
    while ancestor != ancestor.parent:
        if ancestor.is_symlink():
            raise RuntimeError(f"{component} destination contains a symlink ancestor: {ancestor}")
        ancestor = ancestor.parent
    if prefix.exists() or prefix.is_symlink():
        prefix_info = prefix.lstat()
        if stat.S_ISLNK(prefix_info.st_mode) or not stat.S_ISDIR(prefix_info.st_mode):
            raise RuntimeError(f"{component} destination must be a real directory")
    else:
        prefix.mkdir(parents=True, exist_ok=False)

    package = Path(os.path.abspath(package))
    ancestor = package
    while ancestor != ancestor.parent:
        if ancestor.is_symlink():
            raise RuntimeError(f"{component} package contains a symlink ancestor: {ancestor}")
        ancestor = ancestor.parent

    source_files: list[Path] = []
    for top in ("include", "lib", "bin", "share"):
        source_root = package / top
        if not source_root.exists():
            continue
        if source_root.is_symlink() or not source_root.is_dir():
            raise RuntimeError(f"{component} package contains an unsafe prefix entry: {top}")
        for current, directories, files in os.walk(source_root, topdown=True, followlinks=False):
            current_path = Path(current)
            for name in list(directories):
                source_dir = current_path / name
                if source_dir.is_symlink() or not source_dir.is_dir():
                    raise RuntimeError(
                        f"{component} package contains a symlink/special directory: "
                        f"{source_dir.relative_to(package)}"
                    )
            for name in files:
                source_file = current_path / name
                file_info = source_file.lstat()
                if stat.S_ISLNK(file_info.st_mode) or not stat.S_ISREG(file_info.st_mode):
                    raise RuntimeError(
                        f"{component} package contains a symlink/special file: "
                        f"{source_file.relative_to(package)}"
                    )
                source_files.append(source_file)

    # Preflight the entire file set. Identical existing SDK files are reusable;
    # different bytes at the same path are never silently replaced.
    existing_identical: set[Path] = set()
    for source_file in source_files:
        relative = source_file.relative_to(package)
        destination = prefix / relative
        if destination.is_symlink():
            raise RuntimeError(f"{component} destination is a symlink: {relative}")
        if destination.exists():
            if not destination.is_file():
                raise RuntimeError(f"{component} destination is not a regular file: {relative}")
            if destination.read_bytes() != source_file.read_bytes():
                raise RuntimeError(f"{component} package would overwrite a different staged file: {relative}")
            existing_identical.add(relative)
        parent = destination.parent
        while parent != prefix and parent != parent.parent:
            if parent.is_symlink() or (parent.exists() and not parent.is_dir()):
                raise RuntimeError(f"{component} package has an unsafe destination parent: {parent}")
            parent = parent.parent

    for source_file in source_files:
        relative = source_file.relative_to(package)
        if relative in existing_identical:
            continue
        destination = prefix / relative
        destination.parent.mkdir(parents=True, exist_ok=True)
        if destination.exists() or destination.is_symlink():
            raise RuntimeError(f"{component} destination changed during staging: {relative}")
        shutil.copy2(source_file, destination)

    print(f"Staged {component} install prefix from {package}", flush=True)


def stage_kernel_sdk_prefix(package: Path, prefix: Path) -> None:
    """Stage the pinned Kernel 1.2.3 + logger 0.1.0 SDK into CDIN's private prefix."""
    _stage_install_prefix(
        package,
        prefix,
        component="Kernel/logger SDK",
        required_files=(
            "include/cdin/kernel.h",
            "include/m-mdy-m/log.h",
            "lib/libcdin_kernel.a",
            "lib/libm-mdy-m-log.a",
            "lib/pkgconfig/cdin-kernel.pc",
            "lib/pkgconfig/m-mdy-m-log.pc",
            "lib/cmake/m-mdy-m-log/m-mdy-m-log-config.cmake",
            "lib/cmake/m-mdy-m-log/m-mdy-m-log-config-version.cmake",
            "lib/cmake/m-mdy-m-log/m-mdy-m-log-targets.cmake",
        ),
    )


def stage_cmake_prefix(package: Path, prefix: Path) -> None:
    """Stage a Registry-verified cmake-prefix-v1 component without collisions."""
    _stage_install_prefix(
        package,
        prefix,
        component="Backend",
        required_files=(
            "include/cdin/backend.h",
            "lib/libcdin_backend.a",
            "lib/libcdin_backend_services.a",
            "lib/libcdin_protocol.a",
            "lib/cmake/cdinBackend/cdinBackendConfig.cmake",
            "lib/pkgconfig/cdin-backend.pc",
            "lib/pkgconfig/cdin-backend-services.pc",
            "lib/pkgconfig/cdin-protocol.pc",
        ),
    )


def stage_frontend_variant_prefix(
    package: Path,
    prefix: Path,
    *,
    variant: str,
) -> None:
    """Stage one immutable Frontend package without merging variant metadata."""
    required_by_variant = {
        "core": (
            "include/cdin/frontend/core/version.h",
            "lib/libcdin_frontend_core.a",
            "lib/cmake/cdinFrontendCore/cdinFrontendCoreConfig.cmake",
            "lib/cmake/cdinFrontendCore/cdinFrontendCoreConfigVersion.cmake",
            "lib/cmake/cdinFrontendCore/cdinFrontendCoreTargets.cmake",
            "lib/pkgconfig/cdin-frontend-core.pc",
            "share/cdin-frontend/BUILD-INFO.txt",
        ),
        "tui": (
            "include/cdin/frontend/ui/tui/tui.h",
            "lib/libcdin_frontend_ui_tui.a",
            "lib/cmake/cdinFrontendTUI/cdinFrontendTUIConfig.cmake",
            "lib/cmake/cdinFrontendTUI/cdinFrontendTUIConfigVersion.cmake",
            "lib/cmake/cdinFrontendTUI/cdinFrontendTUITargets.cmake",
            "lib/pkgconfig/cdin-frontend-tui.pc",
            "share/cdin-frontend/BUILD-INFO.txt",
        ),
        "gui-sdl": (
            "include/cdin/frontend/ui/gui_sdl/gui_sdl.h",
            "lib/libcdin_frontend_ui_gui_sdl.a",
            "lib/cmake/cdinFrontendGUISDL/cdinFrontendGUISDLConfig.cmake",
            "lib/cmake/cdinFrontendGUISDL/cdinFrontendGUISDLConfigVersion.cmake",
            "lib/cmake/cdinFrontendGUISDL/cdinFrontendGUISDLTargets.cmake",
            "lib/pkgconfig/cdin-frontend-gui-sdl.pc",
            "share/cdin-frontend/BUILD-INFO.txt",
        ),
    }
    if variant not in required_by_variant:
        raise ValueError(f"unsupported Frontend package variant: {variant}")
    _stage_install_prefix(
        package,
        prefix,
        component=f"Frontend {variant}",
        required_files=required_by_variant[variant],
    )


def runtime_module_package_root(manifest: dict) -> Path:
    """Return the verified Runtime archive root containing its Lua tree."""
    matches = [
        item for item in manifest.get("components", [])
        if item.get("component_id") == "runtime" and item.get("variant") == "default"
    ]
    if len(matches) != 1:
        raise RuntimeError("Resolved Manifest must select exactly one Runtime package")
    runtime = matches[0]
    artifact = runtime.get("selected_artifact")
    if runtime.get("delivery") != "artifact" or not isinstance(artifact, dict):
        raise RuntimeError("artifact-only product requires a selected Runtime module archive")
    if artifact.get("kind") != "runtime-module-archive":
        raise RuntimeError("Runtime artifact is not a Lua module archive")
    if artifact.get("layout") != "lua-module-tree-v1":
        raise RuntimeError("Runtime artifact does not declare lua-module-tree-v1")
    if artifact.get("target") != {"os": "any", "architecture": "any", "abi": "none"}:
        raise RuntimeError("Runtime module archive must declare the universal any/any/none target")
    if artifact.get("workspace_path") != "components/runtime/default/package":
        raise RuntimeError("Runtime package workspace path is not canonical")

    package = WORKSPACE / artifact["workspace_path"]
    root = package / f"cdin-runtime-{runtime['version']}"
    for candidate in (package, root, root / "lua", root / "lua" / "cdin" / "runtime.lua"):
        if candidate.is_symlink():
            raise RuntimeError(f"Runtime module package contains a symlink: {candidate}")
    if not root.is_dir() or not (root / "lua" / "cdin" / "runtime.lua").is_file():
        raise RuntimeError(f"Runtime module archive is incomplete: {root}")
    return root


def runtime_root_for_stack(
    manifest: dict,
    *,
    developer_source_components: bool,
) -> Path:
    """Choose the Lua module root from the selected immutable Runtime delivery."""
    matches = [
        item for item in manifest.get("components", [])
        if item.get("component_id") == "runtime" and item.get("variant") == "default"
    ]
    if len(matches) != 1:
        raise RuntimeError("Resolved Manifest must select exactly one Runtime package")
    runtime = matches[0]
    delivery = runtime.get("delivery")
    if delivery == "artifact":
        # A Registry CLI source build does not imply that Runtime itself should
        # be rebuilt from source. Prefer the selected, verified module archive.
        return runtime_module_package_root(manifest)
    if delivery != "source" or not developer_source_components:
        raise RuntimeError(
            "normal CDIN installation requires a published Runtime module archive; "
            "source delivery is permitted only in explicit developer source mode"
        )

    source_root = DEPS / "runtime"
    for candidate in (DEPS, source_root, source_root / "lua", source_root / "lua" / "cdin"):
        if candidate.is_symlink():
            raise RuntimeError(f"developer Runtime source tree contains a symlink: {candidate}")
    entry = source_root / "lua" / "cdin" / "runtime.lua"
    if not source_root.is_dir() or entry.is_symlink() or not entry.is_file():
        raise RuntimeError(f"developer Runtime source modules are missing or unsafe: {entry}")
    return source_root


def require_sdl3_sdk(prefix: Path, target: dict[str, str]) -> None:
    """Fail closed unless the exact target-native, prebuilt SDL3 SDK is staged."""
    sdk = prefix / "share" / "cdin" / "sdl3-sdk.json"
    config = prefix / "lib" / "cmake" / "SDL3" / "SDL3Config.cmake"
    header = prefix / "include" / "SDL3" / "SDL.h"
    static_libraries = (
        prefix / "lib" / "libSDL3.a",
        prefix / "lib" / "SDL3-static.lib",
    )
    for path in (sdk, config, header):
        if path.is_symlink() or not path.is_file():
            raise RuntimeError(
                f"GUI-SDL requires the verified prebuilt SDL3 SDK; missing or unsafe: {path}"
            )
    if not any(path.is_file() and not path.is_symlink() for path in static_libraries):
        raise RuntimeError(
            "GUI-SDL SDK is missing its target-native static SDL3 library "
            "(expected libSDL3.a or SDL3-static.lib)"
        )
    try:
        metadata = json.loads(sdk.read_text(encoding="utf-8"))
        source_pin = tomllib.loads(LOCK.read_text(encoding="utf-8"))["tooling"]["sdl3"]
    except (OSError, UnicodeError, json.JSONDecodeError, KeyError, tomllib.TOMLDecodeError) as error:
        raise RuntimeError(f"SDL3 SDK identity/source lock is invalid: {error}") from error
    expected_target = {
        "os": "macos" if target["os"] == "darwin" else target["os"],
        "architecture": target["architecture"],
        "abi": target["abi"],
    }
    expected_source = {
        "url": source_pin["archive"],
        "sha256": source_pin["sha256"],
    }
    if (
        metadata.get("schema") != "cdin.sdl3-sdk.v1"
        or metadata.get("version") != source_pin["version"]
        or metadata.get("target") != expected_target
        or metadata.get("source") != expected_source
        or metadata.get("linkage") != "static"
        or metadata.get("cmake_package") != "SDL3"
    ):
        raise RuntimeError(
            f"SDL3 SDK identity does not match the pinned version/source/target: {metadata}"
        )


def cmake_component(name: str, source: Path, *, options: list[str], env: dict[str, str]) -> None:
    build = BUILD / name
    run(["cmake", "-S", str(source), "-B", str(build), "-DCMAKE_BUILD_TYPE=Release",
         f"-DCMAKE_INSTALL_PREFIX={PREFIX}", *options], env=env)
    run(["cmake", "--build", str(build), "--parallel"], env=env)
    run(["ctest", "--test-dir", str(build), "--output-on-failure"], env=env)
    run(["cmake", "--install", str(build)], env=env)


def should_build_sdl3_from_source(profile: str, enabled: bool) -> bool:
    """Only GUI-SDL developer builds may compile the SDL3 source archive."""
    return profile == "gui-sdl" and enabled


def validate_sdl3_source_build_mode(
    registry_source_build: bool,
    source_build_enabled: bool,
) -> None:
    """Keep source-built SDL3 behind the explicit developer composition mode."""
    if source_build_enabled and not registry_source_build:
        raise RuntimeError(
            "--build-sdl3-from-source is available only with "
            "--registry-source-build; normal consumers must use immutable SDL3 artifacts"
        )


def prepare_sdl3(
    prefix: Path,
    target: dict[str, str],
    profile: str,
    source_build_enabled: bool,
    env: dict[str, str],
) -> None:
    """Select explicit developer source-build or immutable consumer SDK delivery."""
    if profile != "gui-sdl":
        return
    if should_build_sdl3_from_source(profile, source_build_enabled):
        install_sdl3(env)
        return
    install_sdl3_sdk(prefix, target)
    require_sdl3_sdk(prefix, target)


def install_sdl3(env: dict[str, str]) -> None:
    """Build the checksum-pinned SDL3 needed by the optional GUI peer."""
    lock = tomllib.loads(LOCK.read_text(encoding="utf-8"))
    spec = lock["tooling"]["sdl3"]
    version = spec["version"]
    archive = deps_root(ROOT) / "archives" / f"SDL3-{version}.tar.gz"
    source_root = DEPS / "sdl3"
    archive.parent.mkdir(parents=True, exist_ok=True)
    source_root.parent.mkdir(parents=True, exist_ok=True)
    if source_root.is_symlink() or (source_root.exists() and not source_root.is_dir()):
        raise RuntimeError("SDL3 source root is not a real directory")
    source_root.mkdir(parents=True, exist_ok=True)
    if not archive.is_file():
        print(f"Downloading SDL3 {version}", flush=True)
        urllib.request.urlretrieve(spec["archive"], archive)
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    if digest != spec["sha256"]:
        raise RuntimeError(
            f"SDL3 SHA-256 mismatch: expected {spec['sha256']}, found {digest}"
        )

    source = source_root / f"SDL3-{version}"
    marker = source / "CMakeLists.txt"
    if source.is_symlink() or marker.is_symlink():
        raise RuntimeError("SDL3 source cache contains a symlink")
    if marker.exists() and not marker.is_file():
        raise RuntimeError("SDL3 source cache marker is not a regular file")
    if not marker.is_file():
        # Extract to a fresh sibling directory. Never publish a partially
        # extracted source tree into the reusable source cache.
        with tempfile.TemporaryDirectory(
            prefix=".sdl3-extract-", dir=source_root.parent
        ) as temporary:
            staging_root = Path(temporary)
            staged_source = Path(safe_extract_sdl3_source(archive, staging_root))
            if staged_source.resolve().parent != staging_root.resolve():
                raise RuntimeError(
                    f"SDL3 extractor returned a source tree outside staging: {staged_source}"
                )
            staged_marker = staged_source / "CMakeLists.txt"
            if (
                staged_source.is_symlink()
                or staged_marker.is_symlink()
                or not staged_marker.is_file()
            ):
                raise RuntimeError(
                    f"SDL3 source archive did not produce a valid staged tree: {staged_source}"
                )

            backup_root = Path(tempfile.mkdtemp(prefix=".sdl3-rollback-", dir=staging_root))
            backup = backup_root / "previous-source"
            had_previous = source.exists()
            if had_previous and (source.is_symlink() or not source.is_dir()):
                raise RuntimeError("SDL3 source cache is not a real directory")
            if had_previous:
                os.replace(source, backup)
            try:
                os.replace(staged_source, source)
            except Exception:
                if had_previous and backup.exists() and not source.exists():
                    os.replace(backup, source)
                raise
            if backup.exists():
                shutil.rmtree(backup)

    options = [
        "-DCMAKE_BUILD_TYPE=Release",
        f"-DCMAKE_INSTALL_PREFIX={PREFIX}",
        "-DSDL_SHARED=OFF", "-DSDL_STATIC=ON",
        "-DSDL_TEST_LIBRARY=OFF", "-DSDL_TESTS=OFF",
        "-DSDL_EXAMPLES=OFF", "-DSDL_AUDIO=OFF",
        "-DSDL_CAMERA=OFF", "-DSDL_JOYSTICK=OFF",
        "-DSDL_HAPTIC=OFF", "-DSDL_HIDAPI=OFF",
        "-DSDL_POWER=OFF", "-DSDL_SENSOR=OFF",
        "-DSDL_VIDEO=ON", "-DSDL_RENDER=ON",
        "-DSDL_DUMMYVIDEO=ON",
    ]
    if sys.platform.startswith("linux"):
        options.extend([
            "-DSDL_UNIX_CONSOLE_BUILD=ON", "-DSDL_X11=OFF",
            "-DSDL_WAYLAND=OFF", "-DSDL_KMSDRM=OFF",
            "-DSDL_OPENGL=OFF", "-DSDL_OPENGLES=OFF",
            "-DSDL_VULKAN=OFF",
        ])
    build_dir = BUILD / "sdl3"
    run(["cmake", "-S", str(source), "-B", str(build_dir), *options], env=env)
    run(["cmake", "--build", str(build_dir), "--parallel"], env=env)
    run(["cmake", "--install", str(build_dir)], env=env)


def pinned_package_version(name: str, variant: str = "default") -> str:
    manifest_path = WORKSPACE / "registry-manifest.json"
    if not manifest_path.is_file():
        raise FileNotFoundError(
            f"Registry manifest is missing at {manifest_path}; run make registry"
        )
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    matches = [
        item["version"] for item in manifest["components"]
        if item["component_id"] == name and item["variant"] == variant
    ]
    if len(matches) != 1:
        raise ValueError(
            f"Registry manifest must select exactly one {name} release; found {matches}"
        )
    return matches[0]


def verify_environment_sdk_contract(manifest: dict, sdk_pin: dict) -> None:
    """Bind externally staged SDKs and Lua to the Product Definition environment providers."""
    declarations = manifest.get("environment_contracts", [])
    providers = {
        (item.get("contract_id"), item.get("version"))
        for item in declarations
    }
    expected = {
        ("org.cdin.kernel-abi", sdk_pin.get("kernel_abi")),
        ("org.m-mdy-m.log-c-api", sdk_pin.get("logger_version")),
        ("org.lua.puc-lua-c-api", "5.4.0"),
    }
    missing = sorted(expected - providers)
    unexpected = sorted(
        (contract_id, version)
        for contract_id, version in providers
        if contract_id in {
            "org.cdin.kernel-abi",
            "org.m-mdy-m.log-c-api",
            "org.lua.puc-lua-c-api",
        }
        and (contract_id, version) not in expected
    )
    if missing or unexpected:
        raise RuntimeError(
            f"SDK environment contracts do not match deps.lock; missing={missing}, unexpected={unexpected}"
        )




def verify_runtime_version(executable: Path, env: dict[str, str]) -> None:
    expected = pinned_package_version("runtime")
    print("+", str(executable), "--check", flush=True)
    result = subprocess.run(
        [str(executable), "--check"], cwd=ROOT, env=env,
        text=True, errors="replace", capture_output=True, check=False
    )
    sys.stdout.write(result.stdout)
    sys.stderr.write(result.stderr)
    if result.returncode != 0:
        raise subprocess.CalledProcessError(result.returncode, [str(executable), "--check"])
    output = result.stdout + result.stderr
    marker = re.compile(r"runtime started[^\r\n]*\bversion=" + re.escape(expected) + r"(?:\s|$)")
    if marker.search(output) is None:
        raise RuntimeError(
            f"Backend did not report the pinned Runtime version {expected!r} "
            "during the lifecycle smoke test"
        )


def main() -> int:
    global PROFILE, WORKSPACE
    requested_default = os.environ.get("CDIN_FRONTEND_VARIANT", "tui")
    if requested_default == "gui-sdl":
        default_profile = "gui-sdl"
    elif requested_default == "tui":
        default_profile = "tui"
    else:
        print("CDIN_FRONTEND_VARIANT must be exactly 'tui' or 'gui-sdl'", file=sys.stderr)
        return 2
    parser = argparse.ArgumentParser()
    parser.add_argument("--profile", choices=("tui", "gui-sdl"), default=default_profile)
    parser.add_argument(
        "--registry-source-build",
        action="store_true",
        help="developer/CI-only: verify the workspace using the pinned Registry source build",
    )
    parser.add_argument(
        "--build-sdl3-from-source",
        action="store_true",
        help="developer-only opt-in to build SDL3 from its pinned source archive",
    )
    args = parser.parse_args()
    try:
        validate_sdl3_source_build_mode(
            args.registry_source_build, args.build_sdl3_from_source
        )
    except RuntimeError as error:
        print(str(error), file=sys.stderr)
        return 2
    if args.profile == "gui-sdl":
        PROFILE = "gui-sdl"
        WORKSPACE = deps_root(ROOT) / "registry-workspace-gui-sdl"
    else:
        PROFILE = "tui"
        WORKSPACE = deps_root(ROOT) / "registry-workspace-tui"

    for tool in ("cmake", "make", "pkg-config"):
        if shutil.which(tool) is None:
            print(f"missing required build tool: {tool}", file=sys.stderr)
            return 2
    if args.registry_source_build and shutil.which("git") is None:
        print("missing developer-only Registry source build tool: git", file=sys.stderr)
        return 2

    # Registry owns component discovery and immutable source collection.
    # The manifest, not deps.lock, is the authoritative component selection.
    registry_command = [
        sys.executable, "scripts/registry.py", "--profile", PROFILE, "--verify-workspace"
    ]
    if args.registry_source_build:
        registry_command.extend(("--source-build", "--developer-source-components"))
    run(registry_command)
    e2e_command = [
        sys.executable,
        "tests/e2e/test_registry_workspace.py",
        "--workspace", str(WORKSPACE),
        "--profile", PROFILE,
    ]
    if args.registry_source_build:
        e2e_command.append("--developer-source-components")
    run(e2e_command)
    run([sys.executable, "scripts/deps.py", "--verify"])
    manifest = json.loads((WORKSPACE / "registry-manifest.json").read_text(encoding="utf-8"))
    sdk_pin = tomllib.loads(LOCK.read_text(encoding="utf-8"))["dependencies"]["kernel_sdk"]
    verify_environment_sdk_contract(manifest, sdk_pin)
    PREFIX.mkdir(parents=True, exist_ok=True)
    BUILD.mkdir(parents=True, exist_ok=True)
    stage_kernel_sdk_prefix(SDK_PREFIX, PREFIX)

    backend_package = (
        WORKSPACE / "components" / "backend" / "default" / "package"
    )
    stage_cmake_prefix(backend_package, PREFIX)

    gui_enabled = PROFILE == "gui-sdl"
    frontend_components = {
        item["variant"]: item
        for item in manifest.get("components", [])
        if item.get("component_id") == "frontend"
    }
    required_frontend_variants = {"tui", "gui-sdl"} if gui_enabled else {"tui"}
    if not required_frontend_variants.issubset(frontend_components):
        raise RuntimeError(
            f"Registry Manifest is missing selected Frontend variants: "
            f"{sorted(required_frontend_variants - set(frontend_components))}"
        )
    frontend_deliveries = {
        component.get("delivery", "source")
        for component in frontend_components.values()
    }
    if len(frontend_deliveries) != 1:
        raise RuntimeError(
            "CDIN does not support a mixed Frontend source/artifact graph; "
            f"selected deliveries={sorted(frontend_deliveries)}"
        )
    frontend_delivery = next(iter(frontend_deliveries))
    frontend_split_packages = frontend_delivery == "artifact"

    if frontend_split_packages:
        # Registry may itself be built from source in developer CI while the
        # selected Frontend components are already published artifacts. The
        # component delivery declared by the Manifest, not the Registry CLI
        # delivery mode, decides whether Frontend source must be compiled.
        selected_variants = tuple(sorted(frontend_components))
        if "core" not in frontend_components:
            raise RuntimeError(
                "artifact-delivered Frontend adapters must resolve the shared Core package"
            )
        staged_prefixes: list[Path] = []
        for variant in selected_variants:
            artifact_package = (
                WORKSPACE / "components" / "frontend" / variant / "package"
            )
            variant_prefix = PREFIX / "frontend" / variant
            stage_frontend_variant_prefix(
                artifact_package,
                variant_prefix,
                variant=variant,
            )
            staged_prefixes.append(variant_prefix)
        frontend_prefixes = tuple(staged_prefixes)
        env = pkg_env(additional_prefixes=frontend_prefixes)
        prepare_sdl3(
            PREFIX, manifest["resolution"]["target"], PROFILE,
            args.build_sdl3_from_source, env,
        )
        env = pkg_env(additional_prefixes=frontend_prefixes)
    elif frontend_delivery == "source" and args.registry_source_build:
        env = pkg_env()
        prepare_sdl3(
            PREFIX, manifest["resolution"]["target"], PROFILE,
            args.build_sdl3_from_source, env,
        )
        frontend = DEPS / "frontend"
        if frontend.is_symlink() or not frontend.is_dir():
            raise RuntimeError(
                "Registry selected source-delivered Frontend but its pinned source tree is missing"
            )
        frontend_options = [
            "-DCDIN_FRONTEND_USE_LOG_STUB=OFF",
            "-DCDIN_FRONTEND_BUILD_UI_TUI=ON",
            f"-DCDIN_FRONTEND_BUILD_UI_SDL={'ON' if gui_enabled else 'OFF'}",
            "-DCDIN_FRONTEND_BUILD_UI_HEADLESS=ON",
            "-DCDIN_FRONTEND_BUILD_APPS=OFF",
            "-DCDIN_FRONTEND_BUILD_EXAMPLES=OFF",
        ]
        cmake_component("frontend", frontend, options=frontend_options, env=env)
    else:
        raise RuntimeError(
            "normal CDIN installation requires artifact-delivered Frontend packages; "
            "source delivery is allowed only with --registry-source-build"
        )

    root_build = BUILD / "cdin"
    frontend_cmake_options = [
        f"-DCDIN_FRONTEND_SPLIT_PACKAGES={'ON' if frontend_split_packages else 'OFF'}",
        f"-DCDIN_FRONTEND_PACKAGE_VERSION={pinned_package_version('frontend', PROFILE)}",
    ]
    if frontend_split_packages:
        frontend_cmake_options.extend((
            f"-DCDIN_FRONTEND_CORE_PACKAGE_VERSION={pinned_package_version('frontend', 'core')}",
            f"-DCDIN_FRONTEND_TUI_PACKAGE_VERSION={pinned_package_version('frontend', 'tui')}",
        ))
        if gui_enabled:
            frontend_cmake_options.append(
                f"-DCDIN_FRONTEND_GUI_SDL_PACKAGE_VERSION={pinned_package_version('frontend', 'gui-sdl')}"
            )

    runtime_root = runtime_root_for_stack(
        manifest,
        developer_source_components=args.registry_source_build,
    )
    run(["cmake", "-S", str(ROOT), "-B", str(root_build),
         "-DCMAKE_BUILD_TYPE=Release", f"-DCMAKE_INSTALL_PREFIX={PREFIX}",
         f"-DCDIN_RUNTIME_SOURCE_DIR={runtime_root}",
         f"-DCDIN_REGISTRY_PROFILE={PROFILE}",
         f"-DCDIN_REGISTRY_WORKSPACE={WORKSPACE}",
         f"-DCDIN_BACKEND_PACKAGE_VERSION={pinned_package_version('backend')}",
         *product_version_cmake_option(env),
         *frontend_cmake_options,
         "-DCDIN_INSTALL_RUNTIME=ON",
         f"-DCDIN_ENABLE_GUI_SDL={'ON' if gui_enabled else 'OFF'}",
         f"-DCDIN_DEVELOPER_SOURCE_COMPONENTS={'ON' if args.registry_source_build else 'OFF'}",
         "-DBUILD_TESTING=ON",
         "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON"], env=env)
    run(["cmake", "--build", str(root_build), "--parallel"], env=env)
    run(["ctest", "--test-dir", str(root_build), "--output-on-failure"], env=env)
    run(["cmake", "--install", str(root_build)], env=env)
    executable = PREFIX / "bin" / ("cdin.exe" if os.name == "nt" else "cdin")
    verify_runtime_version(executable, env)
    print("\nCDIN pinned stack: BUILD + COMPONENT TESTS + CLI E2E + LIFECYCLE SMOKE PASSED")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
