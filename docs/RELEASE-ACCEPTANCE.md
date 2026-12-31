# CapSnagit v0.46.0-preview — local acceptance guide

**This is an incomplete acceptance candidate, not Snagit feature parity.** Only download a package from a successful native build for the expected commit and platform. Public GitHub Actions preview artifacts expire; retrieve them from Actions subject to GitHub access rules. Check the matching SHA256SUMS.txt after extracting the GitHub artifact. Package creation is conditional on successful build and CTest. A build/packaging workflow is not proof of runtime capture permission or device correctness.

| Artifact target | Native host |
|---|---|
| macos-x86_64 | Intel Mac, macOS 13+ proposed |
| macos-arm64 | Apple Silicon Mac, macOS 13+ proposed |
| windows-x64 | Windows 11 x64 |
| Linux | compile/test only, no installer in this candidate |

Manual packages are unsigned or ad hoc and NOT notarized/certified. Do not weaken OS Gatekeeper or antivirus settings. Review provenance and use an appropriately signed build if your OS requires it. Qt and media codec license review is a release gate before external distribution. Tesseract is not bundled; OCR requires a separately installed trusted local executable with the selected language data (English by default).

## Acceptance cases
Use synthetic data only. Record OS/version/architecture, git commit, exact artifact, hash, result (PASS/FAIL/NOT RUN), steps and screenshot if non-sensitive.

1. Open a local PNG, verify preview, resize window and export PNG. Verify exact dimensions and pixels for unedited image. Cancel overwrite then approve if desired.
2. Capture a selected display with an optional delay. On macOS v0.29+, the still-display backend uses CoreGraphics; verify Screen Recording permission request/revoke, display identity, Retina physical pixels, orientation, protected content and previous-workspace preservation. Grant OS screen permission only for testing. Deny permission and verify meaningful status; black/partial content is a known experimental limitation, never bypass protected content. Confirm multiple screens and disconnection.
3. Apply arrow, rectangle, ellipse, line, highlight, text, pixelation and solid cover. Test crop, proportional resize, rotate, undo, redo, restore original. History has a per-stack 96 MiB/20-state cap; large images may lose undo. Solid covers and pixelation do not certify secure redaction; private source and history retain source pixels.
4. Load static overlapping frames; use Edit > Append overlapping file down/right. Equal width for vertical, equal height for horizontal, exact overlap at least 16 rows/columns; reject full repeats and dynamic overlaps. Guided live cases below.
5. Export PNG, JPEG, BMP, WebP or TIFF where Qt reports encoder availability. Clipboard copying only on explicit user command. Verify codec support and no unintended file replacement.
6. If trusted local Tesseract with selected language data is installed, invoke OCR from the Edit menu. Verify recognized text, bounding boxes and confidence in the review dialog; cancel without copying, retry and explicitly copy reviewed text. Timeout, cancellation and missing executable must report failure without changing the workspace.
7. Open Recording > Local recording studio (experimental). Select display and no audio, start, pause/resume, stop, save to a new MP4 path. Confirm indicator, permission, codec and playback. See extended recording cases below; no claim of real-device sync or encoder reliability until tested.
8. Close or replace unexported workspace; confirm no silent replacement. On Wayland, verify monitor still capture through the system XDG ScreenCast portal and PipeWire, with portal-controlled source selection and frozen-frame region cropping. Deny/cancel portal access and confirm no fallback to XWayland or another display. Window capture and recording remain backend-dependent; verify unsupported sources fail clearly while local image editing remains available.
9. Inspect no app-generated network traffic using your normal local tooling; this is planned security acceptance, not validated by source alone.

## New capture and library cases

10. Capture selected region by drag and numeric X/Y/width/height, confirm exact pixels on Retina and standard displays. Cancel picker and countdown; old workspace remains. Repeat region in session; disconnect/change DPI and verify rejection.
11. Capture all displays with negative origins, gaps and mixed DPI; verify logical-scale composite; reject mirrored or overlapping geometry. Cancel all-display confirmation.
12. Select distinct window with recognizable synthetic content; verify isolated window frame with no unrelated display pixels. Close selected window, deny permission or cancel; ensure previous workspace remains. Some Qt backend/OS combinations do not support window capture.
13. Explicitly save flattened image in local library; reopen after app restart. Search title/tags/date, favorite, rename, trash and restore. Confirm no auto-save and no original history in stored snapshot. Inspect displayed local library path.

## Editable project cases

14. Create two overlapping annotations; edit geometry, color, thickness or text via Edit > Manage annotation layers. Raise/lower, hide/show, delete, and undo/redo. Verify original pixels remain unchanged. Test with a 4K image and many layers.
15. Save private .capsnap project, reopen it, edit and export flattened PNG. Cancel overwrite, approve overwrite, reject malformed or newer-version file; previous workspace remains. Open the same synthetic project across all systems (font-dependent text differences may occur).
16. With editable layers, try crop/resize/rotate/stitch: confirm cancel leaves unchanged state, approval bakes visible objects, undo recovers prior objects within budget. Restore original.
17. Hide a solid-cover or pixelation layer, attempt clipboard/export/library save and verify warning. Save project and verify privacy warning; the project deliberately retains source pixels. Confirm export does not constitute a saved editable project, and close/replace prompts save/discard/cancel.

