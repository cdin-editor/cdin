cmake_minimum_required(VERSION 3.22)
project(cdin VERSION 0.3.0 LANGUAGES C)

# CMake's project VERSION is the numeric compatibility baseline. The full
# product SemVer may additionally carry a prerelease/build identifier.
set(CDIN_PRODUCT_VERSION "${PROJECT_VERSION}" CACHE STRING
    "Full CDIN product SemVer, including an optional prerelease identifier")
set(_CDIN_PRODUCT_SEMVER_REGEX
    "^(0|[1-9][0-9]*)\\.(0|[1-9][0-9]*)\\.(0|[1-9][0-9]*)(-([0-9A-Za-z-]+(\\.[0-9A-Za-z-]+)*))?(\\+([0-9A-Za-z-]+(\\.[0-9A-Za-z-]+)*))?$")
if(NOT CDIN_PRODUCT_VERSION MATCHES "${_CDIN_PRODUCT_SEMVER_REGEX}")
    message(FATAL_ERROR "CDIN_PRODUCT_VERSION is not valid SemVer: ${CDIN_PRODUCT_VERSION}")
endif()

# SemVer forbids leading zeroes only in numeric prerelease identifiers.
# Build metadata is intentionally exempt from this rule.
string(REGEX MATCH "^[0-9]+\\.[0-9]+\\.[0-9]+-([^+]+)" _CDIN_PRERELEASE_MATCH
    "${CDIN_PRODUCT_VERSION}")
if(_CDIN_PRERELEASE_MATCH)
    set(_CDIN_PRERELEASE "${CMAKE_MATCH_1}")
    string(REPLACE "." ";" _CDIN_PRERELEASE_IDENTIFIERS "${_CDIN_PRERELEASE}")
    foreach(_CDIN_IDENTIFIER IN LISTS _CDIN_PRERELEASE_IDENTIFIERS)
        if(_CDIN_IDENTIFIER MATCHES "^[0-9]+$" AND
           _CDIN_IDENTIFIER MATCHES "^0[0-9]+$")
            message(FATAL_ERROR
                "CDIN_PRODUCT_VERSION has a numeric prerelease identifier with a leading zero: ${CDIN_PRODUCT_VERSION}")
        endif()
    endforeach()
endif()

include(GNUInstallDirs)
include(CTest)

option(CDIN_INSTALL_RUNTIME "Install the pinned Runtime Lua modules" ON)
option(CDIN_FRONTEND_SPLIT_PACKAGES
    "Consume immutable Frontend Core/TUI/GUI-SDL packages instead of the legacy source-build meta-package" OFF)
option(CDIN_DEVELOPER_SOURCE_COMPONENTS
    "Allow source-delivered components in the explicit developer/CI workflow" OFF)
option(CDIN_ENABLE_GUI_SDL "Compose and test the installable Frontend GUI-SDL adapter" OFF)
set(CDIN_REGISTRY_PROFILE "tui" CACHE STRING "Frontend variant selected by Registry")
set_property(CACHE CDIN_REGISTRY_PROFILE PROPERTY STRINGS tui gui-sdl)
if(NOT CDIN_REGISTRY_PROFILE STREQUAL "tui" AND
   NOT CDIN_REGISTRY_PROFILE STREQUAL "gui-sdl")
    message(FATAL_ERROR "CDIN_REGISTRY_PROFILE must be tui or gui-sdl")
endif()
if(CDIN_REGISTRY_PROFILE STREQUAL "gui-sdl" AND NOT CDIN_ENABLE_GUI_SDL)
    message(FATAL_ERROR "The gui-sdl Registry profile requires CDIN_ENABLE_GUI_SDL=ON")
endif()
if(CDIN_REGISTRY_PROFILE STREQUAL "tui" AND CDIN_ENABLE_GUI_SDL)
    message(FATAL_ERROR "The tui Registry profile must not enable the GUI-SDL adapter")
endif()

# Keep CTest's product-level Registry verifier on the exact workspace selected
# by the active product profile. This is also the path consumed by
# scripts/build_stack.py before it configures and builds the Composition Root.
if(NOT DEFINED CDIN_REGISTRY_WORKSPACE OR CDIN_REGISTRY_WORKSPACE STREQUAL "")
    set(CDIN_REGISTRY_WORKSPACE
        "${CMAKE_CURRENT_SOURCE_DIR}/.deps/registry-workspace-${CDIN_REGISTRY_PROFILE}"
        CACHE PATH "Prepared Registry workspace selected for this CDIN product profile"
        FORCE)
