# CapSnagit — product requirements
**Version:** 0.46.0-preview · Capture, advanced editor, OCR review, multiple-area compositions, click-triggered guide sessions and illustrated guides
**Owner decisions:** macOS, Windows and Linux; public source repository (owner changed visibility on 2026-12-27 for standard CI); local-only processing and private application data.
**Reference:** TechSmith Snagit public feature documentation, consulted for capabilities only. CapSnagit is an independent application and does not reproduce Snagit's interface, branding, assets or project format.

## 1. Outcome and scope
CapSnagit should enable a person to capture visual material, annotate it non-destructively, assemble tutorials, record a screen and find or export that work without uploading data. The user-facing journey is capture → preview/edit → store → retrieve/export. The parity matrix is the source of truth for individual deliverables. Release 1.0 is conditional on test evidence, not completion of a checklist alone.

### Personas and workflows
- Technical writer: capture a region or scrolling page, annotate actions, hide credentials, export a PNG or PDF guide.
- Developer/administrator: capture a terminal window, redact tokens, extract text, tag by project, copy to clipboard or export.
- Trainer: record a selected application and audio, add a webcam inset, highlight clicks, trim, export MP4 and generate an illustrated guide.
- Individual knowledge worker: find prior captures through OCR, metadata and tags, re-edit an original and share a flattened export.

## 2. Platform baseline (proposed, not certified)
| Tier | Targets | Scope |
|---|---|---|
| Tier 1 | macOS 13+ (Intel x86_64 and Apple Silicon arm64); Windows 11 x64; Ubuntu 24.04 LTS x86_64 | Build, all supported generic features, live acceptance |
| Tier 2 | Windows ARM64; Debian 12/13 x86_64; other mainstream Linux distros and Linux arm64 | Expansion after native integration and toolchain validation |

The user requested native acceptance packages for macOS Intel/Apple Silicon and Windows x64. Linux remains a source/build target, not an initial packaged release. The final minimum OS and Qt patch are to be confirmed in Phase 1 via native builds on real hardware and matching Qt support documentation. Intel macOS acceptance is mandatory. macOS 13 baseline is an architectural target; use availability guards and a ScreenCaptureKit stream snapshot fallback where newer APIs are not available. Linux X11 and Wayland both require tests, but Wayland's compositor-mediated selection and permissions are intentional constraints. Windows 10 is not part of the initial support commitment. Virtual display, remote session and protected content have separate capability states, not promises.

## 3. Functional requirements by domain
Exact acceptance requirements and phase/status for each item are in [FEATURE-PARITY-MATRIX.md](FEATURE-PARITY-MATRIX.md), generated from the canonical CSV.

### Capture and permissions
- Explicit actions or user-defined global shortcuts initiate capture; app must never capture secretly.
- Full display, selected region, window, fixed dimensions, delay, menus and scrolling, with documented limitations when the OS denies access.
- Selection must respect negative display coordinates, scale factors, mixed DPI, rotation, screen hot-plug and multiple desktop workspaces.
- Capture state must be cancelable; denial and failure must preserve current work. Preview must exclude app chrome when feasible. Cursor visibility and click capture are explicit preferences.
- Scrolling: vertical, horizontal, manual and assisted workflows; manual two-axis local screenshot grids require explicit tile positions and equal complete seam geometry, unique pixel-exact overlap of at least 16 pixels, bounded raster cost and review before replacing the workspace; deduplicate overlaps, detect scroll completion, display an editable preview and warn on uncertain joins. Never claim success when stitching fails. Dynamic content, sticky headers and lazy-loaded regions must be covered by fixtures.
- Step capture: user starts/stops session; capture only relevant visual state and click positions, not typed characters. Review/reorder steps and export a guide. Preview provides explicit delayed manual or periodic frames and an opt-in click-triggered session. Click mode observes only left-button-down coordinates while a visible Start/Stop controller is active; it never observes keystrokes, typed text, button-up events or a persistent click history. A click inside the selected display triggers one bounded in-memory frame and one marker. The controller briefly hides during capture. Windows, macOS (Input Monitoring consent) and Linux X11 are supported; Wayland/XWayland/offscreen fail closed. Users review/reorder and explicitly save the local guide. Native permission, focus, timing and device acceptance remain pending.

