# CapSnagit — system architecture (ADR baseline)
Version 0.47.0-preview | Target architecture; desktop image tools and experimental recording have source implementations but native acceptance remains pending.

## 1. Decisions
| ADR | Decision | Rationale / consequences |
|---|---|---|
| 001 | C++17 + Qt 6 Widgets; CMake 3.21+ | Common desktop UI and graphics primitives; native integration without webview overhead. Qt 6.8 with optional recording, Qt 6.5 for editor-only build, 6.8.3 reference CI candidate, pending current OS/SDK compatibility certification. |
| 002 | Local-first, no app network service | Avoid network exposure and data disclosure; no hosted sharing, remote inference, or dependency downloads at runtime. |
| 003 | Native capture adapters per OS | A shared abstraction is insufficient for permissions, screen capture and audio; isolate platform-specific code and test actual behaviors. |
| 004 | Immutable originals + versioned editable graph | Non-destructive operation history; flattened export is separate, with a secure-redaction export pathway. |
| 005 | Local SQLite catalog + filesystem media | Efficient indexing, quotas and backup; relational metadata not duplicated in capture buffers. |
| 006 | Explicit capability negotiation | Disable unsupported features and explain why; no silent downgrade that bypasses privacy or misrepresents output. |
| 007 | Public source, CI and licensing gate | Public preview artifacts are not a third-party license exemption; review Qt, codecs, OCR and other SDK redistribution before release. |
| 009 | Separate optional local FFmpeg CLI for media editing | Pure typed argv planner + guarded Qt QProcess adapter, user approves executable pair; no shell, file-only input, metadata minimized, no binary redistribution. Tool/source trust and host filesystem limits remain. |
| 008 | No dependency on Snagit proprietary formats/assets | Independently developed original UI and file schemas; import standard formats only. |

## 2. System boundaries

![CapSnagit architecture and package pipeline](architecture.svg)

The diagram distinguishes source-implemented and planned modules; native acceptance is still required.
```mermaid
flowchart TD
    U[Desktop user] --> UI[Qt desktop and capture controls]
    UI --> A[Application services / commands]
    A --> C[Capture coordinator]
    C --> M[macOS adapter]
    C --> W[Windows adapter]
    C --> X[Linux X11 adapter]
    C --> P[Linux Wayland portal and PipeWire]
    A --> D[Document and undo engine]
    D --> R[Render and image processing]
    A --> V[Recording and media pipeline]
    V --> VC[Selected display/window/camera]
    V --> VA[Explicit PCM audio input]
    VC --> VF[Bounded composed video frames]
    VA --> VF
    VF --> VP[(Private pending MP4)]
    V --> MP[Typed local media operation planner]
    MP --> CLI[Approved FFmpeg / FFprobe processes]
    CLI --> TMP[(Restricted temporary output)]
    TMP --> E
    A --> O[Offline OCR and image intelligence]
    A --> G[Guide/session composer]
    C --> G
    G --> E
    A --> L[Local catalog]
    L --> S[(SQLite and media files)]
    D --> E[Export and redaction audit]
    V --> E
    E --> F[User-selected local file or clipboard]
```
There are no remote services within this architecture. OS clipboard/sync policies or user-selected synced folders are outside the app's direct control; identify them in UI where practical. Qt/OS components must be audited for actual network use before release.

## 3. Build-time components and ownership
| Component | Responsibility | Dependencies |
|---|---|---|
| Core (implemented shell) | State, dimensions, capability decisions, portable models | Standard C++ only |
| Desktop UI (starter) | User commands, preview, status, file dialogs | Core, Qt Widgets |
| Image document (preview) | Immutable original, derived bitmap, 100 ordered objects, bounded session history, local project I/O, PNG export | Core, Qt Gui |
| Capture service | Typed backend contract, source discovery, permission/capability result, bounded still-frame batches, session lifetime, named presets and opt-in native shortcut dispatch | Core, Qt; platform adapters behind the contract |
| Editing engine (preview) | Ordered annotations, capped stroke paths, callouts/steps/effects, composite renderer, band cut and frame; view transform, approximate visible-layer selection, anchor movement/alignment, original and embedded custom stamps, local named brush styles; bounded local color-mask and approximate component simplification; full reversible geometry command graph planned | Core + Qt image/graphics |
| Scroll/steps engine (preview) | Linear unique overlap matching, exact pixel comparison, guided region and file append down/right, explicit manual tile grid; explicit manual/timed guide steps; dynamic alignment and auto click trigger planned | Core + Qt Gui |
| OCR/intelligence (preview) | Bounded local TSV word boxes/confidence, text review, sensitive suggestions and text patches; segmentation/reconstruction planned | Trusted separately installed Tesseract; advanced engine evaluation |
| Guide (preview) | Count/pixel-bounded visible capture sessions, flattened local steps, title/instructions/marker, three layouts (compact with full-page fallback), CAPGUID1 schemas 1/2 and PDF; no input hooks | Qt Gui/Widgets, QPdfWriter |
| Media engine (preview) | Qt custom video/audio recorder; typed trim/remove/join/GIF/still/noise/slideshow planner, guarded local process, output validation, explicit viewer | Qt Multimedia; optional separately installed FFmpeg/FFprobe CLI, audited before production redistribution |
| Catalog (preview) | Explicit PNG snapshots, title/tags/date and optional reviewed OCR search, favorites, reversible trash, index clearing and schema 2 migration; thumbnails/backup planned | Qt SQL / SQLite and filesystem |
| Export (preview) | Compose, encode fresh pixels; reviewed PNG solid-cover pre-mask and final overlay; bounded local batch image conversion | Renderer/media; platform codec capabilities |

