# CapSnagit v0.2.0-preview — development validation
Date: 2026-12-26 | Local execution: Linux x86_64, GCC 14.2, Python 3.12

## Prior verified baseline
Revision `fcab1e085fc4f07cdfad190d015e580d447a1eb5cc0bf14fe8b984907db1f611` (v0.1.0-preview): [GitHub Actions run 51921154269](https://github.com/leonardjohn/CapSnagit/actions/runs/51921154269) passed all four native build/CTest jobs. Three private acceptance ZIP artifacts were reported, for Intel Mac, Apple Silicon Mac and Windows x64. This evidence does not apply automatically to changed source.

## Current candidate
| Check | Result |
|---|---|
| C++17 portable build with warnings as errors | PASS |
| Core checks including unique/ambiguous overlap | PASS: 26/26 |
| Requirements validation | PASS: 95 distinct rows and matching generated Markdown |
| Qt image/capture-geometry/SQLite catalog tests | New automated cases added; NOT RUN locally (Qt SDK and CMake unavailable) |
| Qt GUI smoke and media console | NOT RUN locally |
| Native package CI for this candidate | Check the exact pushed commit in GitHub Actions; compilation, CTest and SQL plugin deployment must pass |
| Live capture, recording and permission tests (all target OSs) | NOT RUN |
| Comprehensive Gitleaks history scan | NOT RUN (binary unavailable) |
| Production signing/notarization, runtime traffic audit | NOT RUN |

Matrix: 1 portable core verified, 5 starter unverified, 25 preview partial, 57 planned, 4 local alternatives and 3 excluded. No row accepted for production.

New synthetic Qt fixtures verify exact pixel crop, invalid crop, mixed-scale negative-origin composition, transparent gaps, overlap and oversized geometry rejection, catalog image roundtrip, empty tags, metadata/title/date search, favorites, trash/restore, reopening and media identifier validation. CI tests do not simulate real screen sources. Actual hardware verification remains mandatory.

Limitations: frozen-frame region rather than live global overlay; same-session repeat only; display composites are logical-scaled rather than original mixed-DPI pixels; selected-window snapshot is experimental and backend-dependent; protected content may be blank; Wayland disabled; manual vertical stitching with unique exact overlap only; raster edits rather than editable layers; optional unbundled Tesseract; video-only experimental recording; flattened local snapshots with no thumbnail index, backup, quota, purge or crash reconciliation. No automatic capture persistence. Ordinary image export is not a certified redaction workflow. No signing or complete functional parity. Temporary media is not crash-recoverable; use synthetic fixtures. Export existing-file checks are not cross-process race-proof no-clobber protection.
