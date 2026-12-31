# Verification plan and evidence requirements

## Automated gates
| Test group | Phase | Evidence |
|---|---|---|
| Core model | P0 | Dimensions, overflow, capture state, platform gating; portable C++ assertions |
| Traceability | P0 | Unique IDs, known phase/source/status, acceptance criteria for every requirement; rendered Markdown equals CSV |
| Image document | P0 | Qt PNG exact pixel roundtrip, invalid input preserves prior image, explicit overwrite, format rejection |
| Desktop smoke | P0 | Qt offscreen launch and exit; no live screen capture |
| Presets and hotkey gating (automated) | P1 | Safe defaults, local JSON roundtrip, duplicate shortcut/name, invalid bounds and unsupported schema, offscreen registration refusal; native registration and triggering require hardware |
| Capture geometry (automated) | P1 | Exact bounded crop; logical composition with negative origins, gaps, scale and overlap rejection |
| Local catalog (automated) | P6 | QSQLITE persistence, image roundtrip, search, tags/favorite, reversible trash and invalid ID rejection |
| Capture backend contract | P1 | Typed capability/source/request/result contract, empty/oversized requests, cancellation, offscreen/unsupported sessions, exact topology/scale validation and bounded batch pixels |
| Live capture | P1 | Source selection, permission grant/deny/revoke, negative origins, mixed DPI, multi-monitor, hot-plug, protected content handling |
| Editing | P2 | Layer creation, bounded pen paths, callouts/steps/filled shapes/spotlight/soft blur, exact cut-out/frame pixels, edit/translate, order, hide/delete, undo/redo, restore original and raster bake; live accessibility and direct manipulation remain pending |
| Editable project | P2 | Schema 1 legacy and schema 2 advanced roundtrip, bounded paths, original/base pixels, layer order/visibility, text, no-overwrite, malformed framing/schema/tool, preserve workspace, derived image restore |
| Scrolling/OCR/redaction | P3 | Linear overlap compared to reference oracle, exact vertical/horizontal pixels and alpha, 2×2–4×4 tile grids, row/column-specific mismatch, unequal strips, subminimum and ambiguous/full-repeat overlap, invalid count, aggregate raster budget and unchanged inputs; reviewed PNG requires visible solid covers, refuses hidden privacy, masks before magnify and again last, no source text metadata; live guides, OCR and security acceptance pending |
| Local OCR and catalog index (automated) | P3/P6 | Strict TSV parsing, valid UTF-8 and bounded word geometry, synthetic email/phone/card/SSN/IBAN/GitHub/AWS/Google/Stripe/JWT/PEM/labeled-secret candidates, invalid SSN groups and IBAN MOD-97 rejection, batch cover/patch undo, schema 2 persistence, optional reviewed-text search and clearing, v1 catalog migration; real engine and accuracy not tested by fixtures |
| Click-triggered guide session (automated) | P3 | Platform policy rejects Wayland/XWayland/offscreen; Windows/macOS/X11 allow only supported backends; listener lifecycle invalidates queued callbacks after Stop; X11 polls only Button1Mask; no keyboard, text or mouse-up APIs are referenced; Qt logical click coordinate maps through actual frame dimensions under mixed DPI and negative display origins; count/pixel limits and prior guide remain intact. Native permissions, event delivery and focus require hardware acceptance |
| Multiple-area composition and guides (automated) | P1/P3/P5 | Exact selected pixels and transparent zero gaps; overlap/out-of-bounds/count rejection; start/stop/count guard; fresh flattened opaque pixels, marker/reorder, bounded CAPGUID1 roundtrip, malformed/unknown/truncated file preservation, multi-page PDF framing/no overwrite; actual capture/timing/viewer acceptance pending |
| Recording (automated) | P4 | State transitions, crop/compositor/PiP/shape/pointer/arrow, PCM peak and mute, bounded queue, pending-file path/copy/no-overwrite; synthetic QVideoFrameInput and QAudioBufferInput MP4 encode and box checks where H.264/AAC encoder supported |
| Local media editing (automated) | P4 | Typed argv/range/path/size validation; strict probe parser; actual synthetic FFmpeg trim/remove/join/GIF/still/noise/slideshow, duration/track/codec/pixel checks, no-overwrite, cancellation and source invariance. Linux CI requires CLI tools; other runners skip only if tools/required encoders unavailable. |
| Recording (live) | P4 | 30-min A/V sync, frame drops, permission, disk full, stop, pause, webcam, actual MP4 playback, recovery and GIF validation |
| Intelligent editing | P5 | Local-only operation, deterministic fixture corpus, opt-in semantics, editable results |
| Library | P6 | Search, migration, crash recovery, export, backup/restore, traversal tests |
| Release | P7 | Full OS/hardware/permission matrix, dependency/secret scanner, license review, packaging and install/uninstall |

