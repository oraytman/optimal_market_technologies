# LoggerTestSuite

Build and test the C++17 logger in [src/logger.cpp](src/logger.cpp). Run commands from the directory containing this README and CMakeLists.txt.

## Windows 11

Install Visual Studio 2026 with the x64 C++ build tools, CMake tools for Windows, and C++ AddressSanitizer. Use a CMake version that supports your Visual Studio generator. The project requires at least CMake 3.21.

In PowerShell, run the full Windows suite with one command.

```powershell
.\run_all_tests.cmd
```

This builds the demo, GoogleTest/GoogleMock tests, and smoke test in `build-windows-unit` (Release by default). It runs all CTest tests, including the `defects` group, then runs the AddressSanitizer harness in `build-windows-sanitizers`. It does not start WSL. Check `$LASTEXITCODE` for the overall result. Zero means all requested checks passed.

| PowerShell command | Purpose |
| --- | --- |
| `.\run_all_tests.cmd --with-wsl` | Run Linux in the default WSL distribution first, then Windows. Either platform failing or being unavailable produces a nonzero exit code. |
| `.\run-harness.cmd` | Run only the Windows AddressSanitizer harness. |
| `.\run_logger_tests.cmd clean` | Clean the Windows unit build while keeping its CMake cache and reports. |

**Windows sanitizer coverage.** The `memory`, `threads`, and `undefined` scenarios all run under AddressSanitizer (ASan). Use Linux or WSL for ThreadSanitizer (TSan) and UndefinedBehaviorSanitizer (UBSan).

For a focused run after the default Release build, select a CTest label in PowerShell.

```powershell
ctest --test-dir build-windows-unit -C Release -L regression --output-on-failure
ctest --test-dir build-windows-unit -C Release -L defects --output-on-failure
```

The `defects` label identifies historical bug checks in [tests/labels.cmake](tests/labels.cmake). They are expected to pass. The older `run_logger_tests.cmd` default excludes this group and continues into the harness.

## Linux only (native Linux or a WSL Linux shell)

Run the commands in this section from **Bash on Linux**. On Windows, open Ubuntu in WSL first. Do not paste these blocks into PowerShell, Command Prompt, or Git Bash. Start in the project root. For the Windows checkout in WSL, the path is `/mnt/c/Sandbox/optimal_market_technologies/LoggerTestSuite`.

### Install dependencies on Ubuntu or Debian

```bash
(
  set -e
  [[ "$(uname -s)" == Linux ]] || { echo "Run in Linux Bash." >&2; exit 1; }
  sudo apt update
  sudo apt install -y build-essential cmake git libgtest-dev libgmock-dev
)
```

### Build and run all Linux tests

The following block stops on the first failure. It uses a subshell so your existing build settings remain unchanged.

```bash
(
  set -e
  [[ "$(uname -s)" == Linux ]] || { echo "Run in Linux Bash." >&2; exit 1; }
  unset BUILD_DIR
  bash ./run_logger_tests all
  cmake --build build-linux --target logger_smoke
  ctest --test-dir build-linux -L smoke --no-tests=error --output-on-failure
  bash ./run_logger_tests sanitizers
)
```

On Linux, `all` runs the unit tests only. Use `regression` or `defects` in place of `all` to select a subset. The sanitizer command builds separate ASan, UBSan, and TSan executables in `build-linux-sanitizers` without GoogleTest. Use GCC or Clang with the corresponding sanitizer runtimes installed.

To repeat just the thread check after building the sanitizers, run

```bash
(
  set -e
  [[ "$(uname -s)" == Linux ]] || { echo "Run in Linux Bash." >&2; exit 1; }
  ctest --test-dir build-linux-sanitizers -R '^logger_tsan$' --no-tests=error --output-on-failure
)
```

If the platform lacks TSan, append `-DLOGGER_ENABLE_TSAN=OFF` to the sanitizer command. This omits thread-race coverage. The setting persists in the CMake cache until you pass `-DLOGGER_ENABLE_TSAN=ON`.

### Run selected Linux tests

After the full build, run any of these commands to isolate a failure. The demo writes `app.log` inside `build-linux`.