### Image editing
- Native document preserves an immutable raster original plus editable transformations, vector annotations and history. Destructive operations create derived pixels without modifying the original.
- Tools: freehand, arrows, shapes, lines, text, callouts, numbered steps, highlights, magnify, stamps made from original assets; adjustable stroke, fill, opacity, font, alignment, anchors, layering and snapping.
- Transformations: crop, resize, rotate, cut-out, trim, borders, shadow, perspective where feasible, background remove; undo/redo includes placement, deletion, reordering and property edits.
- Intelligent image analysis is offline. OCR produces positions, confidence and editable text; users can verify and correct results. Preview uses local Tesseract TSV words, bounded output, opt-in heuristic review for email/phone/card, formatted US SSN, MOD-97 IBAN, common GitHub/AWS/Google/Stripe credentials, JWT-like tokens, PEM private-key headers and labeled secrets, plus simple text patches. All suggestions are unchecked and require user review; no automatic redaction. These patterns are not exhaustive and may produce false positives or misses. Text replacement, object moving and simplified UI diagrams require a user-reviewed reconstruction, not guaranteed pixel-perfect recovery.
- Redaction must distinguish reversible editing blur from irreversible export. v0.5.0-preview implements a separate reviewed PNG path masking the base before sampling effects and reapplies opaque covers last; heuristic OCR suggestions exist; security certification remains pending. A safe export must flatten solid redactions and strip metadata; no hidden original, layers, thumbnails or underlying text in shared redacted output. Warn that the private project retains sensitive source pixels until replaced or deleted.

### Recording
- Explicit source picker and start/pause/resume/stop; visible recording indicator. Audio/video sources and levels shown; microphone, system audio and webcam require their respective OS permission.
- Record local video through hardware encoding when available; fall back with explicit performance warning. Sync audio/video timestamps; handle frame drops, display removal and storage full.
- Picture-in-picture webcam, resize/move/mask, background privacy, cursor highlight and click animations, onscreen drawing and narration.
- Trim/multi-clip concatenate, still frame extraction, animated GIF, manual narration over screenshots and offline noise filtering; no full nonlinear editor requirement.
- Crash recovery should preserve only locally recoverable temporary media, with clear discard and cleanup controls.

### Library and exports
- Search by title, tags, date, source app, capture type and locally indexed OCR text; filter, sort, favorites, thumbnail management. OCR persistence/search separately opt-in, per-entry and all-entry clearing.
- Local single-user SQLite metadata catalog, separate immutable media files and original project documents. User can select storage path, see space used, empty trash and back up/restore. No hidden upload, default syncing or web account.
- Export flattened formats (PNG, JPEG, WebP, TIFF, BMP, HEIF conditional on encoder availability, GIF, PDF) plus MP4; interoperable native editable CapSnagit format supports Windows/macOS/Linux. Document format is independently designed, not SNAG/SNAGX.
- Clipboard copy and local filesystem exports; batch conversions; export previews. Existing files must never be silently overwritten. Office/cloud workflows use exports to user-selected paths only; CapSnagit does not authenticate to external services.
- Collaboration equivalents for the offline product: portable project/guide files and local comments, import/export feedback. Hosted links, cloud collections, online asset catalogs and live teammate collaboration are excluded under the local-only decision. Any future change requires an explicit privacy decision.

### Settings
Keyboard shortcuts, capture presets, language, UI scaling, accessibility, audio preferences, save location, export default, privacy and cache cleanup. Defaults cannot cause capture or media sharing without user action.

The v0.8.0-preview recording studio supplies explicit selected display/window/region/camera, optional one mono/stereo audio input, peak/mute, camera inset and composition switching, full-camera blur, pointer highlight and preview arrow. Fixed resolution/frame rate, local pending files and a guarded recovery-copy workflow are available. System loopback only through an explicitly OS-exposed input; mixing, native loopback, segmentation, global click animations, live microphone narration and real-device sync remain pending. Device and synchronization acceptance is not implied by source tests.

The v0.9.0-preview media editor adds local trim/remove, clip concatenation, animated GIF, still frame, fixed noise reduction and stills-to-MP4 with pre-recorded narration. Use a separately installed, explicitly approved FFmpeg/FFprobe executable pair; no shell, no tool download, file-only media arguments, bounded inputs/output, cancellation, private temporary workspace and output verification before publication. Existing media is never intentionally replaced. Actual playback, timing, audio filters and tool compatibility are acceptance cases.