Qt Multimedia is required by default for the experimental recording console. Tesseract is optional, separately installed and invoked only by user action. FFmpeg CLI tools for the separate media editor are optional, explicitly selected and not bundled; CLI integration tests use trusted local installations. Other planned dependencies are not bundled. Choose one validated offline OCR baseline across all three OSs; optional acceleration must match output contracts and confidence semantics.

## 4. Capture backends
| Platform | Native target | Preview behavior |
|---|---|---|
| macOS | ScreenCaptureKit: content picker/filter, display/window stream, screenshot where available; microphone/webcam AVFoundation. Respect Screen Recording, Accessibility and audio/video consent. | Experimental QScreen display/region/composite; CoreGraphics preflight/request, Qt window snapshot where supported. P1.1 adds a native CoreGraphics display still-frame adapter with CGDisplayCreateImage and permission recheck at capture time. P1.6 adds user-authorized Accessibility API object hit-testing (role/subrole/bounds only) and visible CoreGraphics pixel cropping; ScreenCaptureKit streaming/window selection and native device acceptance remain pending. |
| Windows | Windows.Graphics.Capture for monitor/window; system picker/indicator, optional Desktop Duplication fallback only where permitted. WASAPI loopback, Media Foundation/Qt audio-video. | Experimental QScreen display/region/composite, Qt window snapshot where supported; real test pending. |
| X11 | Xlib/XComposite/XRandR or equivalent, valid display server permission; PipeWire/PulseAudio as available. | Experimental Qt xcb display/region/composite, Qt window snapshot where supported. |
| Wayland | XDG Desktop Portal Screenshot and ScreenCast, PipeWire streams. OS/compositor selects source, no arbitrary global coordinates or event capture. | Explicitly disabled, including XWayland session detection; XDG Desktop Portal / PipeWire still-capture and stream integration remains P1 work. |

Capture restrictions implement capability results, not bypasses. Coordinate convention: display-space logical rectangles from OS; captured images use physical pixel size and explicit device scale; conversions occur in adapter and are unit-tested for negative origins and mixed scale. Compositor and permission differences are surfaced to the user. Dynamic display changes invalidate or renegotiate the source without silently switching to another. Protected content may appear black; do not circumvent restrictions.

## 5. Interface contracts (future)
P1 C++ contracts (the still-display request/result boundary, native macOS CoreGraphics adapter, and bounded periodic capture review session are implemented; native permission and stream adapters remain incremental):
- `CaptureBackend::probe() -> CapabilitySet`, with permission/availability/unsupported reasons.
- `CaptureBackend::requestImage(CaptureRequest, CancellationToken) -> Result<CapturedFrame>`.
- `CaptureBackend::startStream(StreamRequest) -> CaptureSession`; typed status events and frame timestamps.
- `CapturedFrame`: pixels, dimensions, region/display identity, scale, monotonic timestamp, optional cursor/metadata.
- `Command`: validate, apply, revert, serialize; no references to UI widgets.
- `DocumentSnapshot`: immutable source reference + transformations + ordered objects + canvas/metadata.
- `ExportRequest`: document snapshot, format, destination, redaction mode, replacement authorization.
- `Result`: success payload or typed failure with safe user-facing text; canceled distinct from denied.

Source enumeration, native permissions and object lifetimes live inside the adapter; no OS-specific handles in persisted documents. Image/video workers use bounded queues and cancellation; UI thread handles widgets only. The preview's synchronous import/export and transient QImage conversion are intentionally temporary for small documents.

## 6. State and data flow
Capture session: Idle → Selecting/Permission → Countdown → Capturing → PreviewReady or Error/Cancelled → Idle. No second active capture. Recording: Idle → Authorizing → Preparing → Recording ↔ Paused → Finalizing → Ready/Idle. No recording until indicator visible; cancellation closes device handles.

Editing preview: Original pixels read-only → derived bitmap + typed ordered annotation objects → renderer composites → preview. State snapshots capture layer mutations and derived bitmap; bounded undo/redo restores them. Full reversible geometry command graph remains planned. Export creates a fresh flattened pixel buffer; secure PNG redaction pre-masks the base with visible solid covers, renders layers, reapplies covers last, refuses hidden privacy layers and other formats. The preview cannot infer uncovered sensitive regions or copies baked into the working image. PNG does not retain editable layers or source text metadata. Redacted originals are never represented as sanitized projects.

