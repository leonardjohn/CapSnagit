# CapSnagit v0.5.0-preview — development validation
Date: 2026-12-27 (user local timezone) | Source changes via private GitHub connection; local executor offline

## Verified baseline before advancement
- Historical checkout errors 51920587630 and 51920938784 were corrected in fcab1e0 and verified by successful run 51921154269.
- v0.3.0-preview [51963498171](https://github.com/leonardjohn/CapSnagit/actions/runs/51963498171) passed all four platforms.
- v0.4.0-preview: 51970882395 had GCC X11 keysym token error and delayed Intel checkout mismatch. Corrected key expression and exact detached trigger checkout in `d79c339da1498418020b4ef1cea09ba36f3331c2a036edb14bfda2831ff0e0af`.
- [51971466317](https://github.com/leonardjohn/CapSnagit/actions/runs/51971466317), attempt 1: Linux, Windows and Apple Silicon passed; Intel cancelled while queued, before any build step. Retried unsuccessful job(s); attempt 2 concluded SUCCESS, all four platforms, 16/16 CTest suites across platforms, all three native artifacts confirmed: Intel 17922460431, ARM64 17920982039, Windows 17921461741. Exact remote 62 files verified against prior local baseline, 28 core checks passed (including 5,000 differential overlap cases), matrix validated. No build errors left in baseline.

## Candidate v0.5.0-preview
| Check | Result before push |
|---|---|
| Baseline exact revision and CI gate | PASS, all four native jobs |
| Feature matrix 95 rows and render | JS traceability rendering compared byte-for-byte with baseline canonical output and regenerated; CI Python validation required |
| Local compile/core/tests/package | NOT RUN for this candidate; executor disconnected. Prior 28 core checks passed on baseline; core unchanged. |
| Current native compilation / CTest / package | Pending exact revision in four-platform CI; must pass before advancement |
| Source package | CI Linux verifies allowlist against tracked files, archive integrity and SHA-256; pending |
| Native live capture/hotkeys/recording/gesture acceptance | NOT RUN; user real-device tests later |
| Comprehensive history scan, parser fuzzing, network audit, signing | NOT RUN |

95 requirements: 1 core verified, 5 starter unverified, 40 preview partial, 42 planned, 4 local alternatives, 3 excluded. No production certification.

## New automated coverage (implemented, CI pending)
- Bounded freehand path points, invalid/overlimit/endpoints, translation, immutable original, undo; marker/callout/step, ordered atomic step renumber and undo, filled shapes and spotlight, soft blur.
- Schema 1 compatibility, schema 2 advanced roundtrip and mismatched schema preserves document. Strict field and coordinate validation.
- Exact band cut-out source pixels/alpha, whole-axis rejection, border/shadow placement.
- Secure PNG requires visible solid cover and refuses hidden privacy effects. Synthetic lens duplicate test verifies pre-mask and final cover prevent red pixels being replicated in output; reopened PNG lacks source text metadata, no overwrite, private original unchanged.

## Limitations
Gesture tests are not live; paths cap at 512 points. Width controls fixed 2× magnify outline, blur softness or spotlight intensity; marker alpha capped. Callout text/markers can clip on small canvases; direct manipulation, theme presets, stamps, font/layout controls, pan/zoom and additional seam/edge styles pending. Geometry derivatives explicitly bake visible layers; hidden layers may be discarded, undo bounded. Secure output only PNG using visible solid covers; cannot infer unmasked content or duplicates already baked earlier; requires review and security validation. Ordinary blur/pixelation and private .capsnap projects are not secure redaction. Older readers refuse advanced schema 2; no encrypted storage. No full functional parity or hardware certification.
