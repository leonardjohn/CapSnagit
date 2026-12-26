# CapSnagit v0.7.0-preview — development validation
Private repository; local executor offline. Candidate native CI required before advancement.

## Verified baseline and corrected historical errors
- Historical checkout errors 51920587630 and 51920938784 corrected in fcab1e0; later 51921154269 successful.
- v0.4.0-preview 51970882395 exposed GCC X11 keysym token and delayed checkout mismatch; fixed in d79c339da1498418020b4ef1cea09ba36f3331c2a036edb14bfda2831ff0e0af. 51971466317 attempt 2 successful all platforms; Intel queued cancellation retried.
- v0.5.0-preview run 51976178166 successful all platforms, 16/16 suites.
- v0.6.0-preview exact commit 87e0b55758fb8c093af719a298766a104c47856cdb13370b7d3a784021497f84, [run 51979767098](https://github.com/leonardjohn/CapSnagit/actions/runs/51979767098): SUCCESS Linux x64, Apple Silicon, Intel macOS, Windows x64, 20/20 CTest suite executions, 67-file source archive and all native artifacts. Artifact IDs: Intel 17924299526, ARM 17924012670, Windows 17924396596, source 17924278709. Source SHA-256 f502772e416c1edc0af0d16eeaaa07c2a35f6dae1e3dc322b8536d2b9f5d0c52. No unresolved baseline CI errors.

## Candidate v0.7.0-preview
| Check | Evidence before push |
|---|---|
| Baseline exact revision and native CI | PASS, four platforms |
| Traceability | 95 rows; canonical rendering checked against baseline; CI Python verification pending |
| Local executor compile/runtime | NOT RUN; executor offline |
| Candidate native compile, CTest, package | Pending exact-revision CI, 6 CTest suites per platform expected |
| Source package | Explicit 72-file allowlist, CI compares tracked files and verifies archive |
| Live capture/permission/timing, PDF viewers, OCR and recording | NOT RUN; final device acceptance |
| Security/performance, fuzzing, signing | NOT RUN |

95 requirements: 1 core verified, 5 starter unverified, 49 preview partial, 33 planned, 4 local alternatives, 3 excluded.

## Added automated coverage (implemented, CI pending)
- Disjoint regions, exact physical pixels/alpha, zero unselected gaps and no source text metadata; overlap, invalid and count rejection.
- Sequence gate refuses inactive/invalid sessions, count limit and stale callbacks after stop. No real capture timer/device exercised by synthetic tests.
- Guide fresh opaque flattened snapshots, metadata removal, marker/order, text and combined pixel limit, schema roundtrip, truncated/trailing/unknown/invalid manifest and PNG dimension mismatch, preserve prior model and no unapproved overwrite.
- QPdfWriter local PDF framing/page-object count, layout modes, no inherited source textual sentinel and overwrite refusal; actual typography, page contents and visual/privacy review require independent viewer tests.
- Existing core/image/OCR/hotkey/offscreen smoke suites retained.

## Known limitations
Delayed menu capture takes a whole selected display; OS may omit transients. Multiple areas support one display and exact non-overlapping regions, not arbitrary polygons. Visible timed/manual session can include its controller in captured content; protected/black frames require review. No automatic click/event hook, no input logging, no time-lapse video encoding. Source is fixed; app has no background persistence. Guide uses opaque flattened snapshots, not editable original image layers; white compositing removes alpha. Two A4 layouts and 32-step/32-Mi-pixel limit; viewer legibility and metadata/pixel privacy audit pending. PDF not certified redacted; review every image and description. Private .capguide is plaintext, not encryption, secure deletion or multi-process conflict control. Real-device acceptance remains unperformed.