## 7. Storage and native document proposal
Use Qt standard application-data locations by default, adjustable by user. Local directory structure:
```
library/
  catalog.sqlite
  media/<uuid>.<ext>
  projects/<uuid>.capsnap
  thumbnails/
  scratch/
  trash/
```
Preview implements explicitly saved PNG, editable .capsnap and approved MP4 copies in media/ and SQLite schema 3 (transactional migration from 1/2). Typed entries, title/tags/timestamp/dimensions/favorite/trash, manual source and collection, sorting and optional reviewed OCR text; selected snapshot thumbnail and explicit saved-project preview rendered in an isolated document (240 × 160 maximum, 64 MiB encoded project limit, no persisted thumbnail). OCR search off by default; clear indexes on request, not secure erasure. One-instance catalog lock, 10 GiB owned-media and 10k count limits, report orphan/missing/pending/unrecognized files. Explicit selected trash purge stages same-volume file, deletes DB row in transaction, then removes staged file; matching interrupted staged files recover on request, unmatched retained. A crash between media write and DB insertion may leave orphan media. Backup/restore pending. Search returns up to 1000 matches. No network sync or automatic cloud integration. Future catalog schema: captures(id, created_utc, kind, mime, width, height, media_path, project_path, source_app, title); tags(id, name); capture_tags(capture_id, tag_id); optional full-text OCR table; migrations track schema version. No raw credentials in metadata.

Implemented independently designed .capsnap schema 1 / schema 2 (advanced tools and bounded stroke paths): fixed magic and length fields, strict JSON metadata plus original and optional derived PNG payloads. No archive extraction paths or external references; bounded metadata, layer count, encoded size and decoded pixel dimensions. Unknown schema rejected without replacing the current workspace. QSaveFile atomic commit; no project catalog/migrations or persistent undo/redo yet. See PROJECT-FORMAT.md.

## 8. Dependencies and build
Qt 6.5+ Core/Gui/Widgets/Sql, C++17 compiler, CMake 3.21+, Python 3.9+ for traceability validation. Native hotkeys use system User32/Carbon frameworks and optional Linux libxcb via pkg-config (required in Linux CI); no extra bundled runtime library is introduced for macOS/Windows. Reference SDK candidate 6.8.3 for reproducible trial across targets. Qt Creator/official Qt SDK, Xcode Command Line Tools (macOS), VS 2022/MSVC (Windows), GCC/Clang + CMake (Linux). Future codec/Qt distribution obligations, license compatibility, signing identity and OS availability must be reviewed prior to release. Pin reviewed dependencies and CI action commits in release workflow; starter workflow uses version tags and is not a supply-chain certification.

## 9. Packaging and testing
Native macOS bundle (.app then DMG, separate Intel and ARM or universal after testing); Windows installer/MSIX or signed EXE with required runtime; Linux AppImage/DEB and portal-compatible environment. Public standard CI deploys preview ZIP packages only after successful compile and CTest. They are not signed/notarized production packages. Build and test gates: portable unit tests, Qt image tests, headless GUI smoke, interactive capture permission and policy tests, actual OS matrix, codec tests, differential performance fixtures, fuzz archive/image parser before mature releases. See TEST-PLAN.md.

