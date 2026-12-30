# Changelog

## 0.30.0-preview — bounded periodic capture session

- Add an explicit local periodic/time-lapse capture workflow for one fixed display, with a 2–60 second interval, immediate first frame, Start/Stop controls and frame review before accepting one image.
- Bound sessions to 60 frames, 64 Mi-pixels and 256 MiB retained raster data; hide the application during each still capture and restore it afterward; never write frames automatically.
- Add an offscreen synthetic-backend UI regression test; native interval accuracy, permission revocation and long-duration device acceptance remain pending.

## 0.29.0-preview — native macOS still-display capture

- Add a dedicated Objective-C++ CoreGraphics backend for macOS display enumeration and still capture, using stable `CGDirectDisplayID` identities mapped to Qt logical geometry.
- Revalidate display topology and scale before capture; enforce 16-display, 64 Mi-pixel and 256 MiB raster bounds; return typed permission, cancellation, topology and backend failures.
- Keep initial Screen Recording permission request in the existing explicit capture coordinator; recheck permission immediately before reading pixels. No fallback to another display or capture API.
- Add macOS factory-selection regression coverage and document remaining ScreenCaptureKit, Windows native capture, Wayland portal/PipeWire and real-device acceptance work.
- Native compile/CTest must pass on macOS Intel and Apple Silicon CI before merge; physical permission, color/orientation and protected-content acceptance remains pending.

## 0.29.0-preview — explicit local project preview

- In the local library, explicitly preview an active saved editable project without opening/replacing the current workspace. The isolated renderer shows visible layers in a fresh in-memory thumbnail at most 240 × 160; hidden annotations and source metadata are not rendered into the preview.
- Preview refuses wrong media type, trash, invalid or missing/linked IDs, malformed files and projects larger than 64 MiB encoded. Larger trusted projects can still be opened normally. No separate thumbnail, catalog mutation or source modification; ordinary visible output is not secure redaction.
- Synthetic native fixtures cover rendered cover and arrow pixels, hidden layers, schema 4, scaling, refusal and unchanged stored bytes/count. Actual UI acceptance and recording thumbnails remain pending.

## 0.27.0-preview — editable line and arrow styles

- Add open-head and double-ended arrows and dashed lines to the drawing tools. Existing solid line/filled-arrow rendering is unchanged; short new heads scale with segment length.
- Change style among the line/arrow family from annotation properties while retaining both pixel anchors, color, width and visibility; style changes participate in ordinary undo/redo and group movement.
- CAPSNAP1 schema 4 marks projects containing new styles, retaining schema 1–3 compatibility and embedded stamps. Native pixel, geometry and mixed-format fixtures; actual visual/pointer acceptance pending.

## 0.26.0-preview — compact illustrated guide layout

- Add an original compact A4 layout with up to two consecutive steps per page, a repeated title, ordered step numbers and page footer. Long instructions or extreme aspect ratio fall back to a full page when possible; impossible page fit fails rather than clipping or omitting content.
- Preserve legacy one-step layouts and schema-1 files; the compact layout uses strictly validated schema 2 with the same bounded flattened image payload.
- Native compact guide fixtures cover pairing, fallback, page count, limits, ordered markers/pixels, old/new schema and failure safety. Visual PDF and hardware acceptance remain pending.

## 0.25.1-preview — macOS deployment correction

- Deploy only the SQLite SQL plugin used by the local catalog. Temporarily hold other SQL plugins in the disposable Qt SDK, restore them on completion or failure, and withhold packages on any macdeployqt error or missing Cocoa/SQLite plugin.
- Portable mock deployment tests cover success, nonfatal diagnostic error, exceptions, missing and unwanted drivers. No feature changes; exact four-target CI required.

## 0.25.0-preview — literal OCR find and reviewed covers

- Find literal substrings or phrases within one recognized OCR line, with case toggle, padded whole-word union boxes and minimum confidence. Unicode and regex metacharacters are treated as literal text; no regex input.
- Bounded phrase, line, occurrence and distinct match counts; overlapping occurrences detected, duplicate geometry collapsed. Changing the query invalidates old matches and checks.
- Select and check candidate regions for explicit solid cover batch; query/matched text stays transient and new covers store geometry only. Actual OCR recognition, missed text and live UI acceptance remain pending.

## 0.24.0-preview — explicit manual screenshot seams

- Manually join local screenshots down/right with a user-entered overlap and seam cutoff. The preview reports differing normalized pixels; choose how much overlap to retain from the current image. No automatic match claim or resampling.
- Bounded input/output, exact ARGB copies, explicit refresh and fit/100% review, prior workspace preserved until approval with one raster undo. Privacy effects/text patches block manual join to avoid replacing covered pixels.
- Vertical/horizontal exact, dynamic mismatch, seam endpoints, no-overlap, invalid inputs, memory and undo regression fixtures. Automatic scroll and confidence-based dynamic alignment remain pending.

