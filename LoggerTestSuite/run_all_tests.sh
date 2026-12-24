#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
case "${1:-}" in
    src/logger.cpp) shift ;;
esac
# Normalize long-form suite flags before forwarding CMake options.
case "${1:-}" in
    --all|--flood|--demo|--regression|--defects|--sanitizers|--clean|--clean-all)
        set -- "${1#--}" "${@:2}" ;;
esac
options=(-DBUILD_TESTING=ON -DLOGGER_BUILD_UNIT_TESTS=ON)
if [[ "${1:-}" == clean-all ]]; then
    exec cmake -P clean-all.cmake
fi
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        if [[ "${1:-}" == sanitizers && $# == 1 ]]; then
            MSYS2_ARG_CONV_EXCL='*' exec cmd.exe /d /c run-harness.cmd
        fi
        [[ "${1:-}" == clean ]] || echo "WARNING: TSan and UBSan are not implemented in this suite for native Windows 11. Use Linux or WSL for both." >&2
        # Git Bash does not normally inherit the MSYS2 UCRT64 toolchain.
        ucrt_bin="${UCRT64_BIN:-/c/msys64/ucrt64/bin}"
        if [[ -x "$ucrt_bin/cmake.exe" && -x "$ucrt_bin/ninja.exe" && -x "$ucrt_bin/g++.exe" ]]; then
            export PATH="$ucrt_bin:$PATH"
        fi
        build="${BUILD_DIR:-build-windows-bash}"
        options+=(-DLOGGER_BUILD_SANITIZERS=OFF)
        if [[ ! -f "$build/CMakeCache.txt" ]] && command -v ninja >/dev/null; then
            export CMAKE_GENERATOR="${CMAKE_GENERATOR:-Ninja}"
        fi
        if [[ "${1:-}" == sanitizers ]]; then
            echo "Use ./run_logger_tests sanitizers without extra options for MSVC ASan. Use WSL for other configurations." >&2
            exit 2
        fi
        ;;
    *) build="${BUILD_DIR:-build-linux}" ;;
esac

config="${LOGGER_CONFIG:-Release}"
case "${1:-all}" in
    all|flood) target=run_logger_tests ;;
    demo) target=run_logger_demo ;;
    regression|defects) target="run_logger_$1" ;;
    sanitizers)
        build="${BUILD_DIR:-build-$(uname -s | tr A-Z a-z)-sanitizers}"
        options=(-DBUILD_TESTING=ON -DLOGGER_BUILD_UNIT_TESTS=OFF -DLOGGER_BUILD_SANITIZERS=ON)
        target=run_logger_sanitizers ;;
    clean)
        [[ -f "$build/CMakeCache.txt" ]] || exit 0
        exec cmake --build "$build" --target clean ;;
    -h|--help) echo 'Usage: ./run_all_tests.sh [src/logger.cpp] [all|flood|demo|regression|defects|sanitizers|clean|clean-all] [CMake options]'; exit 0 ;;
    -*) target=run_logger_tests ;;
    *) echo "Unknown suite: $1" >&2; exit 2 ;;
esac
if [[ $# -gt 0 && $1 != -* ]]; then shift; fi
cmake -S . -B "$build" -DCMAKE_BUILD_TYPE="$config" "${options[@]}" "$@"
exec cmake --build "$build" --config "$config" --target "$target" --parallel "${JOBS:-2}"