## Presets, hotkeys and scrolling cases

18. Create fixed-region preset with exact pixels, delay and export prompt, restart, invoke preset on selected display and verify dimensions; cancel invalid selection and output prompt. Create duplicate name/key and verify refusal. Check read-only or malformed settings behavior.
19. Native hotkeys: assign and enable F-key presets per session; verify Command+Shift on both Macs, Ctrl+Shift on Windows and X11. Confirm dialog appears from another app; cancel preserves workspace; test native conflict, disabled key, held key, editing presets, shutdown cleanup, Wayland refusal. Do not use private content.
20. Capture known static image region and append live down/right with overlap; verify complete exact geometry, confirm no change after ambiguous/failing append, disconnect or scale change, cancellation, wrong axis and repeat/full frame. Confirm no capture beyond explicit commands. Automatic scrolling and confidence-based dynamic seam matching are not yet implemented.

## Advanced editor and redaction cases

21. Select Pen or Marker, draw short curved paths, edit start coordinates to translate entire path, adjust width/color and visibility, reorder and undo. Try a very long stroke and verify the 512-point limit is explained. Save/reopen a schema 2 .capsnap; separately open legacy schema 1.
22. Add callout by dragging from box to target, numbered step by click, fill shapes, spotlight, magnify and soft blur. Edit properties; reorder and renumber steps then undo once. Inspect text clipping on small canvases. Objects stay editable; direct handles not yet provided.
23. Cut a full-width row band or full-height column band (whole dimension must be refused); add border and shadow. Inspect exact preserved pixels, cancel layer bake, then approve and undo.
24. On synthetic image with colored sensitive fixture and magnified duplicate, add solid covers. Choose File > Export secure redacted PNG. Hidden privacy effects or missing solid covers must block export; preview masks before sampling and last. Inspect saved pixels and metadata; original .capsnap remains separate. Review all pixels for uncovered or previously baked duplicates.

## Local OCR and index cases

25. Use a synthetic image with multiple text lines and a reserved example email. Choose a locally installed OCR language; check word boxes, confidence and reading order. Try missing language, missing executable, cancellation, timeout and empty result; confirm old workspace and clipboard remain unchanged. OCR recognition accuracy depends on the local engine.
26. Review synthetic email, phone, test payment number and labeled placeholder matches; no box is selected by default. Select only desired suggestions and create editable solid covers in one undo. Inspect exact pixels and recheck all text manually before reviewed redacted PNG export. False positives and misses are expected.
27. Select a recognized word, choose a background and patch or remove text. Verify clipping, contrast, undo/redo and project reopen. Patching is visual editing, not secure redaction or reconstruction of hidden pixels.
28. Save ordinary library snapshot and confirm text search does not index it. Explicitly review text and consent to save an indexed snapshot; enable OCR-text search, find by synthetic text, reopen, clear per item and all entries (including trash) and confirm persistence after restart. Upgrade a v1 catalog fixture; original snapshots survive. Clearing text is not secure deletion of SQLite pages, backups or files.

## Multiple regions, timed sessions and guides

29. Capture a synthetic display with several separated regions; add 2–16 nonoverlapping areas, inspect composition preview and cancel without modifying old workspace. Accept and verify exact physical pixels, zero/transparent gaps and no outside pixels. Reject overlaps and choose new regions after DPI/source change.
30. Choose Capture > Capture transient menu (delayed display); open a synthetic popup during countdown and leave it open. Verify visible content; cancel, test actual compositor and protected-content limits. This is delayed display capture, not object isolation.
31. Open Guide > Create or open illustrated guide. Start manual session, click Capture step, switch to synthetic content during three-second delay, stop and review. Repeat with periodic 2–60 seconds and selected count. Confirm visible indicator, no files before explicit save, no new frames after Stop, discard leaves existing steps, source disconnect/permission loss/limits stop session without fallback. Controller may appear in captures; move to other display if possible. On Wayland import local pictures instead. Actual timing and protected content need live acceptance.
32. Add current flattened image, a reviewed redacted image and a local fixture; inspect alpha-to-white and privacy, reorder, edit instructions, place/clear marker. Save .capguide and reopen on all OSs; cancel overwrite, reject malformed or newer-schema guide without replacing current; close with unsaved edits prompts. Verify no source layers or external refs in guide. Try step/pixel/text limits.
33. Export both PDF layouts, one page per step, view in local PDF viewers at 100% and print preview; verify legible text, image aspect, marker, ordering, no underlying private project data. Try excessive layout text and canceled/approved overwrite. Inspect all pages and instructions for uncovered information; no certified secure PDF guarantee.