## 0.23.0-preview — multi-layer anchor editing

- Extended selection in the editable layer manager. Move two or more visible layers together with one bounded offset and optional common snap; align selected anchors against their union on six axes.
- Single atomic render/history entry for group operations; preserve unselected layers, shape/stroke geometry, order and embedded assets. Refuse hidden layers, privacy effects and text patches, invalid/duplicate selections and no-op commands.
- Synthetic geometry, clamp/overflow, project roundtrip and undo/redo fixtures. Direct multi-selection on canvas, exact rendered-shape bounds and live acceptance pending.

## 0.22.0-preview — reusable local stamp catalog

- Explicit add/rename/remove and thumbnail review for up to 24 user-provided reusable stamps. Saved stamps can be picked when creating an editable stamp; project copies embed their pixels independently.
- Bounded pixel-only PNG normalization (96px per side, 48 KiB each, 512 KiB total), strict schema/base64/framing checks, atomic private local catalog writes, cooperative revision/lock conflict handling, no original paths or metadata stored.
- Catalog validation, security and project-independence fixtures; hardware/UI and secure-erasure acceptance remain pending.

## 0.21.1-preview — CI package identity correction

- Resolve artifact/archive names from the source packager version on all runners, and validate CMake, app, status bar, build metadata and README versions before building. Refuse stale hardcoded CI preview filenames.
- v0.21.0 grid functionality unchanged; correction required because its first run named outputs v0.20.0, and Apple Silicon was cancelled before running. All three executed targets passed grid and other enabled tests. Native gate for the corrective revision required.

## 0.21.0-preview — exact two-axis screenshot grid

- Explicit grid-cell file selection for 2–4 rows and columns, exact row-first and then vertical stitching with a 16-pixel minimum overlap on each complete seam, no guesses, duplicates or resampling. Ambiguous, mismatched or insufficient overlap aborts with row/column feedback.
- Bounded aggregate estimated raster cost, fit/100% read-only review, approval before replacing the previous workspace, and synthetic 2×2 through 4×4 pixel/alpha, mismatch, count and memory fixtures.
- Automatic scrolling, dynamic content, seam correction, and live acceptance remain pending.

## 0.20.0-preview — local new-file integrity and redaction audit fixtures

- Shared staged publication for new image/secure PNG, editable project and guide/PDF output, with atomic no-replace operation and explicit approved replacement path; POSIX permissions and fail-closed filesystem checks.
- Native synthetic late-collision, failure, link, mode and PNG pixel/chunk regression tests; additional painter and guide raster validation.
- Bounded Git signature scan for staged and reachable HEAD blobs, isolated synthetic detection test, exact-history Linux CI gate, and security/dependency review. Independent audit and real-device acceptance are still pending.

## 0.19.0-preview — raster resource safeguards and synthetic benchmark

- Added overflow-safe actual decoded raster storage validation at key document, project, capture/composition, annotation and batch boundaries, plus combined project/display limits. Valid high-depth originals stay in their existing format.
- Exposed local history count/byte estimates and retained existing count/byte eviction. Added synthetic 1080p and 4K replacements, 100-layer render and bounded undo/redo tests, with CI elapsed observations.
- Live capture, UI latency, RSS, long recording and disk/recovery acceptance remain unverified.

## 0.18.0-preview — keyboard-accessible canvas

- Exact pixel cursor with keyboard focus, crosshair, arrows/Shift and Home/End, explicit anchor and commit, bounded strokes, cancellation, and keyboard-position viewport scrolling.
- Qt Widgets synthetic event regression suite; live screen-reader, high-DPI and interaction acceptance remain required.
- Documented owner-authorized public source/CI visibility change; existing license and local data boundary unchanged. No billing changes.

## 0.17.0-preview — offline reviewed captions and chapter excerpts

- Existing local SRT import, optional trusted whisper-cli and explicitly selected local model, bounded local FFmpeg audio normalization and transcript execution.
- Strict review/edit with SRT/WebVTT export and deterministic interval-based chapter excerpt suggestions; explicit fresh TXT output, no hosted or automatic model downloads.
- Synthetic pipeline fixtures only; actual speech recognition quality, offset alignment and model resource use require user acceptance.

## 0.16.1-preview — Windows SDK corrective build

- Fix COM / UI Automation header order and explicitly include COM declarations before Qt headers. No capability changes. Re-run full native acceptance gate after Windows SDK failure in run 52091774954.

## 0.16.0-preview — visible accessible object capture

- Explicit Windows hover/countdown, isolated one-element UI Automation bounds query and bounded visible-rectangle GDI snapshot, with review/crop before replacing workspace.
- Refuse password/offscreen, moved, oversized, cross-monitor, unavailable or timed-out target; no text/value read or hidden pixels.
- Manual object region workflow elsewhere, native provider and device acceptance pending.

