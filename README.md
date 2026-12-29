# CapSnagit
**Offline-first cross-platform screen capture project** · Acceptance development preview · v0.31.0-preview

Target: macOS (Intel and Apple Silicon), Windows, Linux (X11 and Wayland). Independent, original desktop application inspired by screen capture workflows, not a copy of Snagit. No external account, no telemetry, no automatic upload. This is a partial development candidate, NOT a complete Snagit replacement or a production release.

## What's included
- C++17 portable core for capture state, bounded image dimensions and platform capability gating.
- Qt 6 desktop: local import/preview, explicit clipboard copy, selected-display, frozen-frame region, repeat region, logical multi-display composite and experimental selected-window capture with cancellable countdown where Qt supports it; native CoreGraphics still-display capture on macOS; Windows still capture through Qt Multimedia FFmpeg/DXGI; Wayland still capture through XDG Desktop Portal ScreenCast/PipeWire with system-controlled source selection; explicit periodic/time-lapse capture on one fixed display (2–60 second interval, Start/Stop, bounded in-memory frame review and explicit frame acceptance); Qt/XCB capture on Linux X11; Wayland portal selection is single-source only and does not offer fixed-display repeat or periodic capture; editable strokes/callouts/steps and other annotation layers, private project save/reopen, raster crop/resize/rotate/cut-out/border/shadow with explicit layer baking, bounded undo/redo/restore, local export PNG/JPEG/BMP/WebP/TIFF where available.
- Separate reviewed solid-cover redacted PNG workflow; masks source before sampling effects and reapplies covers last. User visual review and security acceptance required.
- Guided repeated-region and file-based vertical/horizontal stitch and manually ordered 2–4 by 2–4 screenshot grid assembly with exact unambiguous overlap and review; manual screenshot seam control with explicit overlap, mismatch counts and preview; optional local OCR word geometry/confidence via separately installed trusted Tesseract language data, case-sensitive/insensitive literal phrase find and reviewed cover suggestions; experimental local recording studio using Qt Multimedia custom video and audio inputs.
- Named local capture presets with fixed pixel regions, delay, output prompts and opt-in global shortcuts on macOS, Windows and X11.
- Explicit-save local SQLite schema-3 catalog for flattened image snapshots, private editable projects and approved local MP4 copies. Tags, favorites, manual source/collection, sorting, image thumbnails, reversible trash, selected purge, staged recovery and storage accounting. Optional reviewed OCR index; schema 1/2 migration. Recording playback requires explicit OS viewer; backup/restore pending.
- Native Qt build and real-device validation remain acceptance gates; Wayland screen/window capture and recording intentionally disabled pending portal integration; camera-only workflows remain available if permitted.
- Multiple disjoint frozen-frame regions, delayed transient UI capture, and an editable local guide with ordered flattened steps, three layouts, manual/timed capture sessions, private .capguide files and PDF export.
- Local video editor: trim or remove a time range, join clips, create looping GIFs, still extraction and preview, fixed audio denoising and ordered stills with optional existing narration audio, using a trusted separately installed FFmpeg/FFprobe pair.
- Zoom fit/25–200%, scroll-to-pan, direct single-layer selection/move, multi-layer manager selection, grouped anchor move/alignment and snap, editable original and custom stamps, reusable local stamp catalog with thumbnail review, named local brush styles and explicit current-information text overlay. Custom stamp projects use schema 3; old schemas remain readable.
- Local image operations: explicit connected-color seed and bounded mask preview, background removal, selected-object movement/removal with transparent or solid repair; approximate editable screenshot simplification through reviewed connected-color rectangles. No cloud AI or reconstructed background.
- Reviewed local batch image conversion: up to 64 explicit still files, rotate, proportional long-side limit, grayscale, opaque border, available format/quality conversion and new numbered destinations; per-item errors and stop between files. Existing outputs are refused.
- Requirements, architecture decisions, test plan, feature parity CSV and readable generated Markdown.
- CMake build, test scripts, GitHub Actions CI template and repo-specific development guide.