## 4. Nonfunctional requirements and proposed measurable targets
These are engineering goals, not measured results. Establish reference system specs and anonymized benchmark fixtures in Phase 1.
| ID | Requirement / proposed acceptance |
|---|---|
| NFR-01 | No application-originated network traffic during launch, capture, edit, OCR, indexing, recording or export; audit dependencies and observe network test with synthetic data. |
| NFR-02 | No background capture, input logging, telemetry, automatic clipboard writes or upload. OS permission denial must lead to understandable status and no retry loop. |
| NFR-03 | Test 100 repeated 1080p captures and 30 mixed-DPI 4K captures; no crash or retained buffers without reason. Target under 1s from completion of source selection/permissions to 1080p preview, excluding timer/portal interaction. |
| NFR-04 | Target fluid preview and annotation on a 3840×2160 image with 100 objects; 95th percentile pointer-to-paint latency ≤50 ms on reference hardware. |
| NFR-05 | Target 1080p30 local recording with <1% dropped frames and A/V drift ≤100 ms over 30 minutes on validated hardware. 4K/60fps is stretch, explicitly hardware-dependent. |
| NFR-06 | Detect invalid files, path traversal, malicious archives, overlarge dimensions, disk exhaustion and interrupted writes; preserve last valid state. Phase 0 limit 64 Mi pixels and 32,768 px per side, compressed input ≤256 MiB. v0.19 adds actual 256 MiB raster storage limits at image document, project, batch and capture-composition boundaries. |
| NFR-07 | Atomic commit/recovery of saved project or metadata; no destructive replace without confirmation. Export must never modify original media. |
| NFR-08 | Keyboard navigation, visible focus, accessible control names, contrast, scalable UI, reduced-motion preference and screen-reader smoke tests on platform. |
| NFR-09 | App-managed data and logs minimize sensitive metadata; protect library permissions as supported; no logs of image content/OCR/token text. Encryption at rest is future user-approved feature, not assumed. |
| NFR-10 | Reproducible build instructions, SBOM/dependency inventory, scan source and history before public push, test Linux X11+Wayland, macOS Intel+ARM, Windows x64. Pin audited version/commit hashes for release workflows. |
| NFR-11 | Native packaging and signature/notarization workflows evaluated per OS; no false claim of certification or signed release until tested. |
| NFR-12 | Safe redacted export tests inspect pixel areas, metadata and absence of embedded originals; do not regard mere blur as secure redaction. |

## 5. Phase 0 scope and delivery definition
Deliver a source-ready repository, requirements, capability matrix, architecture, dependency decisions, test plan, runnable starter code where prerequisites exist, and reproducible source package. The starter supports local image open/preview, explicit local copy, PNG export, and an experimental primary screen operation on Qt desktop adapters. It is not a feature-complete capture product and does not implement persistent library, annotations, video, OCR, native platform adapters or Wayland portal capture. CI config is present; CI results and live tests are not claimed until run.

**Phase 0 acceptance:** no secrets or captures in the repository; core has boundary/state tests; image codec and GUI smoke scenarios implemented for a Qt-equipped environment; actual available tests recorded; checksum and source archive verified; documentation and matrix internally consistent.

## 6. Release milestones
**Current implementation update (v0.39.0-preview):** macOS still-display capture uses a dedicated CoreGraphics adapter; Windows still-display capture uses Qt Multimedia FFmpeg/DXGI; Linux X11 retains its Qt display capture path; and Wayland can use Qt Multimedia FFmpeg with the system XDG Desktop Portal ScreenCast/PipeWire selection flow. Wayland portal-selected sources are ephemeral and do not claim all-display composition, fixed-source repeat or periodic capture. P1.5 adds live logical-coordinate region selection on stable-display providers with physical-frame mapping; Wayland retains portal-authorized frozen-frame cropping. P1.6 adds macOS Accessibility role/subrole/bounds-only visible-object capture with fail-closed classification, timeout and geometry revalidation; the user must grant Accessibility permission and only visible screen pixels are captured. This does not complete P1: Windows Graphics Capture (WGC) window/content-picker integration, macOS ScreenCaptureKit window/content-picker integration, complete Wayland compositor coverage, and real-device permission/topology acceptance remain open.
- **P0 / v0.0.1** — foundation, narrow prototype and validation.
- **P1 / v0.1.0** — OS permissions, native static capture, selection, multi-display, timers/presets and app lifecycle.
- **P2 / v0.2.0** — editable document model, tools, effects, history, export engine.
- **P3 / v0.3.0** — scrolling/step capture, OCR, redaction and safe export.
- **P4 / v0.4.0** — recording, audio, webcam, basic video tools, GIF.
- **P5 / v0.5.0** — local intelligent editing, object and background processing, guide templates.
- **P6 / v0.6.0** — persistent catalog, search, batch and portable local collaboration.
- **P7 / v1.0.0** — security, performance, packaging, live acceptance, final parity gap review.