## Mandatory live OS matrix before declaring release parity
- Intel macOS and Apple Silicon macOS with real displays; permission denied/granted/revoked, Retina, mixed DPI, screenshot/recording.
- Windows 11 x64, independent multi-monitor and scaling; screen capture picker, WASAPI loopback, session lock.
- Ubuntu 24.04 X11 and Wayland sessions separately; portal selection, denial, missing portal, source revoke. Explicitly not "XWayland = X11 desktop".
- Second-tier OSs only after evidence, not presumed because a build passes.

## Manual Phase 0 checklist (after Qt build)
1. Launch desktop; check file open works, image can be previewed and fits resize.
2. Use a synthetic 24×32 PNG; copy deliberately; paste into a local editor; export PNG and compare pixels.
3. Try corrupt image and unsupported export; prior loaded image must remain.
4. Export to existing file; click No, compare original bytes; click Yes, verify new image.
5. Click Capture display from supported OS; confirm system consent when prompted; verify app is not visible if feasible and preview matches display. Block/deny permission and verify useful error or report protected/black preview limitations. Do not test with personal material.
6. On Wayland capture button disabled with explanation; local import/copy/export remains usable.
7. Close app; no image project automatically persisted by CapSnagit (explicit flattened library saves persist). Any system clipboard content remains subject to OS behavior.

Additional live tests are listed in RELEASE-ACCEPTANCE.md (cases 10–80).

A test is PASS only when observed. Record OS, architecture, SDK/tool versions, command, fixture, result and exact revision. Report SKIP/NOT RUN separately. CI matrix builds are not live acceptance. Never capture private customer or credential data in test evidence.

Editor controls suite: verify view mapping and clamping, hidden/topmost hit, stroke movement, snap/align, original vector rendering, bounded custom stamp normalization with alpha and metadata removal, schema 3 roundtrip and malformed payload refusal preserving current document, atomic style persistence, invalid/duplicate rejection. UI geometry at zoom, precise control behavior, clipping, replacement and restart acceptance remain live tests.

Local image operation tests: exact and tolerant four-connected masks, region/alpha/diagonal and bounds enforcement, source preservation, zero-RGBA removal, overlapping move and flat repair, invalid inputs, deterministic component size/order/caps, candidate layer geometry and atomic undo. Live subjective selection/quality and UI review not yet accepted.

Batch image tests: exact rotation and bounds, alpha/white composite, metadata stripping, grayscale and border, actual PNG encode/decode, planned output collisions (including case fold), duplicate/missing/corrupt/symlink source, destination/path rejection and staging cleanup. Native codecs and high-volume manual acceptance separately.

Library storage suite: schema 1/2 migration, image/project/MP4 typed entries, exact private-project and byte-copy fixtures (synthetic MP4 header only), per-copy cancellation, source/collection search, sort, selected thumbnail, one-instance lock, storage count, selected purge/rescue, orphan and unrecognized refusal, traversal and persistence. Live large recording copy, actual playback, quota boundary, abrupt failure and OS ACL/backup acceptance pending.