## Development prerequisites
- C++17 compiler, CMake 3.21+, Python 3.9+ to validate the matrix.
- Qt 6.8+ Core, Gui, Widgets, Sql (QSQLITE driver) and Multimedia development SDK; reference CI trial 6.8.3. Build with -DCAPSNAGIT_BUILD_RECORDING=OFF and Qt 6.5+ if testing only the image editor. Install compatible Qt using its official installer or your platform's supported package manager. Qt platform/version compatibility must be verified on your system.
- macOS: Xcode or Command Line Tools, compatible Intel or ARM Qt SDK and same architecture as compiler. To avoid slow Homebrew builds on Intel, try the official Qt SDK and CMake first.
- Windows: Visual Studio 2022 with Desktop development with C++, compatible MSVC Qt kit, CMake and Developer PowerShell.
- Linux: GNU C++/Clang, CMake, Qt 6 dev headers, GL/XCB libraries as needed. Install libxcb development headers and pkg-config for X11 global shortcuts; CI requires that backend. Ubuntu 24.04 is target Tier 1; X11 and Wayland are distinct test sessions.

## Quick start (all desktops)
First install the tools above and set `CMAKE_PREFIX_PATH` to the Qt kit directory (the directory containing lib/cmake/Qt6); if the toolchain already resolves Qt, omit that option. Do not disable OS capture permissions.
```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DCMAKE_PREFIX_PATH="/absolute/path/to/Qt/kit"
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```
On macOS, launch `open build/CapSnagit.app` (for multi-config generators check build/Release/CapSnagit.app). On Linux single-config, run `./build/CapSnagit`. Windows Visual Studio generator usually produces `build\Release\CapSnagit.exe`. Use the Qt development environment for runtime libraries if required. The native acceptance CI is configured to produce portable ZIP artifacts after successful compilation and CTest. These are not production-signed installers.

**Permission:** on macOS, grant Screen Recording permission only if you intend to test screen capture; OS may require relaunch. On Windows/Linux, capture support varies. On Wayland/XWayland the starter disables capture on purpose. Imported image preview remains available. Experimental screenshot capture can yield incomplete/black frames depending on permissions or protected sources; visually verify before saving.

### Portable core only
With CMake:
```sh
cmake -S . -B build-core -DCAPSNAGIT_BUILD_GUI=OFF -DBUILD_TESTING=ON
cmake --build build-core --config Release
ctest --test-dir build-core -C Release --output-on-failure
python3 tests/validate_project.py
```
Without CMake on macOS and Linux: `bash scripts/test-core.sh`. This invokes the system C++ compiler and Python. It does not verify Qt/UI.

## Capture and library workflow

Use Capture > Region on selected display to select a display and then drag on the frozen frame or enter exact physical-pixel coordinates. Repeat last region is session-only; topology, scale or frame changes require a new selection. All displays requires confirmation and normalizes frames to logical coordinates, including negative origins and transparent gaps. Overlapping/mirrored layouts are rejected. Selected window uses Qt Multimedia (FFmpeg backend) if supported; it selects only the chosen window, never falls back to a full display. Cancel and permission errors preserve the earlier workspace.

Use File > Save flattened snapshot to library to explicitly persist current pixels; Browse local library displays its local path, searches title/tags/UTC date, filters favorites/trash, edits metadata, and opens snapshots. Trash is reversible, not secure deletion. No automatic capture saving, project catalog, thumbnails, backup, purge or storage quota yet. Reviewed OCR text is stored only on explicit save, excluded from search by default, and cleared per entry or globally (including trash). Clearing is not secure erasure. Catalog and media reside under the OS app-local data directory. OS-level sync/backup is outside CapSnagit control.

## Capture presets, global shortcuts and guided scrolling