## Local recording studio

34. Select display, region and window independently; review exact crop and letterboxing, select 720p/1080p, 15/24/30 fps and quality; verify actual MP4 metadata and playback. Deny screen permission, disconnect, resize or revoke source; verify stop without silent fallback. On Wayland confirm only camera source available; try local image import. Capture controller may appear in output.
35. Select a camera, deny permission then grant with OS controls. Camera still: preview, cancel, accept one frame. Record camera-only, then screen+camera inset, move to four corners, adjust width/shape, toggle camera-only and screen-only compositions. Verify camera stays active as disclosed during composition switches and stops on pause/stop. Whole-camera blur is not background masking; check preview and encoded content. Unplug camera; no substitution.
36. No audio by default. Select a permitted audio input; deny and retry, check peak meter and mute; record synthetic signal/voice for 30 minutes, check actual AAC tracks, drift, pauses, frame counts, playback and 1% dropped frame target on reference hardware. If OS exposes an authorized monitor input choose it explicitly and verify system audio; native loopback/mixing not provided. Backpressure shall stop rather than silently drop unbounded audio.
37. Enable pointer highlight only for selected display/region, draw and clear arrow on frozen preview while recording; check encoded overlay positions. No click listener is installed during recording; the separate guide-only listener is never active in recording mode, and click animation remains pending. Verify no idle/background device activation and frame/audio submissions stop on pause/stop; verify accessible status/control descriptions.
38. Save to new MP4, reject existing destination, discard with confirmation. Close with pending recording and keep for recovery, reopen pending list and save a copy. Induce controlled disk-full/abrupt process termination with synthetic fixture in test environment; verify pending source retained where possible, no claim of repair/playability after crash. Check instance lock, permissions, source path bounds and capture app's local-only behavior. Review pending files/clear explicitly; normal deletion is not secure erasure.

## Outstanding release gates
Full native capture adapters for window/region and Wayland, advanced editable transforms and exact shape/multiple selection, global custom-stamp catalog, themes, reliable automatic scrolling and native click-triggered step acceptance, semantic detection and background-aware OCR edits, native loopback/mixing, camera background segmentation, click animation, live narration and real-device media playback/A/V sync, project/recording thumbnails and library backup/restore, advanced guide templates, automation and signed production packages. See full feature matrix. No claim of full parity until every required item has passed or the user has approved an explicit exception.

## Local video editing (trusted separate FFmpeg/FFprobe installation)
39. Confirm exact trusted local executable paths; test missing tools and cancellation, select a synthetic H.264/AAC MP4, inspect duration/size/audio and review a decoded frame. Reject URLs, non-files, symlink inputs, unsupported formats, multiple video/audio streams and attached album art. Verify no original changes.
40. Keep beginning/end/middle range, remove a middle section, review preview at both boundaries. Compare duration, visual sequence and A/V sync across different frame rates, nonzero stream offsets and actual recordings. Cancel an operation and try an existing destination; no replacement.
41. Join ordered synthetic clips at different dimensions including one without audio; verify normalized letterbox, rate, playback, inserted silence and explicit mute. Inspect no subtitle/data tracks or source container metadata copied.
42. Export animated GIF (≤30 s), verify loop, frame pacing and bounds. Extract still PNG at known time and compare pixels with playback. Verify no video/audio source replacement.
43. Filter synthetic voice-like/noise fixture and compare before/after audibly; fixed FFT-based filter only, no quality guarantee. Build slideshow from ordered stills, select existing local audio narration, verify length, silence padding/truncation, dimensions and timing. No live narration recording in this dialog.
44. Cancel/force tool failure, invalid destination, full disk and interrupted processing; verify no partial output published and no unattended capture, no network from app or trusted dependencies. Inspect temporary files after crash; no secure erasure guarantee. Explicitly decline and approve OS-viewer handoff; no automatic open.

## Editor viewport, stamps, style presets and overlays
45. Open a synthetic pixel grid and fit, zoom 25/50/100/150/200 percent, scroll both axes and draw at known physical pixels; test mixed-DPI displays. Dialog captures remain fit. Zoom never changes original or exported dimensions.
46. Select topmost visible layer, drag to bounds, align each anchor edge/center, snap 8/16px, duplicate, undo/redo and select hidden/overlapping objects through the layer dialog. Test strokes with extremes; approximate hit and anchor alignment are not exact glyph bounds. Confirm privacy-effect movement warning, cancel and review exposed pixels.
47. Draw all five original vector stamps, resize/change color via layer dialog, import synthetic alpha PNG/JPEG/BMP/WebP (where codec available), resize/duplicate, save schema 3 and reopen. Reject bad file, symlink, unknown schema, oversized image and malformed payload; prior workspace retained. Older schema 1/2 projects open. Custom stamps are normalized to 96px and may lose fine detail; no content-path lookup after importing.
48. Save named quick style, reuse brush and explicitly apply to a selected compatible layer, undo; restart and verify settings. Replace or delete style only after confirmation; invalid settings retain file and disable edits. Theme/effect presets pending.
49. Choose current UTC, OS and image dimensions independently and add a manual label. Verify no unselected metadata, correct content, contrast, clipping at small rectangle and editable text. No claim of original capture timestamps or automatic source detection. Review before exporting.

