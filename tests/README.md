# Tests

Run with `ctest --test-dir build --output-on-failure`. Tests are plain `assert()` programs in `tests/unit/`,
listed in `CMakeLists.txt`. Those that need PostgreSQL are skipped unless `TEST_DATABASE_URL` is set.
Do not add a test framework without agreement.