## 10. Preview implementation boundary
- Shape annotations (rectangles, ellipses and both polygon variants) support tool-default, no-fill, solid, linear-gradient and hatch fills. The gradient uses the shape bounds and a required secondary color; fill edits use the existing single-step undo history. Schema 7 persists strict fill metadata while schemas 1–6 retain legacy tool defaults. Texture libraries and advanced gradient controls remain future work.
- Shape annotations (rectangles, ellipses and both polygon variants) support tool-default, no-fill, solid, linear-gradient and hatch fills. The gradient uses the shape bounds and a required secondary color; fill edits use the existing single-step undo history. Schema 7 persists strict fill metadata while schemas 1–6 retain legacy tool defaults. Texture libraries and advanced gradient controls remain future work.
- Text, callout and text-patch layers support installed font family, bold, italic, underline and left/center/right alignment. Italic/underline are strict per-layer booleans in .capsnap schema 6; schemas 1–5 load with both disabled. Font files are not embedded or fetched. Rendering and conservative hit bounds use the same font styles; cross-host rasterization and accessibility require native acceptance.
- Shared image document retains an original and working bitmap plus up to 100 editable layers. At most 20 state snapshots per history stack (96 MiB per stack, deduplicated shared base buffers). Raster geometry operations require confirmation to bake or discard layers; undo restores prior snapshot within budget. The editor supports editable freehand outline and filled polygons stored as closed bounded point paths in the existing schema-2 `points` field; zero-area, duplicate-edge and self-intersecting polygons are rejected. The main canvas supports direct visible-layer selection, additive/toggle multi-selection with Shift/Ctrl/Command-click, group dragging and group anchor alignment. A single selected non-stroke layer also exposes direct start/end handles; endpoint changes validate the annotation and use one document-history commit, while privacy/text-patch changes retain explicit warnings. Group selection hides endpoint handles. Group edits use the document's bounded single-commit history; hidden layers, privacy effects and text patches are excluded from group operations. Hit testing uses geometry-aware distance/containment tests for line and arrow segments, freehand polylines, rectangle/ellipse outlines and filled regions; text/callout use conservative glyph/leader bounds with stroke-aware tolerance. Antialias-exact rendered-pixel masks remain future work. A complete non-destructive geometry graph and persistent undo history remain future work.
- QScreen captures a chosen display, selects exact physical-pixel regions from a frozen frame, remembers same-display region for the session, and composes logical-coordinate display frames. Qt window capture snapshots a selected source via a video sink, with timeout and cancellation. Actual device behavior remains unverified.
- Frozen-frame selection can compose 2–16 nonoverlapping exact physical regions; all unselected pixels are zero/transparent, and the resulting raster becomes the new original. Delayed menu capture is a selected-display workflow, not native menu isolation.
- Guide capture sessions explicitly start/stop with a visible controller (may appear in capture), fixed display/geometry/scale/frame size, no external input events, timer guard, bounded count/pixels and no automatic writes. Reviewer places marker after capture. Guide uses fresh opaque flattened pixels and explicit local save/export.
- Exact row/column hashes, linear KMP matching and pixel comparison implement conservative down/right stitching from files and repeated physical regions. Full repeats and ambiguous overlaps fail closed. No simulated scrolling or background key logging.
- Capture preset schema 1 stores up to 16 local named presets, unique F1–F11 shortcut bindings, capture mode, delay, fixed pixel rectangle and output prompt. Global shortcut registrations are session-opt-in, all-or-nothing on conflict, Windows RegisterHotKey, macOS Carbon RegisterEventHotKey and X11 XCB exact key grabs (no generic hooks). Each dispatch requires visible confirmation. Wayland and headless remain disabled.
- Qt Multimedia uses separate selected screen/window and camera capture sessions with latest-frame sinks; QVideoFrameInput composes bounded fixed-size RGB output (crop, camera inset, optional full-camera blur, pointer ring and arrow) to an MP4 H.264 encoder. Explicit camera-only is available where permitted without screen capture. Configured devices stay active while switching composition; pause stops all sources.
- Optional selected QAudioSource PCM input → half-second queue, peak/mute → QAudioBufferInput/AAC. No automatic source fallback; encoder refusal is bounded, audio backlog stops, frame skips counted. No audio mixing, dedicated loopback adapter or guaranteed sync. Qt 6.8 FFmpeg backend required.
- Private pending-recordings UUID MP4, single-session QLockFile, monitored free space and 1h/near-8GiB guard. Finalization retains valid-size pending files; explicit atomic new-path copy/discard, interrupted file review without repair. Real device/permission/sync/failure testing remains pending.
- Tesseract CLI runs locally with a 30-second deadline, no auto model downloads; selected installed language codes, bounded TSV boxes/confidence, explicit review/copy/cover/text patch. Scratch removal checked and stdout capped; no recognized-text logging. Suggestions never auto-apply.
- Native package pipeline performs CTest before deployment. macOS Intel and arm64 packages are separately built; Windows x64 is a portable ZIP. Linux stays compile/test only.

## 11. Risks / decision gates
- Wayland compositor constraints (region, global shortcuts, input events) require alternatives or declared gaps; never promise exact feature support.
- Intel macOS and Qt SDK/OS compatibility must be validated on user device; test both architectures.
- Pixel stitching on dynamic pages and object manipulation are advanced computer vision tasks; confidence-based UI and benchmark corpus required.
- Video/A/V synchronization, codec licenses and GPU acceleration need native test labs.
- Data deletion/redaction guarantees need security validation. Separate reviewed redacted PNG pre-masks solid covers before sampling effects, refuses hidden privacy layers, and reapplies covers last. This is not certified; missed areas and earlier baked duplicates require visual review. Ordinary outputs and projects are not secure-redaction substitutes.
- Brand name was selected by user; public distribution requires naming/trademark review.

### Editor viewport and reusable content (v0.10)
Canvas view zoom and scroll position are presentation-only. Shared bounded display mapping translates pointer coordinates to physical working-bitmap pixels; layer selection uses approximate anchor/geometry bounds, not exact rendered shape masks. Commands clamp all stroke points and anchors, snap to 8 or 16 pixels and align to canvas anchors. Privacy-effect movement requires explicit acknowledgment. Original vector stamps use IDs; user-imported still images normalize to metadata-free PNG (96px, 48 KiB each, 512 KiB total), embedded not linked in schema 3. Quick styles store only name/color/width in bounded local JSON with atomic replacement. Information overlay is user opt-in and uses current time/OS/dimensions or manually provided source label, not inferred capture metadata.

### Local color operations (v0.11)
Explicit user-chosen source region and seed operate on the current displayed pixels. Four-connected RGBA mask (≤4 Mi region pixels, tolerance 0–64) has bounded queue, exact bounds/count and separate highlight review. Removal zeros RGBA or applies an explicitly chosen opaque flat repair. Move clears the original mask then alpha-composites a snapshot of its selected pixels at a validated in-bounds offset; nothing reconstructs covered content. Raster changes require existing layer-bake acknowledgment and retain original and session undo. Approximate simplification quantizes colors, ignores background/transparent/sparse small components, selects up to 40 by area and stable location, reviews candidates, then creates opaque editable background and rectangle layers in one history command. No source upload or AI inference; not secure redaction.

