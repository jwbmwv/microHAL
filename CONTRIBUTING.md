# Contributing to microHAL

## Getting started

Use a C++20 compiler, CMake 3.25 or newer, Ninja, and Bash for the shared
micrOSAL, microLA, and microHAL contributor workflow. microHAL's hosted presets
exercise all backends without requiring vendor SDKs. First [install microUtil
core](README.md#using-it) and set `CMAKE_PREFIX_PATH` and `MICROUTIL_INCLUDE_DIR`
as shown there.

The manual library configuration still supports CMake 3.24 or newer; presets
do not raise the downstream library requirement.

## Build and test

Run these commands from the repository root:

```bash
cmake --preset host-debug
cmake --build --preset host-debug --parallel 2
ctest --preset host-debug
```

Use `host-release` in all three commands for an optimized build. Both presets
enable tests and examples, export a compilation database, and write to
`build/<preset>`. Tests fail if none are registered and print failures.
Existing manual builds and vendor-specific presets remain supported.

For a mock-only host build:

```bash
cmake --preset host-debug -DMICROHAL_BACKENDS=MOCK
```

Reconfigure with `-DMICROHAL_BACKENDS=` to restore all backends in an existing
build directory. See the [SDK requirements](docs/backend_sdk_requirements.md)
and [vendor validation guide](docs/vendor_validation.md) for real targets.

## Formatting and static analysis

```bash
CLANG_FORMAT=clang-format-18 bash scripts/format.sh --check
BUILD_DIR=build/host-debug CLANG_TIDY=clang-tidy-18 bash scripts/tidy.sh
```

Omit `--check` to apply formatting. microHAL uses its own `.clang-format`,
`.clang-tidy`, and `.editorconfig` settings. Static analysis uses Python 3 to read
the configured compilation database, so generated and unavailable translation
units are not analyzed as standalone sources. `TIDY_INCLUDE_REGEX` can select
a focused slice, and additional arguments are passed to clang-tidy.

## Documentation

Start at the [documentation index](docs/README.md). With Doxygen 1.9.8+ and Graphviz
installed:

```bash
bash scripts/generate_docs.sh
```

Generated HTML is at `docs/doxygen/html/index.html`; diagnostics are retained in
`docs/doxygen/doxygen-warnings.log`. Generation or missing-output failures are
errors. Doxygen warnings are reported separately, not treated as a new
documentation-coverage gate. The generator reads the release version from
`VERSION`. Generated output must not be committed.

Document public contracts at declarations and implementation reasoning only
where needed. Update directly affected documentation alongside code changes.

## Pull requests and release checks

- Follow the architecture and change rules in [AGENTS.md](AGENTS.md).
- Preserve public APIs, compile-time selection, bindings, and interrupt contracts.
- Run relevant tests and report exact commands, compiler, backend, and build type.
- Keep existing CI job identifiers and specialized vendor checks intact.
- Report skipped checks and unrelated failures; hosted tests are not hardware proof.
- Follow [API stability](docs/api_stability.md) and
  [vendor validation](docs/vendor_validation.md) for release evidence.
- Keep `VERSION`, the public version header, and release metadata synchronized.

## Contribution licensing

Submit only material you have the right to contribute under the
[Apache License 2.0](LICENSE). First-party contributions use Apache-2.0
exclusively. Preserve third-party notices and identify the origin and
license of any bundled dependency. Follow the [file header rules](AGENTS.md)
and run `python3 scripts/check_licenses.py` with REUSE installed.