## 7. Definition of feature parity
Parity means a validated equivalent user outcome, not identical pixels, proprietary formats, algorithms or cloud service behavior. Matrix status values distinguish Phase 0 implemented code (core-verified vs native-unverified), planned, local substitute and excluded. Any OS limitation requires a visible capability message and test or a documented supported substitute. Release 1.0 requires approved scope exceptions; otherwise it remains pre-release. No row is marked fully accepted in the preview. See RELEASE-ACCEPTANCE.md for implemented subset.

The v0.10.0-preview editor adds display-only zoom, scroll panning, direct approximate visible-layer selection and bounded anchor manipulation with optional snapping and canvas alignment. Original vector symbols and bounded local imported custom stamps remain editable in project schema 3. Named quick styles store only local color and width. Information overlays include only explicitly chosen current UTC time/OS/image dimensions or user-entered label; never claim current time as capture time.

The v0.11.0-preview local image operations require a reviewed region and seed color. Bounded connected RGBAA masking supports transparency, selected object removal and movement with flat repair; simplification proposes bounded approximate rectangle geometry and retains editable layers. No semantic recognition, recovered hidden content, secure redaction or cloud-dependent intelligence is implied.

The v0.12.0-preview batch dialog provides a reviewed explicit list, new numbered output names, available standard still-image encoders, rotate, bounded no-upscale resize, grayscale and opaque border. Errors and existing outputs are refused individually; cancellation stops between files and preserves completed output. No recursive automation or destructive default.

The v0.13.0-preview catalog adds kind-derived private editable project and approved MP4 copies, schema-1/2 to schema-3 migration, manual source and collection labels, sorting and selected-image thumbnail, owned media quota and count, explicit trash purge with staging, recovery and orphan/missing reporting. No automatic deletion, source-path metadata, encryption, secure erasure or codec certification. v0.14 adds explicit local backup and restore to a new directory, with typed media and trash, SHA-256 manifest, read-only SQLite integrity/mapping checks and bounded streaming. No existing destination replacement, auto-switch, merge, encryption or authentication; user chooses trusted local media.

The v0.15 still-display pointer feature is an explicit opt-in, per-session original vector marker sampled around a grab. It is mapped to the confirmed physical or logical capture region, never added outside selected pixels, and remains editable. It is not a native cursor extraction, exact capture-time position guarantee or native cursor removal. Window, video and guided append use their existing workflows.

v0.16 adds an explicit Windows accessible-object geometry lookup with timeout, visible pixel-only capture and review; password/offscreen, invalid or spanning displays and changing bounds are refused. Other platforms offer manual frozen-region object selection, with native accessibility selection and protected-surface/occlusion behavior not certified.

v0.17 provides optional offline speech-to-caption integration via separately installed trusted FFmpeg/FFprobe/whisper-cli and selected local model, plus local SRT import and reviewed SRT/WebVTT exports. Chapter suggestions are extractive interval-based cue excerpts, editable and exported as plaintext; real model accuracy, performance and synchronization remain acceptance requirements.

v0.19 synthetic resource regression uses actual allocated 1080p/4K image buffers, a 4K document with 100 original editable shape layers, count/byte-limited history and atomic rejection checks. It records elapsed milliseconds without imposing hardware latency thresholds on CI. Storage includes high-bit-depth and padded rows; individual rasters and combined original/base project or display inputs are capped at 256 MiB. These limits apply to accepted pixel buffers, not process RSS, transient codec allocations, annotations' heap capacity, or total app memory. Live 100-display-capture/30-mixed-DPI-4K workflow, 95th percentile interaction/presentation latency, real recording performance and disk/recovery tests remain mandatory.

v0.20 adds same-directory private staging and atomic no-replace publication for flattened image/secure PNG, .capsnap, .capguide and guide PDF new outputs. An unsupported filesystem or collision fails closed; approved replacements remain QSaveFile transactions. POSIX permissions, failure and collision behavior, raw PNG chunk/pixel review and bounded Git-signature scans have automated fixtures. See SECURITY-REVIEW.md for scope, outstanding native/runtime/ACL and hostile-directory/crash limitations; no independent security certification.