Choose Capture > Manage capture presets. Add a name, capture mode, delay (0–30s), optional fixed physical-pixel rectangle, and preview/export/library prompt. The file is bounded JSON in the OS app config path. Fixed rectangles ask which display to capture each time and fail on out-of-bounds coordinates, rather than silently moving to a different screen. The repeat-last-region option uses only the current session. Running a preset never automatically writes an image or clipboard; export/library prompts require explicit save.

Assign F1–F11 if desired (one unique key per preset), then explicitly enable global capture shortcuts for this session. On macOS the chord is Command+Shift+F-key; on Windows/X11 it is Ctrl+Shift+F-key. A shortcut opens a confirmation, never silently captures. Conflict or unsupported session disables registration; editing presets and app exit unregisters them. No generic keyboard hooks or input logs. Wayland and offscreen registration are disabled. Physical keyboard/layout and OS permission acceptance remain pending.

Capture a region of a static scrolling page. Then choose Capture > Append next region down/right (guided scroll), scroll the external content during the countdown (minimum 3 seconds), and leave at least 16 exact overlapping rows/columns. Only a unique exact match is appended; ambiguous/full-repeat/dynamic overlap is rejected without modifying your workspace. Keep the chosen region stationary. You can also use Edit > Append overlapping file down/right on local fixtures. Two-axis grid assembly, automated scroll injection, sticky-header correction and seam controls remain planned.

## Editable annotations and local project workflow

Use the Tool selector for arrow, outline/filled rectangle and ellipse, line, pen, marker, highlight, text, callout, numbered step, spotlight, 2× magnify, soft blur, pixelation or solid cover. Draw pen/marker gestures (maximum 512 points per stroke); drag callout from text box position to target; click for numbered step. Width adjusts stroke or effect intensity; color supports alpha except fixed-color effects. Edit > Manage annotation layers changes properties/coordinates, translates entire freehand paths, reorders or hides/deletes objects. Edit > Renumber step markers by layer order is one undoable operation. The original is preserved. Crop, cut rows/columns, border/shadow, rotate, resize and stitch explicitly bake visible layers into a derived bitmap (hidden layers are omitted). Undo may restore separate layers within the history limit. Long callout text or large markers can clip at canvas edges; direct canvas transforms, font and style management remain planned.

Use File > Save editable project as to choose a private .capsnap file; open with File > Open editable project. The file retains original, derived base and ordered objects but not session undo/redo. Schema 1 remains compatible for legacy tools; advanced tools use schema 2 with bounded paths. It is not a sanitized export or encrypted container. Flattened export, clipboard and the capture library never store editable objects. The app warns when a hidden cover/pixelation would be exposed and before project saving. See [project format](docs/PROJECT-FORMAT.md).

**Reviewed solid-redaction PNG:** add opaque Solid cover layers over sensitive content, show or remove any hidden cover/blur/pixelation, then File > Export secure redacted PNG. Review the separate preview, save a local PNG explicitly. The secure renderer masks the source before sampling/drawing effects and reapplies covers last, then encodes a fresh pixel buffer without source text metadata or editable data. It cannot infer missed sensitive areas or duplicates baked into the working bitmap earlier. Review every pixel; blur and pixelation are not secure; the private project/original remain unchanged. This is a preview workflow, not certified security.

## Local OCR and sensitive-data review

Install trusted local Tesseract and language data; CapSnagit never downloads models or sends images/recognized text over the network. Choose Edit > Review text / sensitive data (local OCR), enter installed language codes (e.g. `eng` or `eng+chi_sim`). Local TSV operation is bounded to 30 seconds, 4 MiB output and 4,096 words; cancel/failure leaves the workspace unchanged. Review/edit text and explicitly copy. Select a word to locate it on image; cover it or create a simple editable text patch with replacement text and opaque background color. No arbitrary backdrop reconstruction or font matching.