### Backup and recovery (v0.14)
Synthetic library with image/OCR metadata, trashed editable project and header-only recording. Check byte-exact backup and restore, typed rows, original and trash preservation; reject traversal, tampered checksum, unexpected file, link (POSIX), orphan, cancellation and collisions. CI native Qt/SQLite suite required on the four targets. Local device acceptance: disk-full, crash and stale staging review, large-volume copy, Windows inherited ACL, actual local interchange, cancellation responsiveness and existing-library isolation; backup has no signature or encryption.

### Still-capture pointer marker (v0.15)
Pure coordinate fixtures: display with negative origin and 2x physical ratio, fractional scale, second display and virtual gap, cropped union with actual selected-pixel bounds, overlap and wrong-output rejection, edge shrink/omit, moved sample. Original marker render/hide/move/remove, undo and schema-3 roundtrip. Real-device pointer motion, backend compositing, mixed-DPI visual review, opt-in default and no pointer sampling on disabled mode remain local acceptance checks.

### Visible object capture (v0.16)
Pure half-open physical coordinate tests cover negative origin, invalid and extreme bounds, password/offscreen, spanning monitor, pointer edge and pixel limit. Windows-only exact noncapture exit test for invalid/missing subprocess staging arguments. macOS provider additionally validates AX role/subrole, fail-closed text-field classification, top-left screen coordinates, pointer/display identity, captured-frame scale, pointer stability, AX identity and bounds revalidation; native Accessibility permission prompt and Retina/multi-display behavior require Intel and Apple Silicon device acceptance. Native UI Automation lookup, GDI/CoreGraphics screen capture, cancellation/timeout, protected surfaces, occlusion, ACLs and subprocess crash require controlled real-device acceptance.

### Offline captions and chapter excerpts (v0.17)
Bounded SRT parsing and roundtrip, CRLF UTF-8, overlap/time/index bounds, invalid UTF-8/NUL, bytes/text limits, WebVTT escaping, extractive grouping and new-file collision protection. Linux required real FFmpeg adapter test uses synthetic audio/video; checks 16 kHz mono PCM, no overwrite and cancellation, then a compiled **synthetic CLI stand-in** asserting fixed argv and producing fixture SRT (not real inference). Actual local whisper.cpp model compatibility, speech recognition multilingual quality and A/V sync on different source offsets, resource use/cancel and real UI review remain device acceptance.

### Keyboard canvas access (v0.18)
Offscreen Qt Widgets keyboard event tests: exact image-pixel anchors, clamped bounds, Shift step, zoom independence, keypad Enter, repeat protection, default dialog button not activated, cancel, focus loss, new image, tool/zoom reset, bounded path storage, modified shortcuts, empty/read-only image. Main viewport scrolling, focus rings and spoken feedback across native platforms/DPI and normal mouse interaction require live acceptance.

### Resource safeguards (v0.19)
Portable arithmetic: 32-bit 256 MiB exact boundary, high-depth rejection, packed/padded rows, invalid depth, overflow and inconsistent byte counts. Native offscreen resource suite allocates 100 1080p and 30 alternating 4K portrait/landscape images, verifies exact pixels and no retained history after replacement, rejects invalid source/edit without changing the document, preserves a valid RGBA64 original, atomically renders 100 shapes to 4K, rejects a 101st layer, checks undo/redo, distinct raster byte-cap eviction, 20-state cap and new-image reset. Test has a 90-second harness timeout; four observed elapsed totals are printed in the CI log, without latency acceptance thresholds. Real display and mixed-DPI capture, pointer-to-paint and process RSS, actual 30-minute recording drops/sync, disk exhaustion and recovery remain device tests.