Reusable stamp catalog: explicit import and local persistence of up to 24 named, normalized user assets; thumbnail review, rename/remove, unique names and bounded aggregate bytes; stale edits fail without overwrite. Never retain original file paths or modify embedded project copies.

Group editing: select multiple visible eligible layers from the layer manager, show their anchor union, apply one clamped common offset with optional snap or align the anchors within the union, preserve layer order and shape, and commit atomically with one undo. Hidden/privacy/text-patch layers require individual review.

Manual seam correction: explicit axis, local screenshot, overlap and cutoff; mismatch count and read-only review, no inferred registration; refuse over-budget/invalid inputs and existing privacy/text-patch layers, invalidate stale previews, require approval before one undoable raster edit.

Local OCR find: literal query within recognized lines with optional case sensitivity, bounded search and word-union review, stale results cleared on query changes, explicit checked geometry-only cover batch. No query persistence or automatic redaction; missed text requires manual review.

The v0.27 preview extends ED-09 with editable open-head and double-ended arrows and dashed lines, bounded short-segment heads, explicit style conversion within the line/arrow family, undo and schema-4 interchange. Exact legacy rendering is retained; direct endpoint handles remain pending.

The v0.28 preview extends LIB-01 and LIB-04 with explicit in-memory saved-project preview, preserving local-only scope, isolated workspace state and no separate thumbnail persistence. It does not preview trash, recordings or encoded project files over 64 MiB; use normal explicit open for trusted larger projects.


**P1.2 implementation update:** periodic/time-lapse capture now supports a fixed selected display, explicit Start/Stop, immediate first frame, a 2–60 second interval, 60-frame / 64 Mi-pixel / 256 MiB in-memory limits and review/acceptance of one frame. No automatic file writes. Native timing, permission-change and long-duration acceptance remain open.


P1.4 selected-window still capture is now compiled independently of the optional recording studio when Qt 6.6+ exposes QWindowCapture. CAPSNAGIT_BUILD_RECORDING=OFF must not remove supported selected-window still capture. The native backend remains Qt/platform dependent; do not claim WGC or ScreenCaptureKit on a platform unless the installed Qt backend actually selects it. No full-display fallback is permitted.


P1.5 adds a live drag-region overlay for stable-display providers. The overlay is dismissed before pixel capture, and the global logical selection is converted to physical pixels using the actual captured frame dimensions and validated display geometry. Wayland continues to use portal-authorized frozen-frame selection. Exact monitor/DPI mapping and focus behavior still require native device acceptance. P1.6 adds macOS Accessibility-based visible-object lookup, with role/bounds-only inspection, secure/unclassified text-field refusal, strict same-display bounds, pointer/object/geometry revalidation and a 16 Mi-pixel work cap. The user must explicitly grant Accessibility permission; the feature captures only visible screen pixels and never reads element text or values. Native permission, Retina and multi-display acceptance remain pending.


**P2.9 endpoint editing update (v0.34.0-preview):** Selecting a visible solid/dashed line or open/filled/double-ended arrow exposes two draggable endpoint handles on the canvas. Each drag changes only the chosen image-space anchor, preserves tool/style and editable project representation, clamps to valid image pixels and refuses a zero-length segment. One completed drag is one undoable document update. Automated offscreen pointer interaction covers both handles, Escape cancellation and normal selection fallback. Visual, high-DPI and native accessibility acceptance remain open.


**P2.10 callout anchor editing update (v0.35.0-preview):** Selecting a callout exposes separate handles for its text-box anchor and leader target. Dragging either changes only that image-space anchor, preserves callout text and color, clamps to canvas bounds and commits as one undoable document update. Capability and hit-target regressions cover the callout endpoints; native visual hit targets and assistive-technology behavior remain acceptance items.


**P2.11 text alignment update (v0.36.0-preview):** Bounded Text boxes and Callouts support default, left, center and right alignment. Dragging a text box creates bounded, word-wrapped text; existing point-text annotations retain their legacy rendering and do not accept explicit box alignment. Selected text/callout layers can change alignment through the toolbar as one undoable edit. Project schema 5 stores strict per-layer alignment while reading schemas 1–4 unchanged. Italic/underline controls, native typography review and cross-host rendering consistency remain open.


**P2.12 font controls update (v0.37.0-preview):** Text and Callout annotations can choose a font family and normal/bold weight. Font metadata is stored per layer, applied consistently to rendering and hit bounds, and editable on selected layers. Project schema 6 stores bounded family/weight fields and continues reading schemas 1–5 with the legacy system-font bold default. Advanced typographic controls and cross-host font availability/rasterization remain open.


