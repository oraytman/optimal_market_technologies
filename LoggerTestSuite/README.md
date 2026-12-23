# LoggerTestSuite

The C++17 unit tests, demo and sanitizer harnesses use `src/logger.cpp`.
It serializes access to each logger and copies error messages. The pointer returned by
`getLastError()` lasts until the next call to that getter on the same thread or thread exit.
Use CMake 3.21 or newer and run commands from the project root.

Run `./run_logger_tests sanitizers` to test the same implementation.

> [!WARNING]
> **ThreadSanitizer (TSan) and UndefinedBehaviorSanitizer (UBSan) are not implemented in the native Windows 11 runners.** Use Linux or WSL for both.
> The MSVC harness uses AddressSanitizer (ASan) only. Its `threads` and `undefined` scenarios exercise those code paths under ASan. A passing run provides no TSan or UBSan coverage.

## Windows 11 with Visual Studio

Install the x64 C++ tools, CMake and the MSVC AddressSanitizer component. In PowerShell or Command Prompt, choose a command below.

| Command | Runs |
| --- | --- |
| `.\run_logger_tests.cmd` | Unit tests excluding known defects, same as `all` |
| `.\run_logger_tests.cmd regression` | Regression tests |
| `.\run_logger_tests.cmd defects` | Eight known defect checks listed in `tests/labels.cmake` |
| `.\run_logger_tests.cmd harness` | Memory, threading and arithmetic scenarios under ASan |
| `.\run_logger_tests.cmd clean` | Cleans the unit build and keeps reports |

Check `$LASTEXITCODE` in PowerShell. Unit runs write text and JUnit reports to `results/windows-<suite>.log` and `.xml`. The default suite uses `unit`. The harness writes `results/windows-harness.log` and a separate log per scenario.

Override `build-windows-unit`, Release and one build job with `BUILD_DIR`, `LOGGER_CONFIG` and `JOBS`. For offline builds, set `GOOGLETEST_ROOT` to a GoogleTest source tree containing GoogleMock.

## Windows 11 with Git Bash

The Bash runner uses MSYS2 UCRT64 from `/c/msys64/ucrt64/bin` when available. Set `UCRT64_BIN` for another location. It defaults to regression tests. In Git Bash, `./run_logger_tests sanitizers` builds the Visual Studio ASan harness in `build-windows-sanitizers` without building GoogleTest or GoogleMock. Use WSL for TSan and UBSan.

```bash
./run_logger_tests regression
./run_logger_tests defects
./run_logger_tests clean
```

## Linux, WSL and macOS

Use separate build directories for each platform and compiler. On Ubuntu, install `build-essential`, `cmake`, `libgtest-dev` and `libgmock-dev`.

```bash
bash run_logger_tests regression
bash run_logger_tests defects
bash run_logger_tests all
```

On these platforms, `all` runs all unit tests including known defects. Reports use the platform and test label in `results/`.

### Sanitizers on Linux or WSL

Run `bash run_logger_tests sanitizers` to build and run the sanitizer tests in
`build-linux-sanitizers` without GoogleTest. Linux reports go to
`results/linux-sanitizers.log` and `results/linux-sanitizers.xml`.
Pass `-DLOGGER_ENABLE_TSAN=OFF` to omit TSan or `-DLOGGER_ENABLE_TSAN=ON` to restore it.

Use GCC or Clang with the sanitizer runtimes installed. Build and run the three executables separately from the unit suite.

```bash
cmake -S . -B build-linux-sanitizers -DLOGGER_BUILD_UNIT_TESTS=OFF -DLOGGER_BUILD_SANITIZERS=ON -DLOGGER_ENABLE_TSAN=ON
cmake --build build-linux-sanitizers --target logger_asan logger_tsan logger_ubsan
ctest --test-dir build-linux-sanitizers -L sanitizer --no-tests=error --output-on-failure
```

To run one check, replace `-L sanitizer` with `-R logger_tsan`, `-R logger_ubsan` or `-R logger_asan`.

## Generate Visual Studio 2026 solutions

Use PowerShell in the project root with Visual Studio 2026 x64 C++ tools and CMake 4.3 or newer.

```powershell
.\Generate-Solutions.ps1
.\Generate-Solutions.ps1 -Standard 98 -Build
.\Generate-Solutions.ps1 -Standard 20 -Build
Start-Process .\solutions\cpp20\LoggerTestSuite.slnx
```

Omit -Standard to generate all eight solutions. Add -Build to compile the Release target. Generation and compilation do not run tests.

- 98, 03, 11 and 14 use MSYS2 UCRT64 GCC inside a Visual Studio custom project. Set UCRT64_BIN if installed outside C:\msys64\ucrt64\bin. The logger_demo target builds src/logger.cpp directly. In C++98 and C++03, getLastError() uses a per-instance snapshot valid until the next getter call on that logger or its destruction.
- 17, 20, 23 and latest use MSVC and build logger_tests with GoogleTest and GoogleMock. Pass -GoogleTest to override C:\Sandbox\googletest. The latest mode tracks the installed compiler's draft standard.

Keep each solution in its solutions\cpp<mode> directory alongside the generated projects. Regenerate after moving the source tree.