## Local image operations
50. Open a synthetic image with two identical disconnected regions, choose Edit > Local image operations, drag a bounded region and click seed. Test exact/tolerant connected-color mask, pink selection preview, transparent output including zero RGB, cancel and verify previous document unchanged. Try seed outside region and >4 Mi-pixel region.
51. Move or remove a selected synthetic object using a reviewed seed and transparent/opaque flat repair; test overlapping offset, invalid out-of-bounds target, alpha, original restoration and undo. Confirm repair is not actual reconstructed background; visible privacy covers can be baked into derived pixels.
52. Simplify synthetic screenshot cards with background seed, grouping and minimum component size, review/uncheck candidates, preview background and rectangles, apply one history command. Edit/reorder geometry, save and reopen current project and undo before save. Tiny/nonrectangular/semantic objects may be missed; original remains private and ordinary export is not secure redaction.
53. Profile large source with small selected region, dense mask and many disconnected components under the 4 Mi-pixel work cap, cancel review, validate original remains. Measure CPU/memory/latency on actual supported hardware before acceptance.

## Batch still-image operations
54. Open File > Batch images locally, choose explicit synthetic PNG/JPEG/BMP/WebP/TIFF where supported, existing folder and safe prefix. Review numbered plan, rotate/resize/grayscale/frame and format conversion, inspect output pixels and alpha (JPEG/BMP white), no inherited metadata. Compare original bytes.
55. Try duplicate/corrupt/missing/oversized/symlink source, unsupported encoder, invalid prefix and existing same-case/different-case destination; verify per-item refusal and existing bytes intact. Try disk full and force interrupted app; inspect private staging directory and completed outputs. No atomic no-clobber guarantee against hostile concurrent changes.
56. Run 64 synthetic fixtures with mixed sizes, cancel between files, verify count and reported outcomes, no additional files after stop. Measure actual performance, responsiveness and storage usage; test encoder availability independently on each OS.

## Typed catalog and storage
57. Save flattened image and private editable project with hidden/visible layers; open each from library, verify exact project/original preservation, title/tags, manual source and collection, all sort options, selected image thumbnail and restart. Open a user-approved local MP4 copy with explicit viewer handoff, check playback and source bytes. Do not mistake MP4 header check for validation.
58. Open an existing v1/v2 fixture and migrate, verify OCR remains opt-in, image entries and tags retained. Try opening a second instance; lock should refuse concurrent catalog access. Review source label manually; no automatic app identifier.
59. Move item to trash, recover via normal restore, then explicitly purge one synthetic item; verify other files and original external media unchanged. Simulate interrupted staged file using fixture; recover matching row and report unmatched/orphan/missing/unrecognized without deleting. Verify disk accounting and 10 GiB/count refusal using controlled test environment.
60. Cancel streamed recording copy between chunks, force copy/DB/storage errors and inspect cleanup/recovery; test POSIX mode or Windows inherited ACL behavior. Full media content validation remains pending. Purge is not secure erasure.

## Verified local catalog backup and restore
61. Create a synthetic library with PNG, hidden editable original, approved recording, OCR index, tags, favorites, collection and trash. Export to a new local directory and compare SHA-256 manifest and all media bytes. Inspect permission modes/ACL, and understand plaintext contents.
62. Restore to a new local library; browse it and reopen each type. Check metadata, original pixels, editable layers and trash; default library and backup unchanged. Restart and browse restored directory again; new saves still go to default library.
63. Cancel during large-file copying and try existing/mixed-case/nested targets, orphan/missing/unrecognized media, tampered entries, extra and linked files, and a broken catalog. Verify no complete new destination is published or previous target replaced. Only restore trusted backups.
64. Simulate disk-full and interruption in controlled disposable local folders, review incomplete staging, and measure copy responsiveness and memory usage. No secure erasure, authenticated signature or hostile filesystem race guarantee.

## Still pointer marker
65. Restart with default marker disabled. Enable the session toggle; during a delayed capture hold the pointer over a synthetic target. Confirm marker anchor at the sampled position on one display, including mixed DPI, all-display logical compositions and negative origins. The marker is original and may coexist with a backend-composited native cursor.
66. Capture a crop and disjoint areas: place pointer inside, outside, in a gap and near a boundary. It must never be added outside chosen pixels. Try moving the pointer during capture; samples may omit marker, and two matching samples do not guarantee motionless capture.
67. Change color, move, hide, delete, undo, save and reopen the layer; compare original pixels. Turn off marker for guided scrolling; window/recording capture does not use this separate still marker. Verify UI and keyboard on actual macOS Intel/ARM, Windows and supported Linux sessions.

