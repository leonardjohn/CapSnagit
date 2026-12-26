# CapSnagit v0.1.0-preview — development validation
Date: 2026-12-26 | Local execution: Linux x86_64, GCC 14.2, Python 3.12
This report covers local available tests, not native package output. Check GitHub Actions for actual post-push commit status.

| Check | Result |
|---|---|
| C++17 portable build with warnings as errors | PASS |
| Core checks incl unique/ambiguous overlap | PASS: 26/26 |
| Requirements validation | PASS: 95 distinct rows and matching generated Markdown |
| Qt image tests (expanded editing and stitching) | NOT RUN locally: Qt SDK/CMake unavailable |
| Qt GUI smoke and media console | NOT RUN locally: Qt SDK/CMake unavailable |
| Native package CI | Initial run and retry failed at actions/checkout before compilation (remote commit ref not found). Event-ref checkout exposed SHA-1 client vs SHA-256 server mismatch; workflow now selects the object format from triggering SHA length and validates HEAD. See latest CI run. |
| Live device tests (macOS Intel+ARM, Windows x64) | NOT RUN |
| Linux X11 and Wayland live tests | NOT RUN |
| Comprehensive Gitleaks history scan | NOT RUN (binary unavailable) |
| Production signing/notarization, runtime traffic audit | NOT RUN |

Matrix: 1 portable core verified, 5 starter unverified, 16 preview partial, 66 planned, 4 local alternatives and 3 excluded. No row accepted for production. The Qt layer has source, but the local executor cannot compile it. CI must pass before packaging, and actual hardware acceptance remains mandatory. Source-only operations do not prove that Qt/device-specific code compiles or functions.

Known limitations: raster rather than editable layers; bounded undo; user-selected display, crop after capture, no automated scrolling; manual stitching only on exact unambiguous overlap; system screen protections may return missing or black content; Wayland disabled; Tesseract optional and unbundled; experimental video-only recording, no audio/webcam/trimming; no catalog, project file, full intelligence, automatic documentation, signing, secure-redaction certification or complete parity. Temporary media is not crash-recoverable; user should not use private material as test fixtures. Export file existence checks are not a cross-process race-proof no-clobber protocol. No public distribution implied.
