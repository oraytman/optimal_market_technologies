# LoggerTestSuite

## Linux and WSL

Use Bash, CMake 3.21+, and a C++17 compiler. On Ubuntu, install build-essential,
cmake, libgtest-dev and libgmock-dev. Run from the project directory.

    bash run regression
    bash run defects
    bash run sanitizers
    bash run all
    bash run clean

The default is all. The regression group includes new unit tests by default.
The defects group runs the eight checks listed in tests/labels.cmake.
The sanitizers group runs ASan, TSan and UBSan when available. Failures still
return a nonzero exit code. The full suite writes results/linux.log and
results/linux.xml. Filtered runs add a suffix such as linux-regression.xml.
Set BUILD_DIR to reuse a compatible Linux build instead of build-linux.
Use a separate build directory for each compiler.

## PowerShell unit tests

From PowerShell, use Visual Studio C++ tools and CMake 3.21 or newer.

    .\run.cmd
    .\run.cmd regression
    .\run.cmd defects
    .\run.cmd clean

Both `.\run.cmd` and `.\run.cmd all` exclude the eight known defect checks.
Only `.\run.cmd defects` runs those checks in this runner. The dedicated build-windows-unit
directory disables sanitizer configuration, compilation and test registration.
Reports are saved in results as windows-unit, windows-regression or windows-defects
with .log and .xml extensions. Clean keeps reports. Check $LASTEXITCODE for failures.

BUILD_DIR, LOGGER_CONFIG and JOBS override the defaults. For an offline first
build, set $env:GOOGLETEST_ROOT to a GoogleTest source tree containing googlemock.

## Portable CMake commands (Windows, Linux and macOS)

Use CMake 3.21 or newer and a C++17 compiler. Use a separate build directory per platform.
Reports go to results/ with the platform name (windows, linux or macos) and .log and .xml extensions.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --target run_logger_tests --parallel 1
    cmake --build build --target clean_all_binaries

## Implementation selection

Both runners default to src/logger.cpp. Pass the filename first to select
an implementation, then optionally select a test group.

    bash run logger.cpp all
    bash run logger-new.cpp sanitizers
    .\run.cmd logger.cpp
    .\run.cmd logger-new.cpp defects

With CMake directly, use -DLOGGER_USE_NEW=OFF for the original (default)
or -DLOGGER_USE_NEW=ON for the corrected version. Both runners explicitly
set the option on every configure. The new implementation adds -new after
the platform in report names, for example windows-new-unit.xml or linux-new.log.
Its getLastError() returns an owned std::optional<std::string> snapshot.

## Logger sanitizer harnesses

Each sanitizer runs in its own process. CMake probes each runtime using a
Release build. Unavailable runtimes appear as skipped tests in both reports.
Use a fresh build directory after changing compilers or installing runtimes.

| Test | What it exercises |
| --- | --- |
| logger_asan | Empty and long mutable buffers and getLastError while input is alive |
| logger_tsan | Concurrent log calls from one writer and queries from one reader |
| logger_ubsan | Timestamp arithmetic, rolling counts and all four severities |

MSVC supports ASan. Use GCC or Clang with the relevant runtimes on Linux or
Apple Clang on macOS for additional coverage. WSL can use the Linux commands.
To run just the harnesses in a portable build directory, use

    cmake --build build --config Release --target logger_harnesses
    ctest --test-dir build -C Release -L harness --output-on-failure

For an individual harness, replace harness after -L with asan, tsan or ubsan.
The full run_logger_tests target writes the combined text and JUnit reports.

<details>
<summary>Historical notes for the corrected API only (inapplicable to this checkout)</summary>
# Optimal Market Technologies — corrected LoggerTestSuite

The original archive is unchanged. This revision fixes the logger and adapts all test callers to its new API.

