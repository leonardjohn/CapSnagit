# Preview security and local data integrity review (SYS-07)

This is a bounded engineering review, not a penetration test, independent audit or security certification. Source is public; real user captures, recordings, private projects, transcripts and OCR results never belong in source or CI. All test inputs are synthetic.

## Local output publication
- New flattened image/secure PNG, editable .capsnap, .capguide and guide PDF files are staged in a random sibling directory. POSIX staging and output file permissions are owner-only; Windows uses inherited ACLs, which need real-machine review. A complete staged file is published via POSIX hard-link creation or Windows same-volume non-replacing move, refusing an existing or late-created destination. A filesystem that does not support the required publication operation fails closed. Explicitly approved replacement uses QSaveFile with no direct-write fallback and a destination check before commit.
- No new capture or file writes without the existing explicit user commands. The app does not deliberately overwrite an unapproved output. Disk-full, power loss, permissions, hostile filesystem races (including swapped parent directories), remote/synced volumes, and Windows ACLs remain live acceptance or independent audit cases. Staging directory cleanup is best effort on ordinary exit, not crash-proof deletion or secure erasure. This improvement covers the listed paths; other media/catalog paths have separate existing publication and recovery mechanisms and require additional review.
- Secure PNG output uses a fresh raster, solid redaction before sampling effects and final solid cover. The native synthetic audit fixture checks decoded fully covered pixels, no red sentinel pixels, zero transparent hidden RGB, no text/EXIF/ICC chunks or appended content, and private original preservation. It does not detect unselected sensitive regions, earlier baked duplicates, or guarantee secure deletion. Always review the separate redaction preview.

## Source signature checks
Run `python3 tests/test_secret_scan.py` for an isolated synthetic detection fixture and `python3 tests/scan_secrets.py --history --staged` before push. The bounded standard-library scanner inspects Git blobs from the local index and reachable HEAD ancestry. It detects six common signature families. The isolated fixture exercises every family in staged content and committed history, confirms removed findings remain detectable, and verifies that no matched content is printed. The scanner refuses missing/oversized input and reports only finding class and blob hash, not content. Linux CI independently checks complete fetched HEAD ancestry and index after exact revision checkout. This is not an entropy scanner, all-ref remote history audit, dependency vulnerability scan or proof of no secrets.

## Automated direct-network API guard
- Linux CI runs `tests/test_runtime_network_boundary.py` against all C++/Objective-C++ application sources under `src/core` and `src/desktop`, and rejects direct Qt Network/socket, Qt WebEngine, Apple URL-session/CFNetwork, Windows HTTP-client and libcurl APIs, plus a Qt Network CMake link.
- This is a narrow source-level guard against accidental direct client additions. It does not inspect transitive dependencies, arbitrary system calls, subprocess behavior or runtime traffic; local file URL handoffs remain permitted. Instrumented native runtime verification is still required.

## Dependency and runtime boundary inventory
| Component | Used for | Boundary / review |
|---|---|---|
| C++17, Qt 6.8.3 Core/Gui/Widgets/Sql/Multimedia (editor-only Qt 6.5+) | UI, image formats, QSQLITE, recorder, system input | Runtime/codec redistribution and complete SBOM/license vulnerability review pending |
| CoreGraphics/Carbon, Win32 UI Automation/GDI/User32, libxcb | Explicit selected capture, shortcuts, accessible-object geometry | OS permissions and platform behavior require hardware verification |
| Qt Multimedia FFmpeg backend | Local H.264/AAC encoding and capture where available | Codec/SDK dependency audit; format availability has explicit CI skips |
| Trusted installed FFmpeg/FFprobe, Tesseract + trained data, whisper-cli + selected model | Local media edits, OCR and speech-to-text | User approval and bounded local process arguments; no download or bundled CLI/model; executable/model trust outside app's control |
| OS associated viewer | Explicitly open local media file | Viewer behavior outside app control |

A source-level search for Qt network/socket APIs and external URLs found only the Apple plist DTD declaration and explicit local-file viewer handoffs. This is a limited static check, not a runtime network or indirect dependency proof. Perform instrumented capture/edit/OCR/recording/export on real hardware with trusted tools and synthetic data before certifying NFR-01. The preview does not claim encryption at rest, secure erasure, signing/notarization, full dependency audit or production readiness.

Native security fixture results are recorded only after CI completes; portable signature scanner tests are independent of the Qt suite.


