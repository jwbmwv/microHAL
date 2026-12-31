# microHAL Documentation

## Overview

- [Project README](../README.md): features, usage, and requirements.
- [Architecture](architecture.md): compile-time dispatch and peripheral layers.
- [API stability](api_stability.md): public API contracts and release boundaries.

## Development

- [Contributing](../CONTRIBUTING.md): shared hosted presets, formatting,
  static analysis, documentation, and pull-request checks.
- [API coverage](api_coverage_scorecard.md): validation scope and gaps.
- [Vendor validation](vendor_validation.md): real-SDK validation and evidence.

## API documentation

- [Small app guide](small_app_guide.md): practical peripheral usage.
- [Capabilities](capability_matrix.md): supported backend/peripheral combinations.
- [Vendor backends](vendor_backend.md): implementing a backend for a vendor SDK.

Generate the API reference with Doxygen and Graphviz:

```bash
bash scripts/generate_docs.sh
```

Open `docs/doxygen/html/index.html`. Warnings are retained in
`docs/doxygen/doxygen-warnings.log`; generated output is not committed.

## Integration and support

- [SDK requirements](backend_sdk_requirements.md): target dependencies.
- [Zephyr module](zephyr_module.md): west and application integration.
- [Examples](../examples/): hosted and backend-specific usage.
- [Diagrams](diagrams/README.md): architecture diagrams and generation.