### Local batch files (v0.12)
Explicit list of 1–64 still images and an existing selected output directory; bounded decode, transforms in sequence, fresh image pixels, format encoding (JPEG/BMP alpha composites white). Canonical output directory, safe numbered names, case-folded existing names and duplicate/alias rejection, private same-volume staging, size/format checks and non-replacement publication. Per-item failure reported; stop between files (not during codec execution), already completed outputs retained. No recursive traversal, content upload, automatic overwrite or hostile-filesystem race guarantee.

### Typed local library (v0.13)
Catalog paths are UUID plus kind-derived PNG/CAPSNAP/MP4 suffix, not original file paths. Private editable copies intentionally include original and hidden layers; MP4 copy is local streamed and checks initial file-type header only (not playback); external-viewer handoff is explicit. Storage accounting includes owned orphan and staged files, rejects unrecognized entries on new saves, never automatically deletes. Normal purge is not secure erasure. Lock serializes CapSnagit catalog instances, not external writers. POSIX mode protection, Windows inherited ACLs; no encryption, race certification, backup or restore yet.

### Verified local catalog backup (v0.14)

The catalog instance lock prevents a second app instance mutating the library while backing up. A SQLite snapshot via VACUUM INTO and streamed owned media are staged in a private sibling temporary directory. A bounded schema-1 manifest records exact relative UUID paths, byte sizes and SHA-256 hashes. Verify rejects missing, extra, linked, duplicated or mismatched files, and checks the catalog read-only for SQLite integrity, version and matching media rows. Restore validates and streams into a fresh staged catalog with an empty pending-purge folder, then renames it into a new destination only; no merge, replacement or automatic default change. Existing backups and the active library stay separate. Hashes detect accidental corruption, not an attacker who can replace data and manifest. No encryption, secure erasure, authenticated provenance, network filesystem support or hostile concurrent-writer guarantee. Only open trusted catalog backups.

### Sampled editable cursor marker (v0.15)

An opt-in session flag samples the global pointer position immediately before and after a still-display grab, without event hooks, logs or persisted position history. A pure geometry helper checks stability and display geometry, maps into the actual physical frame or logical desktop union, subtracts the confirmed crop/region union origin, and constrains the marker footprint to the selected rectangle. Desktop gaps and non-selected regions reject the marker; near a selected edge the marker shrinks or is omitted. Its position is independent of the editor becoming visible after the grab. A high-contrast original vector cursor-marker stamp is added as one editable layer, retaining base/original pixels. Existing .capsnap schema 3 includes the marker's explicit ID; older readers may reject the new ID. It is not a native cursor bitmap or a guarantee of pointer state at every instant. No removal of a cursor already in the captured bitmap. Selected windows, guided append and recording do not use this still marker.

### Visible accessible object snapshot (v0.16)

On Windows the editor launches the same executable in a restricted internal object-probe mode only after explicit consent and a visible countdown. The subprocess validates its fresh temporary output directory, uses per-monitor-v2 DPI awareness and COM MTA, samples the physical cursor and the containing monitor, requests one UI Automation element and reads only bounds/offscreen/password flags. No traversal, element names, values, invoke actions, input hooks or logs. It validates half-open physical coordinates and 16 Mi-pixel work cap; requires a single containing monitor and sampled point within the candidate. Native GDI transfers the visible rectangle into a bounded top-down bitmap, rechecks cursor/monitor/bounds/status and writes a fresh PNG; parent imposes startup/finish deadlines, validates output and removes temporary staging, then requires explicit crop/accept before modifying editor. No protected surface bypass or hidden pixel reconstruction; occlusion/blank pixels and sampling races remain possible. Manual region selection remains explicit fallback on non-Windows systems; no automatic fallback on native error. Windows inherits directory ACLs; abrupt process termination can leave staging requiring review. On macOS, the editor requests Accessibility trust only after the user invokes the feature; the system prompt is asynchronous and the user retries after granting permission. A system-wide AX hit-test obtains the element under the pointer, and only its role, subrole, position and size are queried. Secure and unclassified text fields, invalid or oversized bounds, offscreen/cross-display objects and pointer/display changes are refused. The matching CoreGraphics display frame is captured, AX logical bounds are mapped to its actual physical dimensions, and pointer position, AX element identity and geometry are revalidated before cropping. No element names, values, actions or traversal are read. The crop is limited to 16 Mi pixels and requires explicit review before replacing the document. Accessibility permission, Retina scaling, multi-display origins, occlusion and native provider timing remain live acceptance tasks. Manual frozen-frame region selection remains explicit fallback on platforms without native object lookup; native lookup failures never silently switch sources.

### Offline captions and reviewed chapter excerpts (v0.17)