### Local output integrity and security regression (v0.20)
Offscreen test: new publication, existing refusal, approved replacement, injected write failure (new and existing paths), late collision preserves bytes, non-file destination, POSIX existing/dangling link refusal and owner-only mode, private stage cleanup. Secure PNG tests cover a synthetic red region, magnification, hidden RGB under transparency, visible opaque cover and hidden-cover refusal; re-decode and inspect every pixel/coverage, source metadata chunk absence, no trailing bytes, and original data preserved. Native Windows ACL and actual disk-full/crash/remote filesystems remain live tests. Source signature scanner synthetic fixture tests clean index/history, staged token detection and removed token detection in reachable history, with matched content withheld. Linux CI checks index and exact fetched HEAD ancestry. Existing parser, library recovery and malformed data regression suites still run. Static source search and manual dependency inventory are not runtime network or independent security proof.

Reusable stamp catalog: isolated temporary local JSON, normalized alpha and zero hidden RGB, source metadata/path absence, strict name/count/base64/PNG framing and aggregate bytes, owner-only POSIX permissions, lock/stale writer rejection, rename/remove, malformed-file preservation and embedded project independence. UI/hardware and actual filesystem/ACL acceptance pending.

Group editing synthetic cases: union-bound clamping, common grid snap, six anchor alignments, stroke translation, unaffected layers and order, invalid/duplicate indices, privacy/hidden/text-patch refusal, no-op no history, extreme integer requests, single-step undo/redo and project roundtrip. Native extended selection and actual visual alignment acceptance pending.

Manual seam fixtures: exact and dynamic mismatched vertical/horizontal joins, RGBA mismatch counts, both seam endpoints, explicit zero overlap, malformed geometry/axis, aggregate budget, fresh raster, failure preservation and accepted edit undo. Actual review controls, cancellation and privacy-layer refusal require native user acceptance.

Literal OCR search synthetic tests: case, Unicode, literal metacharacters, partial words, multiword union/minimum confidence, overlapping and duplicate regions, line boundary, empty/oversized query, invalid geometry, candidate/raw occurrence caps, unchanged model on failure, reviewed geometry-only covers and secure raster/undo. Real OCR and UI acceptance pending.

Compact guide layout (v0.26): strict old/new schema pairing, ordered image/description/marker roundtrip, two short steps per page, singleton final page, consecutive longer steps fall back to full-page layout, 32-step page-count limit, prior PDF preserved on refused input/overwrite. Test checks PDF framing/page objects, not visual glyph or marker fidelity; inspect rendered A4 pages on native local viewers.

Line styles (v0.27): synthetic distinct original/new arrow and dashed line render, double head at start, open head wings, dash gaps, short/reversed/vertical geometry, invalid coincident anchors and unrelated fields, style conversion/brush edit undo, common translation, mixed stamp project schema 4 roundtrip, downgraded/unknown schema refusal and legacy schema-1 output. Native UI and visual device acceptance pending.

Local project preview (v0.28): small schema-4 private project with visible cover and arrow, hidden rectangle, metadata sentinel, unchanged private original and on-disk bytes; wrong kind/ID, trash, missing/linked/truncated/oversized rejection, restored project, large aspect-preserving thumbnail and no extra media/catalog rows. Real UI selection clearing, source-file race/ACL behavior and memory latency remain local acceptance.


### Native macOS CoreGraphics still-display backend (v0.29)
- Automated native CI passed on exact corrective commit `c62d4d2` in run 52538455042: Build and Test succeeded on Linux x64, Windows x64, macOS Intel and macOS Apple Silicon. The macOS tests verify `cg-display:` identities, bounded active-display enumeration, valid logical geometry/DPI, cancellation and invalid-request limits.
- Native acceptance still required: grant Screen Recording on a clean macOS 13+ Intel and Apple Silicon host; verify the permission prompt/relaunch path, capture each display and all displays, compare Retina physical pixels against logical geometry, revoke permission while the app is open, disconnect/reconnect a display, inspect orientation/color and protected-content behavior, and confirm the previous workspace survives every refusal. CoreGraphics still capture does not implement ScreenCaptureKit window/content picker or streaming.