## Visible accessible object capture
68. On actual supported Windows, select Visible object capture; hover over a synthetic accessible control during countdown. Verify only its visible physical bounds are captured and inspect/crop before accepting. Confirm previous document remains intact on cancellation.
69. On actual macOS Intel and Apple Silicon, grant Accessibility permission in System Settings, relaunch if requested, and repeat with a synthetic accessible control. Deny permission first and verify the app explains the asynchronous permission flow without replacing the current document. Verify Retina scaling, negative display origins, cross-display rejection, pointer movement, changed AX identity/geometry, secure and unclassified text-field refusal, and a protected/occluded target. Confirm the app never reads element names or values and only saves reviewed visible pixels.
70. Test two displays with different DPI, negative origins, password/offscreen/unavailable control, control that disappears or moves, cross-display window/control, and blocked or slow accessibility provider. No silent fallback or hidden-content bypass; a rectangle can contain occluding or blank/protected pixels. Read result warnings.
71. On supported Linux, choose visible object and explicitly select its rectangle on a frozen display; native accessibility lookup is not provided there. Check no hidden event hooks, retained element text/values or unsolicited network traffic; inspect temporary staging after forced termination.

## Offline captions and local chapter excerpts
71. Import a synthetic local SRT with several cues. Review/edit timestamps and text; refuse overlapping/out-of-order/malformed entries and invalid UTF-8. Export new SRT and WebVTT, confirm content and escape behavior, test existing/case-colliding outputs. Original file remains unchanged.
72. Separately install a trusted offline whisper-cli and a compatible local model alongside existing approved FFmpeg/FFprobe. Choose a synthetic or consented local media file with speech (under 30 min). Confirm parameters, cancel an operation, compare reviewed captions against speech and timing, test language selection, missing/incompatible model and silent input. No app-side model download. Synthetic fixture CLI is not a speech accuracy test.
73. Group captions by a chosen chapter interval and review/edit suggested timestamps/excerpts. Export new TXT; no AI-generated narrative. Test sensitive text handling, local staging cleanup, interrupted conversion and free-storage errors. Verify external tools offline and review actual model performance.

### Keyboard canvas accessibility (v0.18)
74. Open a synthetic image and use Tab/Shift+Tab to focus and leave the canvas. Verify focus contrast on bright and dark backgrounds; arrow moves 1 physical image pixel and Shift moves 10 at fit, 25%, 100%, 200% and mixed display DPI. Home/End clamp to corners; viewport pans when zoomed.
75. With each annotation family, use Enter/Space to anchor and finish; click actions use two presses without movement. Test crop/row cut, arrow, click step, pen/marker, layer select and move, and privacy review prompts. Escape before commit, Tab away, tool/image/zoom change and hold-down Enter must not submit unintended edits. Verify mouse path still works. Confirm region picker uses the same exact pixel coordinates, and Enter on canvas does not accept the dialog prematurely.
76. Use VoiceOver, Narrator and a Linux screen reader with platform keyboard navigation enabled. Check announced canvas coordinates, anchored state, focus order, disabled/read-only controls and visible contrast at different DPI/theme settings. No certification is implied by the synthetic event suite.

### Resource safeguards (v0.19)
77. Run the resource suite locally with the declared OS/hardware/toolchain. Review four elapsed synthetic observations, 256 MiB raster cap (including padded/high-depth pixels), 100-object cap and bounded undo/redo. Confirm invalid image or edit preserves prior state; verify older undo entries expire without modifying the current document.
78. Use nonsensitive actual displays for 100 repeated 1080p and 30 mixed-DPI 4K captures. Measure end-to-end selection-to-preview latency and OS-observed peak/retained memory; check focus, scrolling and p95 pointer-to-paint with 100 objects. Separately test 1080p30 recording for 30 minutes, dropped frames, actual A/V drift and storage/recovery failures. Record hardware specs and compare with NFR-03–07. Synthetic CI timing is not this acceptance.

### Local integrity and redaction review (v0.20)
79. On each real local filesystem, save a new image, project and guide/PDF. Test approved replacement, unapproved and late collision, read-only/inaccessible parent, symlink where supported, interrupted output, scarce disk space and POSIX permissions or Windows inherited ACLs. New outputs require same-volume atomic no-replace support. Verify prior bytes survive failed operations; inspect leftover staging after crash without treating deletion as secure erasure.
80. With synthetic sensitive pixels, verify reviewed secure PNG export avoids exposed cover pixels and private source metadata, refuses hidden privacy layers, and retains private original only in the editable project. Use independent pixel/metadata tools and audit unselected/baked duplicate regions. Instrument actual launch/capture/edit/OCR/record/export for network behavior and audit third-party SDK/CLI dependencies; see SECURITY-REVIEW.md. CI suites are not a security certification.

