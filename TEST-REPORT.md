# CapSnagit v0.4.0-preview — development validation
Date: 2026-12-26 | Local executor: Linux x86_64

## Verified baseline
- Historical runs 51920587630 and 51920938784 failed at checkout before compiling (missing commit ref, SHA-1/SHA-256 mismatch). Fixed in fcab1e0; 51921154269 passed all four platforms.
- v0.2.0-preview 51930420643 passed all four targets.
- v0.3.0-preview revision `60493bc01f1a9483a74fcddffd94845f0b153968dbe172ac85d21cd58b0b3b8d`: [run 51963498171](https://github.com/leonardjohn/CapSnagit/actions/runs/51963498171) rechecked successfully before development. All four jobs succeeded, 12/12 CTest suites and three native packages confirmed. All 55 baseline source files matched the exact remote blob hashes.

## CI corrective revision
- Run [51970882395](https://github.com/leonardjohn/CapSnagit/actions/runs/51970882395): macOS ARM64 and Windows x64 passed all four CTest suites and packaging. Linux x64 failed in `global_hotkeys.cpp:89` because the hexadecimal literal ending in `e` and adjacent `+f` formed a single invalid preprocessing token. Replaced the literal expression with a typed named constant and spaced arithmetic; the exact corrective revision must pass the entire native CI matrix before further development. Intel macOS job was queued at time of correction. Added exact detached checkout from fetched history for future queued jobs, retaining the hash-format guard; this prevents a later branch move from silently changing a triggering revision. The older failed run may be superseded by the correction.

## Current candidate
| Check | Local result |
|---|---|
| Portable C++17 core with warnings as errors | PASS 28/28; corrected misleading-indentation warning and reran |
| Linear overlap differential | PASS 5,000 deterministic randomized oracle cases, plus periodic full-repeat rejection |
| Matrix traceability | PASS 95 unique rows; Markdown matches CSV |
| Source packaging and integrity | Complete explicit allowlist, archive/extraction validation and targeted marker scan |
| Qt geometry, codec, layer, project, catalog, preset and horizontal stitch tests | NOT RUN locally (Qt SDK/CMake unavailable); run exact revision in CI |
| Native hotkey validation and offscreen registration refusal | New CTest suite; NOT RUN locally |
| Native compile, CTest, deploy for all target platforms | Check exact candidate commit in GitHub Actions; do not advance milestone if any job fails |
| Native keyboard registration, real captures, permissions and device acceptance | NOT RUN; user acceptance after implementation |
| Comprehensive secret history scan, parser fuzzing, network audit, signing | NOT RUN |

Matrix: 1 portable core verified, 5 starter unverified, 33 preview partial, 49 planned, 4 local alternatives and 3 excluded. No row accepted for production.

## New coverage
- Preset JSON default behavior, persistent fixed coordinates, delay, output prompt, shortcut mapping, invalid/duplicate name and registration key, invalid region and schema, previous valid file/model preservation.
- Exact horizontal/vertical frame stitch with raw ARGB32 copy, including alpha; ambiguity, full repeat, dimension mismatch and mismatch rejection. Linear suffix/prefix search compared to brute-force oracle.
- Offscreen hotkey refusal, invalid/duplicate/empty key lists, idempotent stop, no default activation. Native Windows, macOS and Linux XCB code compiled by respective CI platforms; actual OS hotkeys are not exercised in headless tests.

## Limitations
Global shortcuts are opt-in every session, modifier pair fixed (Command+Shift on macOS; Control+Shift elsewhere) and F1–F11 configurable, require visible confirmation, disabled in Wayland/headless. Native conflicts/keyboard mappings and activation require live device checks. Presets require a display picker for fixed coordinates and output review; no saved display hardware identity. Guided scrolling requires manual external scroll during countdown, stationary region and exact overlap of at least 16 rows/columns. Automatic scrolling, two-axis grid assembly, dynamic/overlay seam correction and native Wayland portal are not implemented. Project format retains private originals and is unencrypted; editing/geometry, OCR, recording, advanced tools, catalog, privacy/security and production release gates remain open. No real sensitive content used. No full functional parity claim.