### Periodic / time-lapse capture (P1.2)
- Synthetic backend/UI regression: interval bounds (2–60 seconds), explicit Start, first frame, source identity passed unchanged, application hidden while the capture backend runs, frame review and explicit acceptance, restoration of the application window, invalid interval refusal, cancellation and no automatic output files.
- Device acceptance: verify 2, 5, 30 and 60 second intervals under load; stop/restart; display disconnect and permission revocation; 60-frame and memory-budget stop; confirm no frame is written unless the user explicitly exports or saves the accepted image.


### Windows DXGI and Wayland portal still capture (P1.3)
- Windows automated: confirm the native capture build links Qt Multimedia; source enumeration is bounded; selected identity, logical geometry and scale are revalidated before the DXGI-backed frame request; invalid/oversized/canceled requests fail closed. CI compilation is not proof that a desktop frame can be captured.
- Windows live: on Windows 11 x64, test each display, mixed-DPI and negative-origin layouts, HDR/SDR color, display hot-plug, protected content, capture of the app itself after hiding, timeout and preservation of the prior workspace. Verify the deployed Qt FFmpeg Multimedia plugin is present.
- Wayland automated: test the portal source token is ephemeral, only one portal-selected source is accepted, all-display and periodic capabilities are false, invalid tokens refuse, and XWayland is never treated as X11. These tests do not emulate a compositor or PipeWire.
- Wayland live: on GNOME and KDE sessions with XDG Desktop Portal and PipeWire, accept and cancel the system picker, choose a monitor and (where offered) a window, test permission denial/revocation, missing portal/PipeWire and frame timeout, verify no source identity is persisted, and confirm the current document remains unchanged on failure. Repeat on each supported distro/Qt package combination.

- Wayland portal source tokens are intentionally ephemeral. Verify repeat-region/guided-scroll requests fail before showing countdown or asking the user to scroll; do not reuse geometry against a later portal-selected source.


### Selected-window capture without recording (P1.4)
- Automated: on Qt 6.6+, build the desktop app with CAPSNAGIT_BUILD_RECORDING=OFF; confirm the selected-window action and window presets remain compiled/enabled. The Linux editor-only CI variant builds the app and runs capture backend, periodic capture, object capture and desktop smoke tests.
- Qt 6.5 compatibility: build without the QWindowCapture API and confirm the selected-window action is unavailable with a clear message while display/region still capture remains available.
- Native acceptance: select several windows, cancel source selection, close a source before frame arrival, deny/revoke permission, trigger timeout, and capture the app itself after it hides. Verify no full-display fallback, no hidden-window pixels, no stale source, and no document mutation on failure. Record the actual native provider used by each OS.


### Live drag-region overlay (P1.5)
- Automated mapping: negative display origins, 1x/1.5x/2x and anisotropic frame scale, fractional outward rounding, invalid/undersized/out-of-bounds selection and invalid frame size. All invalid mappings must refuse without modifying the workspace.
- Native overlay: on macOS, Windows and Linux X11, verify the overlay covers only the selected display, remains above other windows, accepts drag and Escape, disappears before capture, and maps Retina/mixed-DPI/negative-origin selections to exact physical pixels. Unplug/change scale between selection and capture; the backend must fail closed.
- Wayland: verify no global overlay is attempted; portal source selection remains authoritative and frozen-frame region selection is used after the first authorized frame.

- Automated overlay UI: offscreen Qt test sends drag press/move/release events, verifies the returned global logical rectangle, rejects a one-pixel drag, and verifies Escape cancellation.


### Direct line and arrow endpoint editing (P2.9 / v0.34.0)
Offscreen Qt canvas regression verifies visible endpoint handles, exact image-coordinate movement of the first and second anchor at fit and 200% zoom, one callback per completed drag, Escape and focus-loss cancellation without a commit, and preservation of the normal selection gesture when handles are disabled. Exercise line, arrow, dashed, open and double-ended styles in document-level tests; verify project roundtrip and undo/redo retain style and endpoint geometry. The canvas accessibility description announces the two draggable anchors; native screen-reader announcement, keyboard endpoint editing, visual hit targets, Retina/mixed-DPI accuracy and drag behavior under platform compositors remain acceptance checks.


