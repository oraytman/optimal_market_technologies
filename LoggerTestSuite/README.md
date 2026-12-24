# LoggerTestSuite

Run all tests from the project root with **one entry point, `run_all_tests.sh`**. Bash selects the toolchain and starts CMake. PowerShell uses CMake to read the same file directly. Each environment has a separate build directory.

## Quick start

| Environment | Full run | Compiler | Main build directory |
| --- | --- | --- | --- |
| Visual Studio 2026 Developer PowerShell | `cmake -P ./run_all_tests.sh` | MSVC | `build-windows-unit` |
| Git Bash on Windows | `bash ./run_all_tests.sh` | MSYS2 UCRT64 g++ | `build-gitbash` |
| Ubuntu in WSL or Linux | `bash ./run_all_tests.sh` | g++ | `build-linux` |

The default run builds the demo and runs the unit tests, smoke test and three harness scenarios. It stops with a nonzero exit code on failure. Run the demo separately to write eight example records to `app.log`.

### PowerShell

Install Visual Studio 2026 with Desktop development with C++, CMake tools, and C++ AddressSanitizer. Use Visual Studio's CMake with support for the Visual Studio 18 2026 generator. If CMake is unavailable on your PATH, use this example for Community Edition.

```powershell
$cmake = "$env:ProgramFiles\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
& $cmake -P ./run_all_tests.sh -- all
$LASTEXITCODE
```

MSVC builds GoogleTest from source to avoid linking MinGW libraries. The first build needs Git and access to GitHub unless you set `$env:GOOGLETEST_ROOT` to a local GoogleTest source directory containing GoogleMock.

### Git Bash

Install these packages from an **MSYS2 UCRT64 terminal**.

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,gtest}
```

Then open **Git Bash** in the project directory and run `bash ./run_all_tests.sh`. The runner prepends `/c/msys64/ucrt64/bin` to PATH. Set `UCRT64_BIN` if MSYS2 is installed elsewhere. This build uses Ninja and g++ throughout.

### WSL / Ubuntu

Run these commands inside Ubuntu. If you cloned elsewhere, adjust the path.

```bash
sudo apt update
sudo apt install -y build-essential cmake git libgtest-dev libgmock-dev
cd /mnt/c/Sandbox/optimal_market_technologies/LoggerTestSuite
bash ./run_all_tests.sh
```

Use CMake 3.21 or later and GCC with ASan, UBSan and TSan runtimes. For faster builds on WSL, keep a checkout under your Linux home directory.

## Run a specific suite

Replace `flood` below with any mode in the table. In PowerShell, keep the standalone `--` before the mode.

```powershell
cmake -P ./run_all_tests.sh -- flood
```

```bash
bash ./run_all_tests.sh flood
```

| Mode | Action |
| --- | --- |
| `all` | Run the unit suite, smoke test and harness. This is the default. |
| `unit` | Run every GoogleTest case, including historical defects. |
| `regression`, `defects` | Select a group from [tests/labels.cmake](tests/labels.cmake). Both groups should pass. |
| `smoke` | Run the standalone smoke test. |
| `flood` | Run only the sustained login failure simulation. |
| `demo` | Build and execute `logger_demo` without GoogleTest or sanitizers. |
| `harness`, `sanitizers` | Run the three harness scenarios with the platform coverage below. |
| `clean` | Clean this platform's unit, demo and harness builds. Keep CMake caches and reports. |
| `clean-all` | Remove generated builds, dependencies, solutions, demo logs and reports across platforms. Preview with `cmake -DDRY_RUN=ON -P clean-all.cmake`. |

## Compare test results

The current Windows and Linux suites each have **46 GoogleTest cases plus one smoke test**. Earlier Linux reports listed the 46 unit cases separately from smoke. Windows tests exclusive file locking. Linux tests a failed write to `/dev/full`. Permission-dependent cases can be skipped when the filesystem or current user bypasses restrictions. Check the skipped count in the XML report.

The harness runs separately. Each platform exercises memory, concurrency and arithmetic scenarios, with different instrumentation.

| Platform | Harness coverage |
| --- | --- |
| PowerShell / MSVC | AddressSanitizer on all three scenarios |
| Git Bash / UCRT64 g++ | Functional checks without sanitizer instrumentation |
| WSL / Linux g++ | AddressSanitizer, ThreadSanitizer and UndefinedBehaviorSanitizer in separate executables |

CTest writes text logs and JUnit XML under `results/`. Look for `windows-all`, `gitbash-all` or `linux-all` plus a separate `-harness` report on Windows or `-sanitizers` on Linux. The `-all` report covers unit and smoke tests. Selective runs use the mode name.

## Configuration

- `LOGGER_CONFIG` defaults to Release. `JOBS` defaults to two parallel build jobs.
- `BUILD_DIR`, `DEMO_BUILD_DIR` and `SANITIZER_BUILD_DIR` override the build paths. Use separate directories for each compiler and mode.
- `GOOGLETEST_ROOT` selects a local GoogleTest source tree. Otherwise CMake can fetch v1.15.2 when no compatible package is available.
- Visual Studio can also open the project folder using [CMakePresets.json](CMakePresets.json). Use the runner above for harness checks.

## Logger behavior

[Logger](src/logger.cpp) supports `log()` and chained `operator<<` entries. Consecutive identical messages with the same severity and component share a one-second window. A different record, a new window, or logger destruction writes a pending repeat summary. The flood test simulates 3,000 failed-login records followed by one success and verifies seven output lines without making network requests.

The rolling count includes suppressed calls and uses a monotonic clock. Log timestamps use local wall time with six fractional digits. `getLastError()` returns an owned optional string. Invalid levels throw `std::invalid_argument`, and file-open failures throw `std::ios_base::failure`.