## Two-axis screenshot grid
79. Prepare a nonsensitive static image with distinct coordinates and deliberately overlapping screenshot tiles (at least 16 identical pixels across each full seam). Use Edit > Assemble tiled screenshots…, choose 2×2, 3×3 or 4×4 and assign each cell. Verify dimensions and every seam at 100%, compare exported pixels with the source, then verify the new unsaved workspace is independent. Try canceling both selection and preview, or declining replacement of an unsaved project. Duplicate paths, reordered/mismatched frames, unequal strip widths/heights, full repeats, ambiguous patterns and over-budget inputs must fail without replacing the project. Validate modal focus and ordinary file selection on every native OS. Capture automation and changing/sticky content are still out of scope for this milestone.

## Reusable local stamps
80. Open Edit > Manage reusable stamps…, add a nonsensitive local PNG/JPEG, review thumbnail and name, rename/remove in the dialog, cancel to verify nothing changed; then save and restart. Place a stamp by selecting the Stamp tool, dragging a rectangle and choosing the saved name. Save/reopen the project, remove the catalog entry, restart and reopen the project; embedded pixels must remain. Try duplicate names, over-limit images/count/combined bytes, and two simultaneous catalog editors; the stale writer must refuse instead of replacing another edit. Confirm stored catalog has only reviewed names and PNG pixels, no original file paths. Check OS settings permissions and backup behavior. Deletion is not secure erasure.

## Multi-layer editing
81. Create visible rectangle, pen and line layers, open Edit > Manage annotation layers…, select two with Ctrl/Command or Shift and confirm group anchor highlight. Move by a numeric offset with 8/16-pixel snap; near edges ensure all selected layers move the same distance and unselected layers stay. Try all six selected-bounds alignments and undo/redo each operation as a single change. Save and reopen the project. Include a hidden layer, solid cover, blur, pixelation or text patch; group actions must be disabled or refuse. Single-layer actions remain available only for an individual selection. Inspect text and stroke clipping; anchors rather than exact rendered outlines define the bounds.

## Manual screenshot seam
82. Use Edit > Manually join screenshot seam… on nonsensitive overlapping screenshots. Choose down/right, set overlap and the portion to keep from the current image, generate a preview and inspect at 100%. Compare exact static input first, then change a pixel in the overlap and verify the mismatch count and cutoff. Change any seam setting and confirm Apply is disabled until regenerating. Cancel and verify the workspace stays unchanged; apply and verify undo. Try no overlap, wrong cross-axis dimensions, over-budget input and existing privacy/text-patch layers. This is deliberate manual composition and may omit or duplicate changing content; apply secure redaction after stitching, not before.

## Local OCR literal find
83. On a nonsensitive screenshot containing repeated names, punctuation and multiword labels, run local OCR with trusted installed language data. Open Find text, search a substring, multiword phrase, punctuation and a non-Latin phrase; toggle Match case. Select matches to inspect whole padded word regions and confidence; ensure nothing happens automatically. Change query after checking boxes and verify the selection clears. Check only intended regions and apply covers; one undo restores all. Review missed/misrecognized text, then use the separate secure PNG review. Confirm the project contains geometry rather than searched strings for new covers, and no query history is stored. Phrases crossing lines and character-level bounding boxes are not supported.

For v0.25.1 and later macOS candidates, verify the bundled app launches on a clean local system with no Qt SDK installed; create/reopen a local catalog and confirm no external SQL driver is needed. CI filters unused SQL plugins and fails on macdeployqt errors, but a clean-machine runtime test and signing/notarization remain acceptance tasks.

Compact guide (v0.26): export five short synthetic steps and inspect three A4 pages, marker positions, image aspect and complete text. Make the middle and adjacent steps long enough to require full pages: confirm continuous sequence, no overlap or clipping, and page footer. Save/reopen schema-2 compact guide, switch to either legacy layout and save schema-1 copy. Refuse unapproved replacement and invalid input; compare prior PDF bytes. Visual review is required; PDF is not a redaction certification.

Line styles (v0.27): draw horizontal, vertical, diagonal and very short solid/dashed lines and filled/open/double-ended arrows; inspect wings, gaps and caps at several widths and zooms. Switch a selected line/arrow through all five styles in Editable annotations properties, verify unchanged anchors and color, undo/redo and group movement. Save mixed stamp/style schema-4 project, reopen on each target; remove new styles and save a schema-1/2/3 compatible copy. Verify existing legacy rendering.

Saved-project preview (v0.28): save a synthetic project with visible and hidden annotations, select it in the local library, confirm there is no automatic project preview and click Preview private project. Inspect correct visible layers, size and warning; select another item, change filter/trash and verify prior pixels disappear. Confirm active workspace is unchanged, original file bytes and library file count unchanged, missing/invalid/linked/oversized file fails; try a large trusted project using normal Open capture. Ordinary preview is not secure redaction.