### Direct callout anchor editing (P2.10 / v0.35.0)
Verify the selected callout exposes independent handles for its text-box origin and leader target. Drag each without changing the other anchor, callout text or color; confirm clamped image-space coordinates, one undo/redo entry, project roundtrip and cancellation on Escape/focus loss. Automated editor tests cover endpoint capability and hit-testing of both anchors; the canvas endpoint interaction suite covers the shared drag path. Native visual layout, long-text clipping, Retina scaling, screen-reader announcement and keyboard endpoint editing remain acceptance checks.


### Text box alignment and project schema 5 (P2.11 / v0.36.0)
Verify point-text defaults remain visually compatible; drag a bounded text region and test left, center and right alignment with wrapping. Change alignment on an already selected Text or Callout layer and verify a single undo/redo entry, unchanged text/color/anchors and updated rendering. Validate schema 5 emits `textAlignment` for every layer, accepts only -1/0/1/2, rejects alignment on non-text tools and legacy point-text annotations, and rejects undersized explicit text boxes, and roundtrips text/callout geometry. Reopen schema 1–4 fixtures and verify legacy default alignment is retained. Font family/style selection and cross-host font rasterization remain acceptance items.


### Font family and weight controls (P2.12 / v0.37.0)
Verify the font picker is enabled for Text and Callout creation and for selected text/callout layers only. Choose a different available family and normal/bold weight; confirm rendering and hit bounds update, the selected layer retains text/color/geometry/alignment, and the change is undoable/redoable. Save/reopen schema 6 and verify family/weight metadata; reject overlong, whitespace-padded, control-character family names, invalid weights and font metadata on non-text layers. Reopen schemas 1–5 and confirm the legacy system-font bold default. Cross-host font availability and rasterization, italic/underline, and advanced typography remain acceptance items.


### Italic and underline styles (P2.13 / v0.38.0)
Verify the font picker preserves italic and underline state when editing an existing Text or Callout layer and when creating new layers. Confirm each style changes glyph rendering and hit bounds without changing text, color, anchors, alignment, family or weight; undo/redo restores the prior style. Save/reopen schema 7 with text and callout examples, verify strict boolean metadata, reject style metadata on non-text layers, and reopen schemas 1–6 with both styles disabled. Cross-host font rasterization and advanced typography remain acceptance items.


### Filled polygon annotations (P2.14 / v0.39.0)
Verify the Polygon tool captures a bounded freehand point list and fills the enclosed shape with the selected color. Confirm at least three distinct non-collinear vertices are required, out-of-canvas points are rejected, layer movement translates every point, and hit bounds remain selectable. Save/reopen a polygon in schema 2 and verify tool identity and all vertices; older schema 1 readers must not be used for polygon layers. Self-intersection policy remains open.

### Confidence-based guided scroll overlap (P3.1 / v0.44.0)
Verify exact unique overlaps retain the existing fast path. Change a sparse number of pixels in the overlap and confirm the tolerant matcher finds the correct vertical/horizontal alignment and appends without duplicating rows/columns. Change a large fraction of the overlap and confirm rejection. Use uniform/repeated patterns and confirm ambiguity is refused. Verify a near-identical full-frame repeat is rejected and tolerant matching requires at least 16 newly revealed rows/columns. Confirm the complete overlap is verified after sampled candidate scoring and the existing pixel/resource limits remain enforced. Verify exact matches report exact status and tolerant matches report tolerant status; the UI must show a distinct seam-review warning for tolerant joins. User still scrolls manually; sticky headers, large dynamic changes and automatic scroll input remain unsupported. Confirm manual multi-tile grid assembly remains exact-only and still rejects seam mismatches.