Sensitive review proposes heuristic emails, Luhn card-like numbers, phone-like numbers and labeled secrets. All start unchecked; inspect pixels/confidence, check only wanted matches, apply solid covers as one undoable action. OCR and patterns can miss or misidentify data. Review every pixel before separate redacted PNG export; soft blur, text patch and ordinary export are not secure redaction.

Only explicit "Save snapshot + reviewed text to library" and separate consent persist reviewed OCR text (65,536 characters maximum). It may contain sensitive content even when the image is covered; not encrypted, search opt-in, clearing not secure deletion. Local OCR scratch PNG removal checked after completion; OS storage policies and executable trust remain the owner's responsibility.

Use the edit-tool selector for solid line, dashed line, filled arrow, open arrow or double-ended arrow. Change the line/arrow family style in Editable annotations > Edit properties while keeping anchors, color and stroke width. New styles use .capsnap schema 4; older projects still open and old-style-only files retain schemas 1–3.

In the local capture library, choose an active editable project and click Preview private project. This is an explicit 240 × 160-or-smaller transient view of visible layers, not a secure-redaction check or an original-pixel export. Previews use a 64 MiB encoded-project limit; larger trusted projects can still be opened. Changing selection clears the preview and no separate file is saved.

## Multiple areas, capture sessions and illustrated guides

Use Capture > Multiple regions on selected display. Add 2–16 disjoint physical-pixel regions from the frozen frame, inspect the composition and accept. Unselected gaps remain transparent, with only selected pixels retained in the new workspace. Overlaps and out-of-bounds areas are refused. Capture > Capture transient menu (delayed display) allows at least five seconds to open a popup; it captures the selected display, not an isolated accessibility object. Crop unwanted pixels afterward; native transient/protected UI support depends on the OS.

Choose Guide > Create or open illustrated guide. Add the current flattened image or a separately reviewed redacted current image, or open local images. Alpha is composited onto white; no original project/layers or source metadata are saved in the guide. Reorder/remove steps, edit instructions, and explicitly place or clear an approximate marker on the image. Two original layouts place the image or instructions first, one A4 page per step. Compact fits up to two consecutive steps on each A4 page and gives a longer step a full page when needed; content that cannot fit is refused. Compact guides use schema 2; existing layouts retain schema 1. Choose Save guide for editable .capguide (title, ordered steps, text, marker, flattened images) or Export PDF. The guide remains separate from the current image workspace. PDF is not a secure-redaction certification; review every pixel and description. See the project-format document.

Manual / timed capture session chooses a fixed display and count. Select manual (explicit Capture step with a three-second delay) or periodic frames (2–60 seconds); explicitly start, then stop and review or discard. The always-visible controller may appear in captured pixels; move it to another display if feasible. Source change, loss of permission, size or count/pixel limit stops capture; no capture after stop, no auto files, no global click or keyboard logging. Session guides are bounded to 32 steps and 32 Mi pixels combined. Offline image import is the Wayland/headless alternative; automatic click-triggered capture and video time-lapse encoding remain pending.

## Local recording studio (experimental)

Choose Recording > Local recording studio. Select a display, physical region, window, or camera-only source. Camera and audio sources are opt-in and device permissions are requested only after Start; the screen, camera and audio device are never silently substituted. Video is composed into fixed 720p/1080p with selected 15/24/30 fps and normal/high quality MP4/H.264; selected PCM audio is encoded as AAC. No audio by default. An OS-exposed loopback/monitor input can be selected if available, but CapSnagit does not install one, provide native system loopback or mix two sources yet. The selected source is fixed; disconnection, geometry change, permission failure, encoder backpressure or low disk space stops the session. Window/region capabilities depend on the backend. Wayland screen sources are unavailable, but camera-only and local import remain usable.

