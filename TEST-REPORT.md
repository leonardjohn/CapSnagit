# CapSnagit v0.3.0-preview — development validation
Date: 2026-12-26 | Local executor: Linux x86_64

## Baseline and resolved historical failures
- Run [51920587630](https://github.com/leonardjohn/CapSnagit/actions/runs/51920587630): all four jobs failed at checkout before compilation; Git could not find the remote commit reference.
- Run [51920938784](https://github.com/leonardjohn/CapSnagit/actions/runs/51920938784): all four jobs failed at checkout; Git reported client SHA-1 / server SHA-256 algorithm mismatch.
- Fix commit `fcab1e085fc4f07cdfad190d015e580d447a1eb5cc0bf14fe8b984907db1f611`: Git object-format initialization before checkout, exact triggering SHA verification. Run [51921154269](https://github.com/leonardjohn/CapSnagit/actions/runs/51921154269) succeeded on all four platforms.
- Prior preview baseline `56e5580795760175204cef95a975abaa21a72235c56c67ba1963d5f77dd5db06`: [51930420643](https://github.com/leonardjohn/CapSnagit/actions/runs/51930420643) succeeded on all four targets, 12/12 CTest suites passed, three native preview artifacts produced. Rechecked both historical failure logs and the later successful job steps. Current source starts from that exact verified baseline (48/48 prior file hashes matched). No reruns or changes to historical records needed.

## Candidate verification
| Check | Result |
|---|---|
| Portable C++17 core checks | PASS 26/26 |
| Matrix traceability | PASS 95 unique rows; generated Markdown matches CSV |
| Qt image/capture/library tests | Prior version passed in CI; changed source NOT RUN locally, Qt/CMake unavailable |
| Editable annotation, project format and invalid-input tests | Added to CTest; NOT RUN locally |
| Qt GUI offscreen smoke | NOT RUN locally |
| Native compile, CTest, deployment checks | See CI run for exact candidate commit; not assumed from prior success |
| Live device and interactive UI acceptance | NOT RUN |
| Comprehensive Gitleaks history scan | NOT RUN, tool unavailable |
| Signing/notarization, runtime traffic audit, fuzz testing | NOT RUN |

Matrix: 1 portable core verified, 5 starter unverified, 28 preview partial, 54 planned, 4 local alternatives and 3 excluded. No row accepted for production.

New synthetic Qt tests cover editable layer creation, render order, visibility, geometry/color/text updates, removal, undo/redo, layer count, original preservation, distinct derived base, standalone private file roundtrip, explicit replacement, malformed framing/length/schema/tool rejection and workspace preservation. Project tests use an offscreen Qt Gui application for font rendering. No cross-host font pixel equivalence is claimed.

## Limitations
Layer manager uses numeric coordinates and editable parameters, not direct canvas object selection or an entirely non-destructive geometry graph. Geometry operations explicitly bake visible layers and discard hidden ones; undo may recover them within the 20-state/96 MiB per-stack session cap. .capsnap retains original and hidden pixels, is unencrypted, does not persist undo history, and is bounded to 100 layers, 256 MiB file and 64 Mi combined pixels. Cross-host exchange, fonts, performance, high bit depths, robust fuzzing and malicious image parser testing remain pending. Flattened export is not a certified secure-redaction workflow. Project catalog integration is planned.

Other gaps: live global capture overlay; automatic scrolling, persistent presets, global hotkeys, advanced annotation tools, native OS capture verification, Wayland portal, full OCR/intelligence, video audio/webcam/trimming, library purge/backup/quota, production signing and complete parity. No sensitive live captures used in fixtures. File replacement guard is not cross-process race-proof.