The local media adapter probes explicitly selected audio/video, refuses no/multiple audio tracks and >30-minute media, forces a known demuxer and local-file protocol, disables MOV external data references, maps the only audio stream and prepares 16 kHz mono signed 16-bit PCM WAV with initial timeline alignment and bounded duration. Actual offsets/sync still require playback acceptance. A user-approved whisper-cli executable and model are validated as explicit local paths, no downloading or arbitrary arguments. Private temp workspace, no shell, 20-minute inference deadline, polling cancellation, bounded output/logs and strict SRT parse. Imported SRT is independent of the model. Review is editable text, validates sequential UTF-8 cues, range, non-overlap and count, and exports SRT/WebVTT or user-reviewed chapter excerpts via fresh staged file and rename. WebVTT markup escaped; SRT literal text some players may interpret. Chapters use interval-based extractive text, not a language-model summary. Original input and existing output files remain untouched. Third-party tools are trusted user-selected executables, not sandboxed. No audio/image/text transmission by CapSnagit; OS-mounted/synced sources and external tool behavior remain outside control.

### Keyboard canvas gestures (v0.18)

Canvas focus maintains a clamped image-pixel cursor independent from widget zoom and avoids converting keyboard gestures through screen coordinates. The keyboard and pointer paths share the existing selection/stroke callbacks and downstream validation. An uncommitted anchor or bounded stroke remains transient, and Escape, focus loss or image/tool/zoom changes discard it; key autorepeat cannot submit additional edits. The main scroll area tracks keyboard movement. The focused canvas draws a black/white outline/crosshair with an accessible description of coordinates and anchor state. Actual screen-reader announcements, interaction with OS focus/accessibility settings and high-DPI viewport behavior require live review.

### Bounded raster storage and synthetic resource regression (v0.19)

The shared portable predicate checks dimensions, pixel count, bit depth, minimum row stride and actual row-by-height bytes without overflowing; 256 MiB is the maximum accepted individual raster. QImage ingress, layer compositing/redaction, batch decode, capture crop/composition and project read/write validate actual decoded storage, including high-bit-depth and padded rows. Combined distinct project original/base and multi-display input storage also has a 256 MiB limit. These are accepted-buffer limits, not a guaranteed peak-memory bound: native decoder allocations, temporary conversions, separately retained originals, output buffers, metadata and OS resources may require more. Valid high-depth originals are not converted by this guard; rendering and flattened exports keep their existing format behavior. History usage exposes only counts and estimated bytes per stack, deduplicating shared base cache identity and counting layer payloads; 20 states and 96 MiB per stack remain the limits. No telemetry or actual capture acquisition is added. Native CI records elapsed synthetic regression times for replacements, rendering and undo/redo; device-level resource and latency acceptance remains separate.

### Local output integrity and security regression (v0.20)
New flattened image, project and guide outputs share a staged publication service. The writer operates only on an open QSaveFile inside a new private same-directory staging directory. After full commit, POSIX hard-link creation or Windows non-replacing same-volume move publishes the destination; any late collision fails, no fallback to truncating copy. Explicit approved replacement remains separate and checks the destination again before QSaveFile commit. POSIX owner-only file and staging permissions; Windows inherits host ACLs. Filesystems that cannot support the new-file operation report failure. These safeguards are not a sandbox, durable power-loss transaction, secure erasure or hostile-parent-directory race guarantee. Existing media/catalog workflows retain separate guards. Secure PNG tests inspect pixels, hidden transparent values, metadata chunks and EOF; independent audit remains required. See SECURITY-REVIEW.md.

## Two-axis file assembly (v0.21 preview)
The user chooses 2–4 rows and 2–4 columns and assigns a distinct local file explicitly to each cell. The existing raster decoder limits each input; the grid also rejects cumulative estimated input storage plus three ARGB32 working copies above 256 MiB. Row strips join left-to-right, then complete rows join top-to-bottom, using the existing unique line-hash overlap search and byte-for-byte comparison (minimum 16 pixels). Unequal dimensions along a seam, nonunique or full overlap, mismatch, invalid raster or allocation failure refuse the entire result. The estimate is not a process RSS limit; single-file decoder and existing workspace allocations are separate. The fresh result is reviewed at fit or 100% and committed as a new unsaved workspace only after replacement approval. No scroll injection, coordinate guessing, resampling or network use; dynamic pages and live seam corrections remain unsupported.

## Reusable stamp catalog (v0.22 preview)
Explicit local still-image import normalizes pixels to a fresh bounded PNG with no source path, textual metadata or hidden RGB for fully transparent pixels. The app config catalog stores at most 24 named PNGs (96px per side, 48 KiB each, 512 KiB aggregate) in schema-1 JSON with strict canonical base64, framed pixel PNG checks and no text/EXIF/ICC/trailing payload. Updates use one cooperative lock and SHA-256 revision comparison before the local output helper writes a complete new version, owner-only on POSIX; stale/invalid catalog or unsupported new-file publication refuses safely. The catalog manager reviews thumbnails and stages changes until Save. Placement embeds the selected PNG into existing schema-3 projects, not an external link. Renaming/deleting catalog entries does not change projects or erase backups; the catalog is not encrypted and Windows ACL/hardware acceptance remains pending.

