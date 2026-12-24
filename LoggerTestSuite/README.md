# Logger Test Suite

## Running the tests

The **flood simulation** is already included as a standalone unit test in the test suite. It runs **automatically** whenever the full suite is executed; no separate flood-test command is required.

From the repository root:

```bash
./run_all_tests.sh all           # Cross-platform Bash (Windows Git Bash, Linux)
./run_all_tests_linux.sh all     # Linux
```

Both scripts also accept `flood` or `--flood` as a **convenience alias for `all`**. It runs the entire test suite, including the flood simulation, and does **not** isolate the flood test:

```bash
./run_all_tests.sh --flood
./run_all_tests_linux.sh --flood
```

Additional modes: `regression`, `defects`, `demo`, `sanitizers`, `clean`, and `clean-all`. The `demo` mode selects the CMake target `run_logger_demo` and requires that target to exist in the project. Use `--help` to see all modes.

The flood simulation's exact test executable/name and test-specific configuration are not specified here. The scripts rely on the existing `run_logger_tests` CMake target to execute it as part of the full suite.
