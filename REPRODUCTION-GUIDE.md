# Reading and reproducing Compact V5 results

This release candidate contains the V5 production sources and a summary of the original evidence. The reported build used ESP32-C3, ESP-IDF 5.5.0, GCC 14.2.0 with -Os, and LTO disabled. See `BUILD/production-compiler-flags.json` for the archived compiler argument selection and `BUILD/BUILD-SCOPE.md` for dependency details.

## Verify an extracted copy

From the extracted public artifact folder, use Python 3.11 or later.

```text
python verify_manifest.py
```

## Read or integrate the core

- `SOURCE/V5/mlkem768.c` and `SOURCE/V5/mlkem768.h` contain the KEM core and API.
- `SOURCE/V5/checked.c` and `SOURCE/V5/checked.h` contain the checked wrapper. Build the production core without `MLKEM768_TEST_API`. The associated test-only header documents declarations gated by that build option.
- For firmware integration, place the two production C files and headers in a disposable ESP-IDF component and provide the surrounding application, target configuration, and platform RNG through the checked API contract. Compare generated measurements only after matching the study's scope and inputs.
- To reproduce the original linked-image hash, request the authorized frozen SDK/link inputs, memory layout and exact harness configuration from the corresponding author. The published flags and core source describe the archived configuration. A full historical firmware rebuild requires the separately controlled dependencies.

## Use the figures and benchmark summaries

- `BENCHMARK-SUMMARY/production-footprint.csv` covers the linked production core and includes a different row for the expanded benchmark core.
- `BENCHMARK-SUMMARY/paired-cycles-by-boot.csv` reports per-boot medians and differences for matched comparisons. These are aggregates and contain no individual timing windows.
- `BENCHMARK-SUMMARY/ablations.csv` and `schedule-modes.csv` describe the component and scheduling comparisons.
- `BENCHMARK-SUMMARY/iot-worker-summary.csv` and `iot-distribution-summary.csv` contain summary measurements for the full Scenario A and B runs. Scenario A used equal reservations for approximately one hour per version. Scenario B used different reservations for 901 seconds per version.
- Rendered figures are in `FIGURES/`. The archived analysis scripts are in `ANALYSIS-SCRIPTS/` for method inspection. Replaying these scripts against their original inputs requires authorized access to the reviewer data layout and its per-event observations. The public summaries and figures can be inspected directly.

Both scenarios and all isolated boot repetitions used one physical board. Compiler frame sizes, fresh-task peaks, worker peaks and worker reservations have different measurement scopes.