## Multi-layer anchor editing (v0.23 preview)
The layer manager supports explicit extended row selection; single-layer property/reorder/visibility/delete commands remain single-selection only. The group engine validates all unique indices and layer geometry, refuses hidden layers, blur/pixelate/solid covers and text patches, computes a union of anchor and stroke-point bounds, and clamps one requested and optionally snapped offset against the whole group. Group alignment moves each layer to the left/center/right or top/center/bottom of the selected union. The candidate layer vector is processed off-state, rendered once through ImageDocument commit, and recorded as one bounded undo state; failure/no-op preserves state and redo. Rendered glyph and effect bounds can differ from anchors. Direct canvas multi-select, scaling/rotation and live UI acceptance remain pending.

## Manual screenshot seam (v0.24 preview)
A separate manual command joins a local screenshot to the current flat visible raster down/right. Inputs must have equal cross-axis dimensions and bounded storage. The user supplies an overlap less than both axis lengths (zero explicitly joins without overlap) and a cutoff within that overlap. The result copies the current prefix and next suffix exactly, comparing all normalized ARGB32 overlap pixels and reporting differences, without claiming inferred registration. The preflight estimates input plus three normalized working copies against 256 MiB, separate from existing app/decoder memory. Changing settings invalidates the preview; only a newly generated reviewed result may be applied. Existing privacy effects or text patches refuse the operation because replacement could expose covered content; apply redaction after stitching. Layers are explicitly baked with undo within the history limit. No automatic scroll, confidence matcher, color correction or secure export guarantee.

## Literal OCR find (v0.25 preview)
A separate transient Find text tab searches reconstructed individual OCR lines with literal case-sensitive or insensitive substring matching, not executable regex. The 1–256-character query is trimmed; word spans map each match to a padded pixel union and minimum word confidence, including multiword or overlapping occurrences. Inputs stay bounded at 4,096 OCR words, 65,536 characters per line, 8,192 raw occurrences and 128 distinct boxes; budget or malformed inputs refuse rather than silently truncate. The original OCR recognition remains authoritative for word boundaries; phrases crossing lines, OCR mistakes and character-level boxes are not supported. Changes clear stale results and checks. Explicit reviewed checked boxes become a single batch of solid cover annotations storing no searched text. No query history, automatic clipboard, persistence or network use; secure PNG still requires separate visual review.

Editable line styles (v0.27): the tool enum and strict annotation-name parser distinguish open-head, double-ended and dashed variants. Existing geometry, brush controls, layer ordering, group movement and undo remain unchanged; CAPSNAP1 schema 4 uses the existing eleven fields and supports mixed embedded stamps. Schema 5 adds bounded font-family, text-alignment and bold fields to every layer; only text, callout and text-patch layers may customize them. Schemas 1–4 remain readable with legacy text defaults; fonts are neither embedded nor downloaded. New identifiers and schemas are refused by older readers. Visual rendering and live pointer interaction remain acceptance tasks.

Project previews (v0.28): require an explicit active-project choice, verify typed UUID media path, reject linked/missing/oversized or invalid files, reuse the bounded project reader and rendering in an isolated document, paint fresh pixels into a bounded in-memory thumbnail. No extra media file, path/metadata cache, catalog mutation or workspace replacement. Clearing selection discards the preview. No guarantee of secure erasure or sensitive-content detection.


### Periodic capture session (P1.2)
The desktop capture coordinator can run an explicit timed still-capture session against one selected display. The first frame is taken on Start; subsequent frames use a user-selected 2–60 second interval. Start/Stop and per-frame review are visible, the app is hidden during each backend read, and no output file is created until the user accepts a frame and explicitly exports or saves it. The session is bounded to 60 frames, 64 Mi-pixels and 256 MiB retained raster data. This does not provide unattended background capture or an automatic video/time-lapse encoder.


## Native still-capture providers (P1.3)

The shared capture contract dispatches to platform-specific still providers. macOS uses the CoreGraphics adapter with stable display IDs and pre-read topology/permission validation. Windows uses Qt Multimedia's FFmpeg screen-capture backend, which selects its DXGI screen provider; the app validates the selected Qt screen identity, geometry and scale before requesting a frame. This is DXGI Desktop Duplication through Qt, not a claim that CapSnagit has implemented the separate Windows.Graphics.Capture (WGC) API.

Linux X11 retains the Qt screen-grab path. A Wayland session is never treated as X11/XWayland: when the Qt Multimedia FFmpeg PipeWire screen-capture backend is available, capture invokes the system XDG Desktop Portal ScreenCast selection flow. The portal is authoritative for the selected monitor/window; the app uses an ephemeral source token rather than pretending it can enumerate or pin a Wayland display. Therefore all-display composition, repeat-region identity and periodic fixed-display capture are disabled for portal-selected sources. Cancellation, denial, missing PipeWire/portal support and frame timeouts fail without changing the current document. Portal behavior, permissions, source geometry and color conversion require live compositor acceptance.

Wayland portal-selected sources carry an ephemeral token only. They do not expose a persistent display identity, so repeat-region and guided-scroll reuse are rejected before prompting; all-display composition and periodic fixed-display capture are also disabled.