Enable camera inset before starting to use four corner positions, 15–40% width and rectangular/rounded/oval masks. Switch composition between screen+inset, camera-only and screen-only during recording; already authorized devices remain active until pause/stop, as indicated. Optional whole-camera low-resolution blur is not background segmentation or secure masking. Enable display/region pointer highlight explicitly; no click/keyboard logging. Draw arrow on the frozen recording preview to overlay subsequent frames or clear drawings. Move the control window to a different display if possible because it may appear in recorded content. Pause stops sources, resume checks permission/device identity; actual duration, audio synchronization, dropped-frame rates and encoded quality need real-device testing.

The recorder passes bounded newest video frames and a half-second PCM queue to the Qt 6.8 FFmpeg custom-input encoder. It displays sent/skipped/refused counts and recorded audio peak/mute; audio backlog or stalled encoder stops instead of silently losing unbounded data. Storage guards require 128 MiB free, stop near 8 GiB or one hour, and cannot guarantee a clean container after power loss. No network service. Explicit Start may create a private pending MP4 under the app local data directory (pending-recordings); one recording/recovery session per folder uses a lock. Stop and Save MP4 copies atomically to a new path and removes the pending file if possible; discard requires confirmation. Pending recordings allows explicit copy/discard after interruptions; the container may be unplayable, and CapSnagit does not repair it. Deleting files is not secure erasure. Review playback/audio before sharing. Recording > Camera still opens an explicitly authorized preview and accepts one frame into the workspace.

## First manual test
Use a synthetic image, not real credentials. Open image, verify preview, copy to a local editor, export PNG and reopen. Cancel overwrite and verify existing file unchanged. Try invalid file and ensure previous document survives. Capture a non-sensitive primary display only on permitted systems. See [manual verification](docs/TEST-PLAN.md).

## Local video editing and export
Choose **Media > Local video editor**. Install a trusted FFmpeg and matching FFprobe separately using a supported installation source for your OS and architecture; the CLI is not bundled or downloaded by CapSnagit. The dialog suggests executables discovered on PATH, but you must explicitly confirm the resolved absolute paths before any execution. Require libx264, AAC, GIF and PNG encoding and required filters; missing tools or codecs report failure. Local Debian FFmpeg 7.1.6 passed the synthetic planner integration tests; other versions/platforms require compatible-tool acceptance. Private native Qt recording packages remain available independently.

Choose keep range, remove range, join clips, GIF, still frame, fixed noise reduction, or video from ordered stills. Add files and reorder with the buttons; inspect one clip to populate duration. Enter timestamps in seconds and preview a decoded still. MP4 supports 640×360, 720p, 1080p at 15/24/30 fps; mixed-audio joins insert silence for clips without an audio track if audio is selected. GIF length ≤30 seconds, bounded dimensions and fps. Audio filtering is fixed FFT-based denoising, not AI voice isolation. For slideshow choose still duration and optionally a **previously recorded audio-only file** (not live narration in this dialog); shorter narration is padded and longer narration truncated. The source files remain untouched. A successful output can be opened in the OS-associated application only by explicit confirmation.

The editor forces allowlisted demuxers and file-only protocol arguments, disables MOV external data references, uses no shell, accepts at most one video and one audio stream per clip, rejects attached pictures, oversized/unsupported inputs, and writes only to a restricted temporary directory near the output. An output is published to a new nonexisting path only after codec/dimension/duration/track or PNG validation. Cancel, failure and timeout remove normal temporary files; a crash can leave temporary local data. Limits: up to 12 inputs including narration, 4 GiB each / 8 GiB combined, 8192 px and ≤32 Mi pixels, up to an hour of output and <1 GiB media output, 15 s probes and 10 min encode. These are safeguards, not a sandbox, disk quota, secure erasure or secure-redaction system. A trusted tool and host filesystem are prerequisites; mounted or synced folders and associated viewers are outside app control. Timestamp normalization, nonzero stream offsets, audio quality, playback and timing on real recordings require review; subtitles, data streams, additional audio tracks and copied container metadata are not retained. No full nonlinear timeline preview yet.