## Native screen-capture permission boundaries (P1.3)
- Windows still capture delegates to Qt Multimedia's FFmpeg/DXGI screen provider. The app does not bypass the OS capture provider or claim the separate Windows.Graphics.Capture picker API. Validate the installed Qt FFmpeg plugin and protected-content behavior on Windows 11; CI compilation alone is insufficient.
- Wayland still capture delegates source selection and authorization to XDG Desktop Portal ScreenCast and PipeWire through Qt Multimedia. The portal controls the source; the app does not persist a source identity or silently fall back to XWayland. It disables all-display and periodic fixed-source capture for portal-selected frames. Verify cancellation, denial, permission changes, missing portal/PipeWire and session cleanup on real compositors.


## Selected-window capture boundary (P1.4)
Selected-window still capture is explicitly separate from optional recording. The app requests one frame for a user-selected QCapturableWindow, validates its dimensions and never falls back to a full-screen capture. Qt chooses the native provider available in the installed build; Windows WGC and macOS ScreenCaptureKit must not be claimed without runtime evidence. Validate source closure, permission denial/revocation, timeout, self-capture exclusion and hidden-window isolation on native hosts.


## Live region overlay boundary (P1.5)
The overlay is a transient selection surface only. It must be closed before the backend reads pixels, so the overlay cannot be included in the captured image. The selected global logical rectangle is mapped against the same source's returned frame geometry and actual pixel dimensions; topology/scale changes or out-of-bounds mappings refuse the capture. Wayland does not use a global overlay or bypass portal consent; it retains the portal-authorized frozen-frame path.


## Guided scroll overlap matching boundary (P3.1)
The tolerant matcher is a bounded local image comparison, not OCR, cloud analysis or a remote service. It scores a limited set of candidate overlaps, accepts only a distinct low-error candidate, and verifies the complete overlap before joining. Repeated/ambiguous patterns, large differences and insufficient newly revealed content are refused. Tolerant joins are visibly flagged for user review. No source image is uploaded by this feature; manual tile-grid assembly remains exact-only.


## Click-triggered guide capture boundary (P3.2)
Click mode is off by default and starts only after the user selects it, presses Start and confirms a separate scope prompt. The listener exists only for the active visible guide session. Windows observes WM_LBUTTONDOWN through WH_MOUSE_LL; macOS uses a listen-only Core Graphics event tap and requires Input Monitoring consent; X11 polls the root pointer's Button1Mask at a short interval. Only a click coordinate is queued, only when it lies on the user-selected display and outside the controller window, and it is used once to trigger a frame and map a step marker. No keyboard hooks, text values, mouse-up events, button-up history, click history, remote transmission or automatic file writes are implemented. Wayland/XWayland/offscreen and unknown platforms fail closed. The controller briefly hides during the frame to avoid contaminating the screenshot. Native permission revocation, hook failure, polling loss, focus, protected pixels and privacy behavior require live acceptance; X11 polling can miss unusually short button presses, with manual capture as fallback. This is not a keylogger or general input recorder, but users must still limit capture to content they are authorized to record.


## Expanded sensitive-data heuristic review (P3.3)
OCR suggestions remain local, transient and opt-in. P3.3 adds pattern candidates for formatted US SSNs with conservative group checks, IBANs validated by MOD-97, common GitHub/AWS/Google/Stripe credential prefixes, JWT-like three-part tokens and PEM private-key headers, alongside email, phone-like numbers, Luhn-valid card numbers and labeled secrets. No remote reputation/validation lookup is performed. Suggestions start unchecked and never trigger automatic cover, save or export. Candidate text and geometry remain in the transient review model; reviewed OCR text is persisted only by the existing explicit user-consent save flow. Regex-based patterns are not exhaustive, may produce false positives and can miss OCR-split/obfuscated/localized formats. Synthetic fixtures test shape/check-digit logic but do not establish real-engine accuracy or security certification. Users must inspect every pixel and every candidate before secure redacted export.

## P4 camera still and recording source validation
- Camera still capture requests OS camera permission before starting the device, keeps preview frames in memory, accepts only a recently received frame, stops the camera and detaches the video sink on exit, and never writes a file automatically. Each converted frame must pass the shared raster-storage bounds before it is retained or shown. A no-frame/stale-frame watchdog fails closed.
- Recording validates the selected display identity/geometry or selected window validity before requesting screen permission. It rechecks source identity and permissions before starting and during capture; permission revocation, device disconnect or source changes stop the session rather than selecting a replacement source.
- These checks do not certify camera-driver behavior, permission revocation timing, privacy indicator behavior or encoded output on physical devices; those remain native acceptance items.