## 0.15.0-preview — original editable sampled pointer marker

- Per-session off-by-default toggle for selected display, region and multi-display still captures.
- Stable samples mapped into approved physical/logical coordinates; reject gaps, overlap, outside or too-small edge. Editable marker supports move, hide, color, resize, remove, undo and schema-3 project.
- Does not extract or remove native composited cursor, track inputs continuously or apply to window, video or guided append.

## 0.14.0-preview — verified local catalog backup

- Export a new private catalog snapshot directory with a SHA-256 manifest, exact typed media and trash.
- Restore a trusted backup into a separate new library; catalog checks and streamed verification, cancellation and destination collision refusal. Browse alternate local libraries explicitly.
- Keep active library and original backup unchanged; no encryption, authenticated signature, merging, automatic switching or secure erasure.

## 0.13.0-preview — typed local capture library
- Schema-3 catalog with transactional v1/v2 migration, separate private editable project and approved streamed MP4 copies, manual source and collection, sort and selected image thumbnail.
- Catalog instance lock, 10 GiB/10k owned media caps, explicit staged purge and recovery, missing/orphan/pending/unrecognized reporting; no automatic deletion.
- Synthetic typed storage, copy cancellation, migration and recovery suite. MP4 header-only fixture is not playback; backup/restore, full device and filesystem acceptance pending.

## 0.12.0-preview — batch still-image conversion
- Explicit bounded local file list and reviewed numbered output plan, rotate, resize without upscaling, grayscale, opaque border and supported encoder conversion.
- Fresh pixel metadata, white alpha composite for JPEG/BMP, same-volume staging and output validation; reject missing/corrupt/duplicate/alias or colliding paths and avoid original replacement. Per-item results and stop between files.
- Synthetic actual PNG encode/decode and file-safety suite; native codec breadth and live large-volume acceptance pending.

## 0.11.0-preview — local color-based image operations
- Explicit bounded four-connected color/alpha mask, highlight review, transparent or opaque repair, overlap-safe object-region movement; preserve original and undo.
- Deterministic approximate rectangular component suggestions with candidate review and one-command editable background/rectangle layers. No cloud AI, background reconstruction or secure redaction claim.
- Synthetic suite for mask bounds, alpha, source preservation, movement, deterministic components, caps and editable undo. Live visual quality and hardware acceptance pending.

## 0.10.0-preview — editor controls and reusable content
- Independent canvas zoom and scroll pan; visible topmost-layer selection, bounded anchor/stroke translation, optional grid snapping, six canvas alignments and duplication with single history commands.
- Five original vector stamps, normalized local custom stamp import and schema 3 asset support, preserving legacy readers in the new application.
- Named reusable brush styles and explicit editable current-information overlay; no automatic capture metadata.
- Synthetic editor tests for mapping, movement, alpha, project schema and settings bounds. Live interactions and native acceptance remain pending.

## 0.9.0-preview — local media editor
- Typed portable media planner and original local editing dialog: trim/remove range, ordered clips, palette GIF, timestamped PNG preview/extract, fixed FFT audio denoising and stills-to-video with an optional existing narration audio file.
- Separately installed, explicitly confirmed FFmpeg/FFprobe paths; no shell, file-only allowlisted demux, explicit stream mapping, bounded job and private temporary output, no replacement and validated export.
- Synthetic planner and CLI integration tests (actual seven operations); guarded Qt adapter and native CI tests added. Real playback, device timing, tool availability and speech quality acceptance pending.

## 0.8.0-preview — local recording studio
- Explicit selected display/window/region/camera, camera still with permission and review, MP4/H.264 720p/1080p and 15/24/30 fps.
- Optional selected local PCM audio input/AAC, peak/mute, half-second backpressure queue; OS-exposed loopback only, no native loopback/mixing.
- Webcam inset shape/corners/width and explicit composition switching, full-camera blur, pointer ring and preview-based arrow. Pause stops sources; recheck on resume.
- Private pending media, instance lock, monitored storage/size/time limit, atomic new-path copy, discard and interrupted-file review. No MP4 repair.
- Synthetic recording state, compositor, PCM, storage and custom-input encoding tests; actual hardware/permission, playback and A/V timing acceptance remain pending.

## 0.7.0-preview — multi-area capture and illustrated guides
- Disjoint frozen-frame region composition retains exact selected pixels and zeros every unselected gap; preview, overlap rejection and explicit acceptance. Added delayed transient menu workflow.
- Visible opt-in manual delayed and timed capture sessions, fixed display, interval/count/combined pixel limits, stop/discard, no automatic persistence or global input hooks.
- Local illustrated guide: current or reviewed redacted flattened image, imported images and captured steps, editable instructions/order/marker, two original layouts, bounded standalone .capguide and A4 multi-page PDF export.
- Regression suite for geometry/alpha/privacy, capture session guard, guide framing/limits/malformed input, PDF page structure and overwrite. Real-device capture, timing, viewer and security acceptance remain pending.