## Source control and acceptance packages
Repository: https://github.com/leonardjohn/CapSnagit. The owner explicitly switched the repository to public on 2026-12-27 to use standard public CI runners. Existing Apache 2.0 LICENSE is preserved. Source, history, Actions logs and artifacts can now be publicly accessible. Only synthetic fixtures belong in Git/CI; local application data remains private. Clone:
```sh
git clone git@github.com:leonardjohn/CapSnagit.git
cd CapSnagit
git status --short
```
Actions workflow builds Linux x64 (compile/test only), macOS x86_64, macOS arm64 and Windows x64. On successful native build/test/deploy, preview Actions artifacts contain the matching ZIP plus SHA256SUMS.txt. Do not label them accepted before permission, runtime and local user checks. Read [native acceptance instructions](docs/RELEASE-ACCEPTANCE.md). No formal release or installer signing credentials are included. Pin audited third-party CI action commit hashes and review dependency redistribution before production.

## Documentation
- [Requirements](docs/REQUIREMENTS.md)
- [Feature matrix](docs/FEATURE-PARITY-MATRIX.md) / [CSV](docs/FEATURE-PARITY-MATRIX.csv)
- [Architecture & decisions](docs/ARCHITECTURE.md)
- [Test plan](docs/TEST-PLAN.md)
- [Bounded security review](docs/SECURITY-REVIEW.md)
- [Project format](docs/PROJECT-FORMAT.md)
- [Public technical sources](docs/SOURCES.md)
- [Phase 0 validation](TEST-REPORT.md)
- [Changelog](CHANGELOG.md)
- [Distribution policy](LICENSE-NOTICE.md)
- [Repository agent/skill guide](AGENTS.md)

## Limitations and future work
Live desktop selection overlay, native window adapter verification, automatic scrolling and confidence-based dynamic alignment, direct canvas object selection/transforms, reversible geometry graph, additional original stamp shapes, themes, zoom/pan and alignment tools, intelligent object editing, background reconstruction and higher-accuracy sensitive-data detection, native system loopback/mixing, camera background segmentation, click animations, in-dialog recorded narration and full audiovisual editing/playback review, project catalog, library thumbnails/backup/purge, advanced guide templates, automatic click-triggered step capture, native signed installer, Wayland portal capture and production acceptance are not complete. The advanced annotation tools use separate editable parameter objects; rendering is raster, properties are edited numerically in a layer manager, geometry changes explicitly bake layers, and history is bounded and session-only. Text rendering can vary by host font. Local OCR needs trusted Tesseract and selected installed language data; engine accuracy and complex replacement require acceptance; MP4 recording is experimental and depends on the FFmpeg backend, encoder and OS permissions; synthetic encoding checks do not certify real-device audio/video sync. Standard formats only; no proprietary Snagit format import. Full parity requires feature and OS-specific acceptance evidence and user-approved scope exceptions. User-selected project name is provisional pending distribution clearance.

![Architecture diagram](docs/architecture.svg)

### Local catalog backup and restore

From **File → Browse local library**, choose **Export verified local backup**. Select a parent and a new directory name. The backup contains the SQLite snapshot, all catalog-owned media (including trash and hidden project originals), and a SHA-256 manifest. Resolve missing, orphan, staged and unknown files first. This is plaintext, not encryption or authenticated signing. Restore only trusted backups using **File → Restore backup to new library**, then browse the restored copy. The default library remains unchanged and the backup is not modified. Use **Browse alternate local library** to reopen a restored copy; new saves still use the default library. On interruption or failure, no completed destination should be published; inspect staging after a crash. Local-disk and permissions acceptance remains required.

### Editable still-capture pointer marker

In the Capture menu enable **Include editable pointer marker in still captures (this session)**. The default is off on every restart. It uses two samples of the pointer position immediately around the display grab and an original high-contrast marker, not the operating system cursor image. It works with selected displays, logical multi-display compositions, and selected physical regions. If samples differ, the cursor is outside selected content, or too little space remains at the edge, no separate marker is added. Move, hide, recolor or remove the marker through editable Layers or Select/move; undo it or save as .capsnap. Original pixels never change. A backend may already composite a native cursor, which the toggle cannot remove. Separate pointer markers are not applied to selected-window or video capture; disable the toggle before guided scrolling. Device sampling, scaling and permissions still require acceptance.