## Changes
- Owned, optional error string returned by value: no error is std::nullopt.
- All shared mutable logger state protected by one mutex, including the log file, clock calls and rolling count. Caller-provided clock functions must be valid and non-reentrant; callers must keep input string views valid during log().
- Rolling count prunes all expired records on both log and query. The exact window is (now - 1 second, now].
- Separate injectable steady and wall clocks: elapsed time is immune to wall-clock corrections; displayed timestamps remain local time.
- Thread-safe local time conversion (localtime_r on POSIX, localtime_s on Windows) and bounded snprintf in the demonstration.
- Reject invalid severities with std::invalid_argument. File-open and detected write/flush errors throw std::ios_base::failure.
- Keep original append mode, timestamp precision and DEBUG/INFO flush behavior. WARN/ERROR remain buffered until a later flush/close. Each Logger instance serializes its own operations; cross-process and separate-instance writes to the same file are not coordinated. The logger does not promise disk durability or report errors that occur only during destructor-time flushing.

## Install / build in Ubuntu WSL2
Back up your current LoggerTestSuite before extracting the revised archive into C:\Sandbox\Optimal_Market_Technologies. To avoid stale build products, use a fresh build directory:

    cd /mnt/c/Sandbox/Optimal_Market_Technologies/LoggerTestSuite
    sudo apt update
    sudo apt install build-essential cmake ninja-build git libgtest-dev libgmock-dev libbenchmark-dev
    cmake -S . -B build-fixed -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
    cmake --build build-fixed -j
    ctest --test-dir build-fixed --output-on-failure

To run each category separately:

    ctest --test-dir build-fixed -L unit --output-on-failure
    ctest --test-dir build-fixed -L smoke --output-on-failure
    ctest --test-dir build-fixed -R logger_asan -V
    ctest --test-dir build-fixed -R logger_tsan -V
    ctest --test-dir build-fixed -R logger_ubsan -V
    ./build-fixed/logger_benchmark

The CMake project can use installed libraries or FetchContent to download pinned GoogleTest and Google Benchmark. Pass -DLOGGER_FETCH_DEPS=OFF to require installed libraries. Benchmark is optional (-DLOGGER_BUILD_BENCHMARKS=OFF). Sanitizers are supported on suitable GCC/Clang runtimes. Use WSL for the complete test harness because its temporary directory routines are POSIX-specific.

## Without CMake or dependencies
Rebuild your old executables; they do not contain these fixes.

    g++ -std=c++17 -Wall -Wextra -Wpedantic -pthread tools/smoke.cpp -o logger_smoke
    ./logger_smoke

    g++ -std=c++17 -g -O1 -pthread -fno-omit-frame-pointer -fsanitize=address tests/sanitizer_driver.cpp -o logger_asan
    ./logger_asan memory

    g++ -std=c++17 -g -O1 -pthread -fno-omit-frame-pointer -fsanitize=thread tests/sanitizer_driver.cpp -o logger_tsan
    TSAN_OPTIONS=halt_on_error=1 ./logger_tsan threads

    g++ -std=c++17 -g -O1 -pthread -fno-omit-frame-pointer -fsanitize=undefined tests/sanitizer_driver.cpp -o logger_ubsan
    UBSAN_OPTIONS=halt_on_error=1 ./logger_ubsan undefined

ASan and TSan must stay in separate executables. A successful driver exits 0, usually with no output. The validation environment could not run LeakSanitizer, so an ASan rerun disabled leak detection only for that environment; leave leak detection enabled on your computer unless the runtime specifically reports that it cannot run.

## API migration
Previous callers used a raw pointer:

    if (logger.getLastError() != NULL) ...

Now:

    if (const auto error = logger.getLastError()) {
        std::cout << *error << '\n';
    }

The optional holds an owned string snapshot. Counts return std::size_t; log() accepts string views. Clock dependencies default to standard clocks in production. Tests inject deterministic clock functions rather than replacing system calls.

## Results
See results/RESULTS.md, smoke-results.txt and sanitizer-results.txt for actual validation. The complete GoogleTest/Mock and Google Benchmark source was updated but could not be built or run here because the packages and CMake were absent.

</details>