## Selected-window still capture and optional recording (P1.4)

The Qt Multimedia QWindowCapture workflow is a still-capture feature, not a recording dependency. It is compiled when Qt 6.6+ provides the API, independently of CAPSNAGIT_BUILD_RECORDING. The user explicitly selects a capturable window; the capture waits for one bounded frame, and cancel, source disappearance, backend error or timeout leaves the current workspace unchanged. It never silently substitutes a full-display screenshot. Platform behavior depends on the Qt Multimedia FFmpeg/native provider; Windows Graphics Capture and macOS ScreenCaptureKit are used only where the installed Qt backend supports them. Wayland window enumeration/capture is not assumed to work merely because ScreenCast monitor capture is available.


## Live region selection (P1.5)

On providers with stable display identities, Region capture first shows a translucent topmost overlay on the selected display. The user drags a logical-coordinate rectangle while seeing the live desktop. The overlay is dismissed before capture begins; the app waits briefly, captures the same validated display, then maps the global logical rectangle to the actual physical frame dimensions. Mapping uses independent X/Y scales, negative desktop origins, floor on the leading edges and ceil on trailing edges, followed by strict bounds validation. If display topology or scale changes, the backend refuses the capture. Wayland portal-selected sources retain frozen-frame selection because the compositor owns source selection and does not expose a stable monitor identity or permit a general global overlay.


## Direct canvas multi-selection (P2.17)

In Select mode, Shift-drag marquee and Shift-click membership toggling operate in image coordinates. Marquee selection intersects visible annotation hit bounds; hidden layers, privacy effects and information overlays are excluded. Dragging any selected member routes through the existing group translation operation, preserving relative offsets and applying the same shared snap/clamp policy and one undo entry used by layer-manager group movement. Canvas accessibility descriptions announce the modifier gesture only while Select mode is active.


## Precise canvas hit testing (P2.18)

Layer selection first uses bounded image-space hit regions, then checks rendered geometry: rectangle borders/interiors, ellipse equations, concave polygon fill/edges, line and arrow segments/heads, and sampled pen/marker paths. Fill-style metadata affects whether shape interiors are selectable. Marker and arrowhead bounds include their rendered extents. Text and callout glyph/control regions and rectangular effects retain conservative bounds rather than expensive per-pixel masks. This is geometry-aware interaction, not antialias-exact pixel selection; native pointer, Retina and accessibility target acceptance remains pending.


## Confidence-based guided scroll overlap (P3.1)
Guided scrolling keeps the unique exact row/column matcher as the first path. If exact matching fails, a bounded sampled RGBA scorer searches candidate overlaps, requires a distinct low-error optimum and at least 16 newly revealed pixels, then verifies the entire overlap before accepting it. The UI identifies tolerant joins for explicit seam review. Ambiguous/repeating content, high-error overlaps and full-frame repeats are rejected. Manual multi-tile grid assembly remains exact-only; no automated scroll injection or sticky-header correction is implied.


## Click-triggered guide capture boundary (P3.2)
The user selects one display, chooses click mode, confirms a second consent prompt and starts the visible session controller. Windows uses WH_MOUSE_LL and accepts only WM_LBUTTONDOWN; macOS uses a listen-only Core Graphics event tap and requests Input Monitoring access; Linux X11 polls XCB Button1Mask without recording an event stream. A click outside the selected display or on the controller is ignored. A qualifying click schedules one delayed in-memory frame; the listener samples Qt's logical QCursor position so it shares the selected display's coordinate space, then maps that position using the actual captured frame dimensions and saves it as the guide step marker. The listener does not inspect keyboard events, typed text, mouse-up events or button history and stores no click log. Stop, count/pixel limits, source changes, permission loss and listener failures stop the session. Wayland/XWayland/offscreen are unsupported. The controller hides briefly during capture to avoid contaminating the frame. Native timing, Retina, multi-display, permission and privacy acceptance remain pending.


## Expanded sensitive-data heuristics (P3.3)
The OCR review path remains local and opt-in. It proposes unchecked candidates for email, phone-like numbers, Luhn-valid card numbers, formatted US SSNs with invalid-group rejection, MOD-97-valid IBANs, common GitHub/AWS/Google/Stripe credential prefixes, JWT-like three-part tokens, PEM private-key headers and labeled secrets. IBAN check digits are validated locally; no external lookup or network access occurs. Candidate text and bounding boxes exist transiently in the review model and are not automatically saved, covered or logged. Only explicit user-selected matches become an undoable cover batch. False positives, false negatives, OCR misrecognition and locale-specific formats remain limitations; real Tesseract engine/language accuracy and security acceptance are pending.

### Standalone camera still capture (P4)
Camera still capture is a separate Qt Multimedia still-image workflow, not part of the optional recording-studio target. It enumerates a selected camera, requests the OS camera permission, displays a local-only preview, accepts only a fresh frame whose converted raster passes the shared storage bounds, and stops/detaches the device on accept, cancel, timeout or error. The still enters the image workspace only after explicit user acceptance. No file is written automatically.