### Visible object capture

On Windows 10 (1703+) / Windows 11, select **Capture → Visible object capture**, approve the capture and hover over the desired visible control during the countdown without clicking. The app uses Windows accessibility geometry in a separate bounded process and grabs only the visible physical rectangle, not the element's names, values or hidden pixels. Review the frozen result and optionally tighten its crop before replacing the document. Offscreen, password, inaccessible, moved, cross-display, oversized and timed-out targets fail rather than silently switching capture sources. The selected area can contain occluding or protected/blank screen pixels; review is required, and there is no bypass. Other platforms use their existing explicitly selected frozen-display region workflow, not native element lookup; Wayland support remains pending. Windows native UI provider behavior and mixed-DPI acceptance must be tested on real devices.

### Offline captions and chapter summaries

Open **File → Offline captions and chapters**. Import an existing local SRT (no model needed), or choose an audio/video file up to 30 minutes, trusted installed FFmpeg and FFprobe, whisper-cli, and a compatible local model. CapSnagit does not obtain models or tools, and all app-provided arguments are local. The optional external tools run outside the application's control; approve only trusted offline installations. For transcription the app normalizes selected audio to private mono 16 kHz PCM, then requests SRT, with bounded execution, cancellation and output validation. Timing can differ from media playback, especially for offsets and unusual streams: verify it against the source. Review and edit every cue, then export a NEW .srt or .vtt. Chapter suggestions group cue starts by chosen duration and use short transcript excerpts (not AI-written narrative); review/edit and export a new TXT. No content is automatically saved or uploaded by CapSnagit. Model quality, language accuracy, actual real-model inference and performance require local testing; synthetic CI fixtures are not speech recognition.

### Keyboard-accessible canvas editing

Tab to the canvas. Use arrows to position the contrasting crosshair one image pixel at a time (Shift + arrows moves ten); Home/End jump to opposite corners. Enter or Space anchors a gesture; move to the end and press Enter/Space again to apply the current tool. For click tools, press twice without moving. Pen and marker collect the visited pixel points up to their existing limit. Escape cancels an in-progress gesture; leaving the canvas, changing the image, zoom or tool cancels it as well. The main viewport pans to the keyboard position, and the region picker also accepts numeric coordinates. Selection actions reuse the same explicit review/validation as pointer editing. Live OS accessibility tree, screen-reader, focus-order, contrast and high-DPI checks remain pending.

### Image storage safeguards and resource checks

The editor accepts images within 64 Mi pixels, 32,768 pixels per side and 256 MiB of actual decoded row storage. This includes higher bit depths and row padding; too-large images or combined project/display buffers are refused rather than silently converted by the guard. Undo and redo retain estimated history payloads within 20 states and 96 MiB each; old entries can be evicted. The resource test measures synthetic 1080p/4K replacements, a 4K 100-object render and bounded history. CI timings are observations of synthetic operations on hosted machines, not real-display performance certification, process memory limits or recording synchronization guarantees.

### New-file integrity and security checks
Image exports (including reviewed secure PNG), editable project saves and guide/PDF exports stage new files privately in the selected destination directory. A complete payload is published with a non-replacing filesystem operation; if another file appears before publication, no unapproved overwrite occurs. Unsupported filesystems report an error. On POSIX files are owner-only; on Windows verify inherited ACLs. Explicitly approved replacement remains a distinct atomic-save path. Temporary data can persist after abrupt interruption; neither this mechanism nor redaction is an independent security certification or secure erasure guarantee. See the [security review](docs/SECURITY-REVIEW.md), including limits of source signature scanning and the dependency/runtime review.