### Precise canvas hit testing (P2.18 / v0.43.0)
Verify unfilled rectangles and ellipses select only their outlines while filled variants select their interiors; ellipse bounding-box corners must not hit. Verify polygon hit tests follow concave interiors and edges, line/arrow hits follow their actual segments/head geometry, and freehand hits follow the sampled path rather than its bounding rectangle. Test thick marker and arrowhead extents, hidden-layer skipping and topmost ordering. Text/callout and rectangular effects retain approximate control-box selection. Native pointer precision, Retina scaling, keyboard and screen-reader acceptance remain pending.

### Direct canvas multi-selection (P2.17 / v0.42.0)
In Select mode, Shift-drag a marquee across two or more visible layers and verify all intersecting hit bounds are added; Shift-click toggles the topmost layer in/out. Drag a selected layer and verify all selected layers preserve relative geometry and move by one shared snapped/clamped offset in a single undo/redo step. Confirm hidden layers, privacy effects and information overlays are excluded, a normal click outside clears the group, and multi-select accessibility guidance appears only in Select mode. Precise shape hit-testing and native pointer/keyboard/screen-reader acceptance remain pending.

### Polygon topology validation (P2.16 / v0.41.0)
Verify simple convex and concave polygons are accepted, while nonzero-area bow-tie crossings, nonadjacent edge touches, repeated adjacent vertices and zero-area paths are rejected before rendering or project save. Confirm an explicit repeated first point is treated as a close marker and schema 2 point coordinates are unchanged. Exercise the 512-point upper bound to confirm intersection checking remains bounded; native pointer drawing and screen-reader acceptance remain pending.

### Configurable shape fills (P2.15 / v0.40.0)
For rectangles, ellipses, filled variants and polygons, verify Tool default, No fill, Solid, Linear gradient and Hatch. Confirm gradients transition from the primary layer color to the chosen secondary color across the shape bounds; hatch differs from solid and stays clipped to the shape. Edit fill style and gradient color on a selected layer; verify one undo/redo step restores both style and secondary color. Save/reopen schema 8 with gradient and hatch examples; verify fillStyle/fillColor2 and reject missing/invalid gradient colors, unexpected secondary colors on non-gradient styles, invalid style values and fill metadata on non-shape layers. Reopen schemas 1–7 and confirm legacy tool-default fills. Native visual, keyboard and screen-reader acceptance remains pending.


### Click-triggered guide capture (P3.2 / v0.45.0)
Verify the second consent prompt is required; Start/Stop controls listener lifetime; only left-button-down within the chosen display and outside the controller triggers a step; controller/other-display clicks are ignored; the controller hides during capture and returns; click position maps to the actual captured pixel dimensions and becomes one marker. Confirm no keystroke/text/button-up handling, no click history, no files before explicit save, and Stop/discard/source loss/permission revocation/limit prevent further frames. Verify macOS Input Monitoring denied/granted/revoked, Windows hook failure, X11 no-display failure and Wayland/XWayland/offscreen fail-closed behavior. An 800 ms debounce suppresses double-clicks and delayed duplicate events; short X11 clicks may be missed by polling, so manual capture remains available. Native latency, Retina, multi-display and privacy acceptance remain required.

### Expanded sensitive-data heuristics (P3.3 / v0.46.0)
Use synthetic OCR TSV only. Verify valid formatted US SSN is suggested while forbidden area/group/serial values are not suggested as SSNs; verify known valid IBAN passes MOD-97 and a one-digit check error is rejected. Verify GitHub PAT, AWS access-key ID, Google API key, Stripe live key, JWT-like token and PEM private-key header candidates, plus existing email/phone/Luhn-card/labeled-secret cases. Confirm every suggestion starts unchecked, all candidate text stays local, no automatic cover or persistence occurs, and selecting matches applies one undoable batch. Include malformed/short/overlong tokens, OCR-split lines, false-positive phone-like values, 128-match budget and invalid geometry. Accuracy remains heuristic and non-exhaustive; real Tesseract language/engine acceptance is separate.