endif()

# ROOT-007 is PROPOSED: check compatibility of assembled component interfaces.
# https://github.com/cdin-editor/spec/blob/main/docs/components/cdin.md#L28-L28
# The Composition Root never compiles copied component sources.
set(CDIN_BACKEND_PACKAGE_VERSION "" CACHE STRING "Backend package version selected by Registry")
set(CDIN_FRONTEND_PACKAGE_VERSION "" CACHE STRING "Legacy Frontend meta-package version selected by Registry")
set(CDIN_FRONTEND_CORE_PACKAGE_VERSION "" CACHE STRING "Frontend Core package version selected by Registry")
set(CDIN_FRONTEND_TUI_PACKAGE_VERSION "" CACHE STRING "Frontend TUI package version selected by Registry")
set(CDIN_FRONTEND_GUI_SDL_PACKAGE_VERSION "" CACHE STRING "Frontend GUI-SDL package version selected by Registry")
if(CDIN_BACKEND_PACKAGE_VERSION STREQUAL "")
    message(FATAL_ERROR "Backend package version must come from registry-manifest.json")
endif()

find_package(m-mdy-m-log 0.1.0 CONFIG REQUIRED)
find_package(cdinBackend ${CDIN_BACKEND_PACKAGE_VERSION} CONFIG REQUIRED)
if(CDIN_FRONTEND_SPLIT_PACKAGES)
    if(CDIN_FRONTEND_CORE_PACKAGE_VERSION STREQUAL "" OR
       CDIN_FRONTEND_TUI_PACKAGE_VERSION STREQUAL "")
        message(FATAL_ERROR
            "Frontend Core/TUI package versions must come from registry-manifest.json")
    endif()
    if(CDIN_ENABLE_GUI_SDL AND CDIN_FRONTEND_GUI_SDL_PACKAGE_VERSION STREQUAL "")
        message(FATAL_ERROR "Frontend GUI-SDL package version must come from registry-manifest.json")
    endif()
    find_package(cdinFrontendCore ${CDIN_FRONTEND_CORE_PACKAGE_VERSION} CONFIG REQUIRED)
    find_package(cdinFrontendTUI ${CDIN_FRONTEND_TUI_PACKAGE_VERSION} CONFIG REQUIRED)
    if(CDIN_ENABLE_GUI_SDL)
        find_package(cdinFrontendGUISDL ${CDIN_FRONTEND_GUI_SDL_PACKAGE_VERSION} CONFIG REQUIRED)
    endif()
    if(DEFINED cdinFrontendCore_VERSION AND
       NOT cdinFrontendCore_VERSION VERSION_EQUAL CDIN_FRONTEND_CORE_PACKAGE_VERSION)
        message(FATAL_ERROR "Frontend Core package version differs from the Registry Resolved Manifest")
    endif()
    if(DEFINED cdinFrontendTUI_VERSION AND
       NOT cdinFrontendTUI_VERSION VERSION_EQUAL CDIN_FRONTEND_TUI_PACKAGE_VERSION)
        message(FATAL_ERROR "Frontend TUI package version differs from the Registry Resolved Manifest")
    endif()
    if(CDIN_ENABLE_GUI_SDL AND DEFINED cdinFrontendGUISDL_VERSION AND
       NOT cdinFrontendGUISDL_VERSION VERSION_EQUAL CDIN_FRONTEND_GUI_SDL_PACKAGE_VERSION)
        message(FATAL_ERROR "Frontend GUI-SDL package version differs from the Registry Resolved Manifest")
    endif()
else()
    if(CDIN_FRONTEND_PACKAGE_VERSION STREQUAL "")
        message(FATAL_ERROR "Legacy Frontend package version must come from registry-manifest.json")
    endif()
    find_package(cdinFrontend ${CDIN_FRONTEND_PACKAGE_VERSION} CONFIG REQUIRED)
    if(DEFINED cdinFrontend_VERSION AND
       NOT cdinFrontend_VERSION VERSION_EQUAL CDIN_FRONTEND_PACKAGE_VERSION)
        message(FATAL_ERROR "Legacy Frontend package version differs from the Registry Resolved Manifest")
    endif()