20. Periodic/time-lapse capture: select one fixed display and a 2–60 second interval; Start must capture the first frame immediately, later frames at the selected interval, and Stop must halt further captures. Review thumbnails and select exactly one frame to accept. Verify cancel/no-selection preserves the previous workspace, permission revocation stops the session, display topology changes fail closed, and no files are written automatically. Test the 60-frame and aggregate memory limits.


21. Windows DXGI still capture: on Windows 11 x64, verify the Qt Multimedia FFmpeg backend is deployed; capture each monitor and mixed-DPI layouts, inspect physical pixels, orientation and color, hot-unplug/reconnect, protected content and capture of the app after it hides. Denial/backend failure/timeout must preserve the prior workspace. Record Windows build, Qt Multimedia/FFmpeg plugin versions and exact commit.
22. Wayland ScreenCast portal: on supported GNOME and KDE sessions, choose a monitor through the system picker, cancel and deny the request, test a window source if the portal offers it, disconnect/revoke access, and inspect image geometry/color. Verify no persistent source ID, no all-display composition or periodic fixed-source session, and no document mutation on failure. Test missing portal and PipeWire separately; XWayland must remain classified as Wayland.

23. Wayland ephemeral-source guard: after one portal-authorized region capture, attempt repeat-region, fixed-region reuse and guided vertical/horizontal append. Each must be rejected before countdown or scroll prompts because the portal does not expose a stable monitor identity; the previous workspace remains unchanged.


24. Selected-window still capture independent of recording: build with CAPSNAGIT_BUILD_RECORDING=OFF on Qt 6.6+ and verify the Selected window action and saved window presets still work. Choose multiple windows; cancel, close a window before capture, deny permission and force timeout. Confirm only selected-window pixels are returned and failures preserve the previous workspace. Repeat on Windows, macOS and supported X11 environments; record whether the installed Qt provider uses WGC, ScreenCaptureKit or another native backend. Do not infer Wayland window capture from monitor ScreenCast support.


25. Live region overlay: on each stable-display OS, select a region while the desktop remains live; verify overlay boundaries, focus, Escape cancellation, topmost behavior, no overlay pixels in the final image, exact physical crop and mixed-DPI/negative-origin mapping. Change display geometry/scale before capture and verify refusal. On Wayland, verify the system portal remains in control and the frozen-frame region selector is used instead.

26. Live overlay UI regression: verify synthetic drag geometry is returned exactly, an undersized selection is not accepted, and Escape cancels with no region. Repeat manually on native window systems to verify real desktop composition and focus.

## P2.11 text alignment and schema 5
- Verify legacy point-text defaults remain visually unchanged.
- Drag a bounded text box and check left, center and right alignment with wrapping; verify alignment edits on selected Text and Callout layers are undoable and redoable.
- Verify callout text-box alignment does not move the leader target or alter text/color.
- Save/reopen a schema 5 project containing both aligned text and callout layers; verify exact alignment and geometry.
- Reopen schema 1–4 fixtures and confirm legacy tool-default alignment remains unchanged.
- Cross-host font rasterization, font family/style selection, native screen-reader announcement and keyboard endpoint editing remain pending acceptance.
## P2.12 font family and weight
- Verify font picker availability for Text and Callout creation and selected text/callout layers, with normal/bold choices.
- Confirm font family/weight changes update rendered glyphs and hit bounds without changing text, color, anchors or alignment; undo/redo restores the previous typography.
- Save/reopen a schema 6 project and verify font family and weight on text and callout layers.
- Verify schemas 1–5 still load with the legacy system-font bold default; malformed family strings and unsupported weights fail closed.
- Italic/underline, advanced typography, cross-host font substitution/rasterization and native accessibility remain pending.
## P2.13 italic and underline
- Verify italic and underline toggles in the font picker for Text and Callout layers.
- Confirm rendered glyphs and hit bounds update, and that changing styles is undoable/redoable without changing other text properties.
- Save/reopen schema 7 with styled Text and Callout layers; verify both boolean fields and strict rejection on non-text layers.
- Reopen schemas 1–6 and confirm italic/underline default to disabled.
- Cross-host font rasterization and advanced typography remain pending.
## P3.1 confidence-based guided scroll overlap
- Capture two vertically overlapping frames with exact pixels; confirm the exact matcher remains in use.
- Change one or a few pixels in the overlap; confirm a unique high-confidence tolerant match appends the new region without duplicate rows.
- Change a large part of the overlap; confirm the operation refuses to append and preserves the current workspace.
- Use uniform/repeating content and confirm ambiguous matches are rejected rather than guessed. Verify tolerant matching refuses a near-identical full-frame repeat and requires at least 16 newly revealed rows/columns.
- Repeat horizontally; verify dimensions, alpha and pixels at the seam. Confirm tolerant joins display a distinct warning to inspect the seam, while exact joins retain the normal review message. Confirm manual scroll, stationary region and review are still required. Verify multi-tile grid assembly still rejects nonexact seams.