```bash
(
  set -e
  [[ "$(uname -s)" == Linux ]] || { echo "Run in Linux Bash." >&2; exit 1; }
  cmake --build build-linux --target logger_demo
  (cd build-linux && ./logger_demo)
  ctest --test-dir build-linux -L regression --output-on-failure --no-tests=error
  ctest --test-dir build-linux -L defects --output-on-failure --no-tests=error
  ctest --test-dir build-linux-sanitizers -R '^logger_asan$' --output-on-failure --no-tests=error
  ctest --test-dir build-linux-sanitizers -R '^logger_ubsan$' --output-on-failure --no-tests=error
)
```

### Clean Linux builds

```bash
(
  set -e
  [[ "$(uname -s)" == Linux ]] || { echo "Run in Linux Bash." >&2; exit 1; }
  BUILD_DIR=build-linux bash ./run_logger_tests clean
  BUILD_DIR=build-linux-sanitizers bash ./run_logger_tests clean
)
```

Each command cleans only the specified build directory and preserves the CMake cache.

## Full cleanup across platforms

Stop builds and tests first. From the project root, preview the cleanup and then run it with CMake 3.21 or newer.

```sh
cmake -DDRY_RUN=ON -P clean-all.cmake
cmake -P clean-all.cmake
```

Equivalent commands are `.\run_all_tests.cmd clean-all` in PowerShell and `bash ./run_logger_tests clean-all` in Linux Bash. Each cleans **both Windows and Linux outputs** in the current checkout.

This removes generated build directories, including cached dependencies, generated Visual Studio solutions, the entire `results/` directory, and known demo logs and executables. Save any reports you need first. The next build reconfigures CMake and may download dependencies again. Unrelated files outside these output locations and IDE settings are preserved. Custom builds outside the project are left alone.

For a configured build, `cmake --build build-linux --target clean-all` removes other outputs but keeps the build directory running the target. Use the standalone command above to remove that directory too.

## Other environments

- **Git Bash on Windows** uses MSYS2 UCRT64 when available. Set `UCRT64_BIN` if the tools are outside `/c/msys64/ucrt64/bin`. The default Windows Bash target runs regression tests. Use `bash ./run_logger_tests sanitizers` without extra arguments for the MSVC ASan harness.
- **macOS** requires CMake and a C++17 compiler. Run `BUILD_DIR=build-macos bash ./run_logger_tests all` to keep the build separate. Sanitizer availability depends on the installed compiler and runtimes.
- **Visual Studio** can open the project folder directly. Select `windows-debug` for MSVC or `wsl-debug` / `wsl-release` for GCC in WSL. These presets disable sanitizer targets. Use the harness commands above for sanitizer coverage.

## Reports and configuration

| Run | Reports under `results/` |
| --- | --- |
| Windows full CTest run | `windows-all.log`, `windows-all.xml` |
| Windows ASan | `windows-harness.log` and one log per scenario |
| Linux unit tests | `linux-unit.log`, `linux-unit.xml` |
| Linux sanitizers | `linux-sanitizers.log`, `linux-sanitizers.xml` |

The XML files use JUnit format. Direct CTest commands print results to the terminal. Check report timestamps when a build fails before tests start.

- `BUILD_DIR` overrides the build directory. Keep separate directories for different platforms, compilers, and sanitizer builds.
- `LOGGER_CONFIG` selects the build configuration. The runners default to Release.
- CMake looks for installed GoogleTest and GoogleMock packages, then fetches GoogleTest v1.15.2 from GitHub if needed. For an offline source tree containing both libraries, set `GOOGLETEST_ROOT` for the Windows runner or pass `-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=/absolute/path/to/googletest` after `all` in Bash.

## Logger behavior

- `getLastError()` returns an owned `std::optional<std::string>` snapshot. Before the first error it returns `std::nullopt`. An empty error message is a present value.
- `getMessagesLastSecond()` uses a monotonic clock. Messages expire at exactly one second, including during idle periods. Log timestamps use local wall time with six fractional digits.
- Invalid log levels throw `std::invalid_argument`. File-open failures throw `std::ios_base::failure`.

## Generate a Visual Studio 2026 solution

With CMake 4.3 or newer and the Visual Studio x64 C++ tools, select a standard supported by the current logger.

```powershell
.\Generate-Solutions.ps1 -Standard 17 -Build
```

Use `-GoogleTest` to override the script's default source tree at `C:\Sandbox\googletest`. Generating and building the solution does not run the tests. The current source requires C++17 or newer.