## 0.6.0-preview — local OCR review and optional search
- Strict bounded UTF-8 Tesseract TSV parsing, selectable installed language codes, cancellation/timeout, explicit word and confidence review; no network service or automatic clipboard.
- Review-only sensitive-text suggestions, one-command solid-cover batches, editable bounded text patch/removal and undo; not secure redaction by themselves.
- Explicit optional reviewed text on flattened local catalog snapshots; opt-in text search, per-entry/all clearing, transactional v1-to-v2 migration. No automatic OCR index; clearing is not secure deletion.
- Synthetic parser, privacy candidate, geometry, project and catalog regression suite. Native engine accuracy and hardware acceptance remain pending.

## 0.5.0-preview — advanced editing and reviewed redaction
- Editable pen and translucent marker strokes, callouts, step markers and one-command reindex, filled shapes, spotlight, 2× lens and soft blur.
- Exact row/column band cut-out and bounded frame/shadow derivatives with layer-bake confirmation and undo.
- Schema 2 path/advanced-layer support; legacy-only projects keep schema 1. Strict bounded validation and backward-compatible reader.
- Separate reviewed solid-cover PNG, pre-mask before sampling effects and final opaque covers, refusal of hidden privacy effects, fresh pixels without source textual metadata. Not certified.
- Synthetic advanced edit, schema, image/alpha and redaction leakage/metadata tests; CI source package validation.

## 0.4.0-preview — capture workflow
- Corrected GCC X11 keysym preprocessing-token build failure; detach at the exact trigger commit in CI after history fetch, with object and revision guards.
- Added up to 16 named validated local JSON capture presets, source mode, fixed pixel coordinates, delay, explicit output prompts and configurable F1–F11 shortcut.
- Added opt-in native shortcut adapters on Windows, both macOS architectures and X11, all-or-nothing registration, cancellation/cleanup and visible confirmation before capture. Wayland/headless refused.
- Added horizontal exact file stitching and guided repeated-region append down/right, with linear overlap detection and full-repeat/ambiguity rejection.
- Added portable differential overlap tests, Qt preset/axis tests and headless hotkey safety tests; required XCB compilation on Linux CI. Native interactive acceptance remains pending.

## 0.3.0-preview — editable annotations and projects
- Added typed, ordered annotation objects for eight supported tools; change geometry, color, width, text, visibility, order and deletion in layer manager.
- Bounded session undo/redo includes object changes; original remains separate from working bitmap. Raster geometry/stitch actions warn before baking layers.
- Added independently designed schema-1 .capsnap local project save/reopen with original, optional derived PNG and strict bounded JSON metadata; invalid inputs preserve prior workspace. No persistent history.
- Added privacy warnings for private project saves and flattened output with hidden privacy effects.
- Added project, render and malformed-input regression tests. Full parity and real-device/UI acceptance remain pending.

## 0.2.0-preview — capture and local library
- Added frozen-frame exact-pixel region selection (drag and numeric), same-display session repeat, logical multi-display composition and cancelable countdown.
- Added experimental selected-window snapshot with explicit source selection, timeout and cancellation; macOS permission preflight/request.
- Added explicit local flattened PNG library with SQLite persistence, title/tag/date search, favorites and reversible trash.
- Added automated capture-geometry and local-library tests; native packaging now checks SQLite plugin deployment.
- Full live-device acceptance and full parity remain pending.

## 0.1.0-preview — early acceptance development
- Added standalone architecture diagram and native private CI package targets (macOS Intel, macOS Apple Silicon, Windows x64; Linux compile/test).
- Added selected display and delayed capture, raster arrows/shapes/text/highlight/pixelation/solid cover/crop, rotate/resize, bounded undo/redo and restore original.
- Added conservative manual exact-overlap vertical image stitching, local optional Tesseract OCR, experimental video-only MP4 recording.
- Extended tests and acceptance guide; preserve existing Apache 2.0 license. Native builds, runtime tests and full feature parity not yet accepted.

## 0.0.1 — Phase 0
- Defined requirements for an independent, private local-first screen capture application, targeting macOS Intel/ARM, Windows and Linux X11/Wayland.
- Introduced canonical feature-parity manifest, acceptance criteria, architecture, roadmap, and verification plan.
- Created C++17 core state and capability checks and Qt Widgets desktop starter with import/preview, explicit clipboard, PNG export and experimental primary-display capture.
- Added portable core checks, traceability validation, Qt image regression and offscreen smoke test source; CI template.
- Added repository contributor guidance and reusable development skill.
- No real-device or Qt acceptance claimed; no capture portal implementation, recording or advanced editing yet.