## P2.18 precise canvas hit testing
- Select outline rectangles and ellipses at their borders; verify their empty interiors do not select. Filled variants must select their interior.
- Click the corners of ellipse and polygon bounding boxes outside the actual shape; verify no false selection.
- Select concave polygon interior, edge and outside points; select line/arrow segments and heads; verify freehand path hits follow the stroke rather than its full bounds.
- Verify thick marker/arrowhead extents, topmost visible ordering and hidden-layer skipping. Text/callout control boxes remain approximate.
- Test on native pointer devices at standard and Retina scaling; record visual target and accessibility results separately.

## P2.17 direct canvas multi-selection
- In Select mode, Shift-drag a marquee across visible annotations and confirm every intersecting hit bound is added to the selection.
- Shift-click an existing selected layer to remove it, and Shift-click an unselected layer to add it.
- Drag any selected layer; confirm all selected layers move together with relative offsets intact, snapping/clamping applied consistently, and one undo/redo restores the entire group.
- Confirm hidden layers, privacy effects and information overlays cannot join group selection; normal click outside clears the group.
- Confirm the accessibility description advertises the Shift gesture only in Select mode. Precise shape hit testing and native acceptance remain open.

## P2.16 polygon topology validation
- Draw a simple concave polygon and confirm it renders and saves normally.
- Attempt a nonzero-area bow-tie and a path whose nonadjacent edges touch; verify the geometry is rejected before rendering or saving.
- Close a polygon by repeating its first point as the final point; verify the closing marker is accepted and survives schema 2 save/reopen.
- Confirm a 512-point valid polygon remains responsive and invalid paths preserve the previous document.

## P2.15 configurable shape fills
- On rectangle, ellipse, filled rectangle, filled ellipse and polygon tools, exercise Tool default, No fill, Solid, Linear gradient and Hatch.
- Set distinct primary/secondary gradient colors and verify direction, clipping to shape bounds and persistence after save/reopen.
- Edit fill style and gradient color on a selected layer; verify undo/redo restores both values.
- Verify schema 8 stores fillStyle and fillColor2, rejects invalid combinations and preserves schema 1–7 compatibility.
- Confirm hatch rendering is distinct from solid fill; texture libraries, advanced gradient controls and native accessibility remain open.

## P2.14 filled polygon
- Draw a polygon using the freehand point path and confirm the enclosed area is filled with the selected color and the outline follows the vertices.
- Verify three distinct non-collinear vertices are required, all points remain inside the image, and movement translates every vertex.
- Save/reopen a polygon project and verify all vertices and the Polygon tool identifier survive using schema 2.
- Pattern/gradient fills and self-intersection handling remain pending.

## Click-triggered guide session (P3.2)

84. On Windows 11 x64, macOS Intel and Apple Silicon, and Linux X11, create a guide with synthetic content and start a click-triggered session. Confirm the separate consent prompt, visible controller, left-click-only trigger, bounded frame count and in-memory behavior. Click in the selected display outside the controller and verify the step image and marker coordinate on mixed-DPI displays and a negative-origin display; click on the controller or another display and verify no frame. Confirm the controller briefly hides and returns without being included in the captured image; a double-click within the 800 ms debounce window must not create duplicate steps. Stop and verify no additional frames; discard and verify existing guide steps remain unchanged. Save/reopen only after review.

85. On macOS, deny Input Monitoring first, confirm the listener does not start and the UI explains how to grant permission and retry; grant/revoke during testing and verify fail-closed stop. On Windows, exercise hook registration failure. On Linux X11, test a normal click and a short click; polling may miss very short presses, so manual capture must remain available. Under Wayland, XWayland-in-Wayland, offscreen and unknown sessions, confirm click mode is refused and manual/local import remain available. Verify no keyboard, typed text, mouse-up or persistent click history is observed or saved. Use synthetic, non-sensitive content only.

## Expanded sensitive-data heuristics (P3.3)

86. Use synthetic OCR TSV and screenshots only. Verify candidate suggestions for email, phone-like numbers, Luhn-valid card numbers, formatted US SSNs, checksum-valid IBANs, GitHub PAT/AWS access-key/Google API/Stripe live-key prefixes, JWT-like tokens, PEM private-key headers and labeled secrets. Every candidate must start unchecked; inspect its word boxes and confidence, select only intended matches and apply one undoable cover batch. No candidate is automatically covered or saved.

87. Verify invalid SSN groups and invalid IBAN MOD-97 check digits are rejected as those types; include malformed, short, overlong, OCR-split, false-positive phone-like and non-Latin cases. Confirm the 128-candidate cap refuses rather than truncates, previous model remains intact on errors, no network access or content/token logging occurs, and only separate explicit reviewed-text save can persist OCR text. Real Tesseract language accuracy and locale-specific coverage remain pending.