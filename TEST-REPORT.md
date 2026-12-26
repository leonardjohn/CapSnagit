# CapSnagit v0.6.0-preview — development validation
Source changes via private GitHub connection; local executor offline.

## Verified baseline before advancement
- Historical checkout errors 51920587630 and 51920938784 corrected in fcab1e0; subsequent 51921154269 success.
- v0.3.0-preview run 51963498171 passed all four platforms.
- v0.4.0-preview run 51970882395 exposed GCC X11 keysym token and delayed checkout mismatch; fixed in d79c339da1498418020b4ef1cea09ba36f3331c2a036edb14bfda2831ff0e0af. Run 51971466317 attempt 2 passed all four platforms (Intel job initially cancelled in queue, retried).
- v0.5.0-preview commit 4567ca8b29d666cf28731c4bc22de389d783ae7e85dea46a0036aeaf87f3f809, [run 51976178166](https://github.com/leonardjohn/CapSnagit/actions/runs/51976178166): SUCCESS, four platforms, 16/16 CTest suite executions, three native artifacts (Intel 17923077085, ARM 17921739976, Windows 17922657737), source 17922828795. Source SHA-256: 467669ef640d640cb3d3badbef8e8d1e3c33276a43886a05e0ae3692dc2092d4. All 62 remote files verified. No unresolved baseline build errors.

## Candidate v0.6.0-preview
| Check | Evidence before push |
|---|---|
| Baseline exact revision and CI gate | PASS, four platforms |
| Traceability | 95 rows; canonical rendering checked against baseline; native CI Python verification pending |
| Local compile/runtime | NOT RUN; executor offline |
| Candidate native compilation, CTest and package | Pending exact-revision four-platform CI; 5 suites per platform expected |
| Source package | Explicit allowlist (67 files); CI compares tracked files, checks archive integrity and SHA-256 |
| Live local Tesseract, capture, hotkeys, media and device acceptance | NOT RUN |
| Full security audit, fuzzing, signing and distribution clearance | NOT RUN |

95 requirements: 1 core verified, 5 starter unverified, 43 preview partial, 39 planned, 4 local alternatives, 3 excluded.

## New automated coverage (implemented, CI pending)
- Synthetic Tesseract TSV parsing, language syntax, invalid UTF-8, malformed geometry/confidence and bounded input, line reconstruction, review-only candidate matching and caps; failed parsing preserves prior word model.
- Atomic editable cover batches, text patch and removal, undo, schema 2 roundtrip and invalid batch preservation.
- Catalog opt-in reviewed text, search disabled by default, clear per entry/all, persistence after reopen, v1 SQLite migration.
- Existing core, image, hotkey and offscreen desktop smoke suites retained.

## Limitations
The external local OCR executable and language data are not bundled. Tests use synthetic TSV rather than live OCR. Detection is heuristic, can miss sensitive information or flag innocent text, and never substitutes for human review. Word text patch is an opaque visual overlay, not secure redaction or background reconstruction. The original/private project may retain unmasked pixels. The explicitly saved searchable text is private local SQLite plaintext; clearing is not secure deletion of SQLite pages, backups or disk. Scratch image removal is attempted and checked; OS storage may retain traces. No automatic text storage, auto-copy or network service. No actual hardware/permission or production parity certification.