**P2.13 font style update (v0.38.0-preview):** Text and Callout annotations now support italic and underline in addition to font family and normal/bold weight. These styles update rendering and hit bounds, are editable on selected layers, and persist in project schema 7. Schemas 1–6 continue to load with italic and underline disabled. Advanced typography and cross-host font availability/rasterization remain open.


**P2.14 filled polygon update (v0.39.0-preview):** Add a freehand filled polygon tool using bounded point lists, selected color and the existing stroke drawing pipeline. Reject fewer than three distinct vertices and zero-area geometry. Polygon layers move with all points and persist in existing project schema 2; tests cover fill pixels, invalid geometry and save/reopen.

**P3.2 click-triggered guide steps (v0.45.0-preview):** Add an explicitly confirmed, visible per-session left-click listener on Windows, macOS and X11. A left click inside the selected display triggers one delayed in-memory frame and stores only the mapped click coordinate as that step's marker. No keyboard events, typed text, button-up events, click history, network access or automatic file publication. The controller hides briefly for the capture. Wayland/XWayland/offscreen fail closed; native Input Monitoring, hook, focus and capture acceptance remain pending.

**P3.1 confidence-based guided scroll overlap (v0.44.0-preview):** Preserve unique exact row/column matching first, then use bounded sampled RGBA difference scoring to find a unique low-error overlap when sparse pixel changes prevent exact matching. Require at least 16 newly revealed rows/columns, verify the full overlap and reject large differences, repeated patterns and ambiguous candidates. Works for vertical and horizontal manual guided scroll; scrolling remains user-controlled, and sticky content/dynamic correction are not guaranteed. The UI explicitly distinguishes tolerant joins and asks users to inspect the seam. Synthetic tests cover sparse-change acceptance, high-error rejection and match-status reporting; native scroll/retina acceptance remains open.

**P2.18 precise canvas hit testing (v0.43.0-preview):** Selection hit testing follows actual rectangle/ellipse fill and outline geometry, polygon interior/edges, line/arrow segments and freehand paths instead of accepting every point inside their bounding boxes. Arrowhead and thick-marker hit bounds account for rendered extents. Text/callout control boxes and other rectangular effects remain approximate. Synthetic regressions cover outline/fill distinctions and false-positive bounding-box corners; native pointer, Retina and accessibility hit-target acceptance remain open.

**P2.17 direct canvas multi-selection (v0.42.0-preview):** In Select mode, Shift-drag adds visible annotation layers whose hit bounds intersect a marquee; Shift-click toggles the topmost hit layer. Dragging any selected layer moves the group with one shared clamped/snapped offset and a single undo entry. Hidden layers, privacy effects and information overlays are excluded from group operations. The gesture is exposed through the canvas accessibility description. Precise geometry hit-testing and native pointer/keyboard/screen-reader acceptance remain open.

**P2.16 polygon topology validation (v0.41.0-preview):** Reject self-intersecting, self-touching and degenerate polygon paths using bounded integer segment tests. Continue to accept simple concave polygons and an explicit repeated first vertex as the closing point; preserve schema 2 point arrays. Synthetic validation tests cover a nonzero-area bow-tie and explicit closure. Native drawing/hit-target acceptance remains pending.

**P2.15 configurable shape fills (v0.40.0-preview):** Rectangle, ellipse, filled rectangle, filled ellipse and polygon layers support tool default, no fill, solid, linear gradient and hatch styles. Gradient uses a separately selected secondary color; metadata is strictly validated and editable through undo/redo. Project schema 8 persists fillStyle and fillColor2 while schemas 1–7 remain readable. Rendering, invalid-metadata, undo/redo and schema-8 roundtrip tests cover gradients and hatch. Texture libraries, advanced gradient controls, self-intersecting polygon policy and native visual/accessibility acceptance remain open.


**P3.3 expanded local sensitive-data heuristics (v0.46.0-preview):** Extend opt-in OCR review candidates to formatted US SSNs with group sanity checks, MOD-97-valid IBANs, common GitHub/AWS/Google/Stripe credential prefixes, JWT-like three-part tokens and PEM private-key headers. Existing email, phone, Luhn card and labeled-secret candidates remain. Every candidate is unchecked and user-reviewed; no automatic cover, network call or event/content logging is introduced. Detection is heuristic and non-exhaustive; false positives, OCR errors and misses remain expected. Real-engine and locale-specific accuracy acceptance is pending.