endif()
if(DEFINED cdinBackend_VERSION AND
   NOT cdinBackend_VERSION VERSION_EQUAL CDIN_BACKEND_PACKAGE_VERSION)
    message(FATAL_ERROR "Backend package version differs from the Registry Resolved Manifest")
endif()

add_library(cdin_options STATIC src/cli/options.c)
target_include_directories(cdin_options PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(cdin_options PUBLIC c_std_11)

add_executable(cdin
    src/main.c
    src/diagnostics/log.c
    src/integration/frontend_smoke.c)
target_include_directories(cdin PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(cdin PRIVATE c_std_11)
target_compile_definitions(cdin PRIVATE
    CDIN_VERSION="${CDIN_PRODUCT_VERSION}"
    CDIN_DEFAULT_RUNTIME_ROOT="${CMAKE_INSTALL_FULL_DATADIR}/cdin/lua")
foreach(required_frontend_target IN ITEMS cdin::frontend_core cdin::frontend_ui_tui)
    if(NOT TARGET ${required_frontend_target})
        message(FATAL_ERROR "Pinned Frontend packages must export ${required_frontend_target}")
    endif()
endforeach()
target_link_libraries(cdin PRIVATE
    cdin_options
    cdin::backend
    m-mdy-m::log
    cdin::frontend_core
    cdin::frontend_ui_tui)

if(CDIN_ENABLE_GUI_SDL)
    if(NOT TARGET cdin::frontend_ui_gui_sdl)
        message(FATAL_ERROR "Pinned Frontend package did not export cdin::frontend_ui_gui_sdl")
    endif()
    find_package(SDL3 3.4.16 EXACT CONFIG REQUIRED)
    target_sources(cdin PRIVATE src/integration/gui_sdl.c)
    target_link_libraries(cdin PRIVATE cdin::frontend_ui_gui_sdl SDL3::SDL3)
    target_compile_definitions(cdin PRIVATE CDIN_ENABLE_GUI_SDL=1)
endif()

# Resolve installed shared component libraries relative to the executable so
# the packaged tree runs without a developer-specific loader environment.
if(APPLE)
    set_property(TARGET cdin PROPERTY INSTALL_RPATH
        "@loader_path/../${CMAKE_INSTALL_LIBDIR}")
elseif(UNIX)
    set_property(TARGET cdin PROPERTY INSTALL_RPATH
        "\$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")
endif()

function(cdin_enable_strict target)
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wshadow -Wconversion -Wstrict-prototypes
            -Wformat=2 -Wpedantic -Werror)
    elseif(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX)
    endif()
endfunction()
cdin_enable_strict(cdin_options)
cdin_enable_strict(cdin)

install(TARGETS cdin RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
if(CDIN_INSTALL_RUNTIME)
    set(CDIN_RUNTIME_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.deps/src/runtime" CACHE PATH
        "Root of the pinned Runtime package or developer source tree; must contain lua/")
    if(NOT EXISTS "${CDIN_RUNTIME_SOURCE_DIR}/lua/cdin/runtime.lua")
        message(FATAL_ERROR "Pinned Runtime Lua modules are missing at ${CDIN_RUNTIME_SOURCE_DIR}; run make registry")
    endif()
    install(DIRECTORY "${CDIN_RUNTIME_SOURCE_DIR}/lua/"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/cdin/lua")
endif()

if(BUILD_TESTING)
    find_package(Python3 3.11 COMPONENTS Interpreter REQUIRED)
    # ROOT-010: component selection and source collection are owned by Registry.
    # https://github.com/cdin-editor/spec/blob/main/docs/components/cdin.md#L31-L31
    set(CDIN_REGISTRY_VERIFY_ARGS
        --profile "${CDIN_REGISTRY_PROFILE}"
        --verify-workspace
        --workspace "${CDIN_REGISTRY_WORKSPACE}")
    if(CDIN_DEVELOPER_SOURCE_COMPONENTS)
        list(APPEND CDIN_REGISTRY_VERIFY_ARGS
            --source-build
            --developer-source-components)
    endif()
    add_test(NAME cdin_registry_manifest_verify
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/registry.py"
                ${CDIN_REGISTRY_VERIFY_ARGS})
    set(CDIN_REGISTRY_WORKSPACE_E2E_ARGS
        --workspace "${CDIN_REGISTRY_WORKSPACE}"
        --profile "${CDIN_REGISTRY_PROFILE}")
    if(CDIN_DEVELOPER_SOURCE_COMPONENTS)
        list(APPEND CDIN_REGISTRY_WORKSPACE_E2E_ARGS --developer-source-components)
    endif()
    add_test(NAME cdin_registry_workspace_e2e
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/e2e/test_registry_workspace.py"
                ${CDIN_REGISTRY_WORKSPACE_E2E_ARGS})
    add_test(NAME cdin_cli_help
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/assert_cli.py"
                0 "Usage:" "-" --help)
    add_test(NAME cdin_cli_version
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/assert_cli.py"
                0 "cdin ${CDIN_PRODUCT_VERSION}" "-" --version)
    add_test(NAME cdin_cli_help_describes_frontend_modes
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/assert_cli.py"
                0 "headless|tui" "-" --help)
    add_test(NAME cdin_cli_unknown_option
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/assert_cli.py"
                1 "-" "invalid arguments" --not-a-cdin-option)
    add_test(NAME cdin_cli_missing_runtime_root
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/assert_cli.py"
                1 "-" "invalid arguments" --runtime-root)
    add_test(NAME cdin_cli_missing_runtime_entry
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/assert_cli.py"
                1 "-" "invalid arguments" --runtime-entry)
    add_test(NAME cdin_cli_missing_frontend
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/assert_cli.py"
                1 "-" "invalid arguments" --frontend)
    add_test(NAME cdin_cli_help_describes_trusted_extensions
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/assert_cli.py"
                0 "extension-root" "-" --help)
    add_test(NAME cdin_cli_missing_extension_root
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/assert_cli.py"
                1 "-" "invalid arguments" --extension-root)
    add_test(NAME cdin_cli_missing_load_extension
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/assert_cli.py"
                1 "-" "invalid arguments" --load-extension)
    add_test(NAME cdin_cli_extension_requires_root
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/assert_cli.py"
                1 "-" "invalid arguments" --load-extension demo)
    add_test(NAME cdin_cli_unknown_frontend_is_rejected
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/assert_cli.py"
                3 "-" "not launchable" --frontend unknown)
    add_test(NAME cdin_cli_interactive_launch_is_gated
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/assert_cli.py"
                3 "-" "launch" --frontend tui)

    if(CDIN_ENABLE_GUI_SDL)
        add_test(NAME cdin_cli_gui_sdl_launch_is_gated
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/assert_cli.py"
                    3 "-" "experimental" --frontend gui-sdl)
        add_test(NAME cdin_gui_sdl_live_session_smoke
            COMMAND cdin --frontend gui-sdl --check)
        set_tests_properties(cdin_gui_sdl_live_session_smoke PROPERTIES
            ENVIRONMENT "SDL_VIDEODRIVER=dummy;CDIN_RUNTIME_ROOT=${CDIN_RUNTIME_SOURCE_DIR}/lua"
            TIMEOUT 90)
    endif()
    add_test(NAME cdin_headless_frontend_protocol_smoke COMMAND cdin --check)
    set_tests_properties(cdin_headless_frontend_protocol_smoke PROPERTIES
        ENVIRONMENT "CDIN_RUNTIME_ROOT=${CDIN_RUNTIME_SOURCE_DIR}/lua")
    add_test(NAME cdin_trusted_extension_cli_smoke
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/extension_cli_smoke.py")
    set_tests_properties(cdin_trusted_extension_cli_smoke PROPERTIES
        ENVIRONMENT "CDIN_RUNTIME_ROOT=${CDIN_RUNTIME_SOURCE_DIR}/lua"
        TIMEOUT 60)
    if(UNIX)
        add_test(NAME cdin_tui_live_pty_smoke
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/tui_pty_smoke.py")
        set_tests_properties(cdin_tui_live_pty_smoke PROPERTIES
            ENVIRONMENT "CDIN_RUNTIME_ROOT=${CDIN_RUNTIME_SOURCE_DIR}/lua"
            TIMEOUT 60)
    elseif(WIN32)
        add_test(NAME cdin_tui_live_conpty_smoke
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/tui_conpty_smoke.py")
        set_tests_properties(cdin_tui_live_conpty_smoke PROPERTIES
            ENVIRONMENT "CDIN_RUNTIME_ROOT=${CDIN_RUNTIME_SOURCE_DIR}/lua"
            TIMEOUT 90)
    endif()
endif()
