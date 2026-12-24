# LoggerTestSuite

All launchers use [run_all_tests.sh](run_all_tests.sh) from the project root. Bash selects the toolchain and starts CMake. PowerShell uses CMake to read the same file directly. Each environment has a separate build directory.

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

From ordinary PowerShell or Command Prompt, `.\run_all_tests.cmd` locates Visual Studio 2026 and forwards the selected mode to the same runner. Use `.\run-harness.cmd` for the MSVC harness alone or `.\run_all_tests.cmd --with-wsl` for WSL followed by MSVC. The combined command fails if either suite fails.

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
| `benchmark` | Run seven repetitions of each Google Benchmark workload. |
| `coverage` | Rebuild and run instrumented unit and smoke tests on Linux or WSL, then generate LCOV and HTML reports. |
| `clean` | Clean this platform's unit, demo and harness builds. Keep CMake caches and reports. |
| `clean-all` | Remove generated builds, dependencies, solutions, demo logs and reports across platforms. Preview with `cmake -DDRY_RUN=ON -P clean-all.cmake`. |

## Verified test results

The final Release runs on 2026-12-24 passed **153 of 153 checks** with no skips under default settings. The combined `--with-wsl` launcher ran Linux and MSVC, and Git Bash ran separately. The standalone `run-harness.cmd` also passed all three MSVC scenarios. That repeat is excluded from the total.

| Environment | Unit | Smoke | Harness | Instrumentation |
| --- | ---: | ---: | ---: | --- |
| Visual Studio 2026 x64, MSVC 19.52.37032 | 47/47 | 1/1 | 3/3 | AddressSanitizer on all scenarios |
| Native Git Bash, MinGW UCRT64 g++ 16.2.0 | 47/47 | 1/1 | 3/3 | Functional checks only |
| WSL Ubuntu, Linux g++ 13.3.0 | 47/47 | 1/1 | 3/3 | ASan for memory, TSan for concurrency and UBSan for arithmetic. |

An earlier WSL TSan run reported `FATAL: ThreadSanitizer: unexpected memory mapping` at startup. The final run passed without a workaround. If the startup failure recurs, this previously successful diagnostic command disables address randomization for CTest and its children only. It leaves system settings and the default runner unchanged.

```bash
setarch x86_64 -R ctest --test-dir build-linux-sanitizers -L sanitizer --output-on-failure --output-junit "$PWD/results/linux-fixed-layout.xml"
```

Demo mode passed on all three platforms. Each run appended five quotes, two rejected orders and a heartbeat to `app.log` (24 records total), reported eight messages and identified order 10002 for GLOBEX as the last error.

Each unit suite includes 39 regression and 8 defect cases. Windows covers exclusive file locking and Linux covers failed writes to `/dev/full`. Permission-dependent cases can skip on other systems.

CTest writes text logs and JUnit XML under `results/`. Look for `windows-all`, `gitbash-all` or `linux-all` plus a separate `-harness` report on Windows or `-sanitizers` on Linux. The `-all` report covers unit and smoke tests. Selective runs use the mode name.

## Performance and coverage

On Ubuntu, install the optional tools and run the modes separately.

```bash
sudo apt install libbenchmark-dev lcov
bash ./run_all_tests.sh benchmark
bash ./run_all_tests.sh coverage
```

### Google Benchmark

The comparison used WSL Ubuntu, GCC 13.3, Release and Google Benchmark 1.8.3. Both runs used the same [workloads](benchmarks/logger_benchmark.cpp) and a minimum of 0.1 seconds per repetition. Values are median CPU nanoseconds per iteration across seven repetitions. The baseline used the mutex-protected list size immediately before the atomic change.

| Single-thread workload | Before | After |
| --- | ---: | ---: |
| Read the size of a one-element list | 5.03 | 0.226 |
| Push and remove one item | 25.6 | 25.5 |
| Log a repeated INFO message to /dev/null | 66.0 | 65.8 |

The isolated size read improved. Push/pop and repeated logging changed by less than 1%. These measurements do not establish a throughput gain under contention or on disk. The packaged benchmark library reported a debug build, so treat absolute timings as indicative. The runner overwrites `results/benchmark-GNU.json` on each GCC run. Save a copy before comparing revisions.

### LCOV

All 48 instrumented tests passed. LCOV 2.0 reported **98.4% line coverage (120/122)** and **100% function coverage (24/24)**. LCOV warned about an unexecuted block on a hit line in `logger.cpp` at line 125. These figures use its default line accounting.

Coverage uses a separate Debug build in `build-linux-coverage`, resets counters before each run and filters the report to `src/`. Open `results/coverage/html/index.html` or use `results/coverage/logger.info` for tooling.

## Configuration

- `LOGGER_CONFIG` defaults to Release. `JOBS` defaults to two parallel build jobs.
- `BUILD_DIR`, `DEMO_BUILD_DIR` and `SANITIZER_BUILD_DIR` override the build paths. Use separate directories for each compiler and mode.
- `GOOGLETEST_ROOT` selects a local GoogleTest source tree. Otherwise CMake can fetch v1.15.2 when no compatible package is available.
- Visual Studio can also open the project folder using [CMakePresets.json](CMakePresets.json). Use the runner above for harness checks.

## Logger behavior

[Logger](src/logger.cpp) supports `log()` and chained `operator<<` entries. Consecutive identical messages with the same severity and component share a one-second window. A different record, a new window, or logger destruction writes a pending repeat summary. The flood test simulates 3,000 failed-login records followed by one success and verifies seven output lines without making network requests.

List mutations hold a mutex and publish the resulting size through a relaxed atomic. A size read gives a count only. The logger mutex still protects expiration and counting as one operation, file writes, last-error snapshots and the repeat count together with its message and timestamps.

The rolling count includes suppressed calls and uses a monotonic clock. Log timestamps use local wall time with six fractional digits. `getLastError()` returns an owned optional string. Invalid levels throw `std::invalid_argument`, and file-open failures throw `std::ios_base::failure`.
