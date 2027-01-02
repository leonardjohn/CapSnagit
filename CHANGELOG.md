# Changelog

## Post-0.47.0-preview maintenance — 2027-01-02

- P4 verification: synthetic Qt recording tests now decode generated MP4 output through QMediaPlayer on supported native CI hosts; video-only and silent audio/video cases are checked. Linux Qt encoder availability remains environment-dependent and is reported separately.
- P5 correctness: object movement copies selected RGBA pixels exactly, including partially transparent and fully transparent pixels; destination pixels are not SourceOver blended.
- P6 library: malformed MP4 file-type headers are rejected before catalog insertion; the local library has an explicit muted recording preview and displays decoded dimensions/duration when the Qt backend provides them. Synthetic decode checks assert frame dimensions and positive duration. Backup export/verification/restore into a new directory is implemented and has dedicated integrity, cancellation, traversal and tamper tests.
- P7 source safeguards: CI exercises six synthetic secret-signature families and a static guard against selected direct network-client APIs in application source. These checks are bounded source-level safeguards, not a full runtime network monitor or exhaustive security audit.
- Hosted four-platform checks passed for the merged P6 recording-preview and P7 security changes. Native camera/microphone, live recording A/V sync, actual OS permission behavior, cross-host codec playback, signing/notarization and physical-device acceptance remain outstanding.

## 0.47.0-preview — P1.2 / P2 / P3 integration candidate

- Reconcile the bounded periodic/time-lapse capture workflow from P1.2 with the advanced editor stack and P3 guided-scroll, click-triggered guide capture and local sensitive-data review.
- Preserve fixed-display selection, immediate first frame, explicit Start/Stop, 2–60 second interval, 60-frame / 64 Mi-pixel / 256 MiB in-memory bounds, review and explicit frame acceptance; no automatic file writes.
- Four-platform CI passed on the P3 component heads before this combined integration. A fresh exact-commit four-platform run is required for this integrated branch. Native permission, timing, topology and device acceptance remain pending.

- P4 hardening: extract camera still capture into a standalone Qt Multimedia module so it remains available when the optional recording studio is disabled; validate converted raster storage before retention and validate selected recording source identity before screen-permission preflight. Physical camera and permission-revocation acceptance remain pending.

## 0.46.0-preview — expanded local sensitive-data heuristics

- Extend opt-in OCR review candidates to formatted US SSNs with group sanity checks, MOD-97-valid IBANs, common GitHub/AWS/Google/Stripe credential prefixes, JWT-like tokens and PEM private-key headers, alongside existing email/phone/Luhn-card/labeled-secret patterns.
- Keep all candidates unchecked and user-reviewed; no automatic cover, network validation, logging or persistence. Add synthetic positive/negative tests, including invalid SSN groups and IBAN check digits.
- Expand requirements, architecture, feature matrix, sources, security review, test plan and release acceptance. Real Tesseract/language accuracy and false-positive/negative acceptance remain pending.


## 0.45.0-preview — click-triggered guide steps

- Add an explicitly confirmed click-triggered guide session on Windows, macOS and Linux X11. A left click inside the selected display captures one bounded in-memory frame and stores only its mapped position as the step marker.
- Windows uses a temporary low-level mouse hook; macOS uses a listen-only Core Graphics event tap with Input Monitoring consent; X11 polls the left-button state. Wayland/XWayland/offscreen fail closed.
- No keyboard/text/button-up handling, persistent click history or automatic file writes. The visible controller briefly hides during capture; an 800 ms debounce suppresses duplicate/double-click steps. Native permission, focus, timing and privacy acceptance remain pending.

# Changelog


## 0.44.0-preview — confidence-based guided scroll overlap

- Preserve unique exact row/column matching, then use bounded sampled RGBA scoring for sparse pixel changes.
- Require a unique low-error overlap with at least 16 newly revealed rows/columns; verify the full overlap and reject large changes, repeated patterns and ambiguous candidates.
- Support vertical and horizontal guided scrolling; report tolerant joins distinctly and ask users to inspect the seam. Manual tile-grid assembly remains exact-only.
- Add sparse-change, high-error, ambiguous-pattern, full-repeat and exact-versus-tolerant status regressions. Native scroll/Retina acceptance remains pending.

## 0.37.0-preview — precise canvas hit testing

- Select rectangle/ellipse outlines and fills using actual geometry; reject transparent interiors and bounding-box corner false positives.
- Follow concave polygon interiors/edges, line/arrow segments and heads, and freehand paths; include thick marker and arrowhead extents.
- Keep text/callout and rectangular effects on conservative control bounds; add synthetic geometry regressions. Native pointer/Retina/accessibility acceptance remains pending.

## 0.36.0-preview — direct canvas multi-selection

- Add Shift-drag marquee selection and Shift-click membership toggling for visible annotation layers.
- Drag any selected layer to move the selected group with one common snapped/clamped offset and one undo entry.
- Exclude hidden layers, privacy effects and information overlays from group selection; expose the gesture in canvas accessibility descriptions only while Select mode is active.
- Add modifier-aware canvas interaction and accessibility lifecycle regressions; precise geometry hit testing and native acceptance remain open.

## 0.35.0-preview — configurable shape fills

- Add tool-default, no-fill, solid, linear-gradient and hatch fills to rectangles, ellipses and freehand polygons.
- Add a secondary gradient color control and undoable selected-layer fill editing.
- Introduce editable project schema 7 with strict fillStyle/fillColor2 metadata; continue reading schemas 1–6 unchanged.
- Add gradient/hatch rendering, invalid-metadata, undo/redo and project roundtrip regressions. Texture libraries and advanced gradient controls remain open.

## 0.34.0-preview — italic and underline text styles

- Add editable italic and underline styles to text, callout and text-patch annotations.
- Keep rendered glyphs and hit bounds consistent; persist style booleans in editable project schema 6 while retaining schemas 1–5 compatibility.
- Add style validation, rendering, project roundtrip and regression coverage. Cross-host typography and native accessibility acceptance remain pending.

## 0.33.0-preview — freehand polygon shapes

- Add editable outline and filled freehand polygon tools using bounded closed point paths.
- Reject degenerate, duplicate-edge and self-intersecting polygons; preserve paths through layer movement, alignment, rendering, hit testing and .capsnap schema-2 roundtrip.
- Add polygon geometry, fill and project roundtrip tests; update README, architecture, requirements, project format, test plan and feature parity. Custom pattern/gradient fills remain pending.

## 0.33.0-preview — editable text typography and alignment

- Add installed-font family, bold and left/center/right alignment controls to text, callout and text-patch layer properties.
- Render point text using its selected alignment and apply box alignment to callouts/text patches; match text hit bounds to font metrics.
- Extend the private .capsnap manifest to schema 5 with bounded text-style fields, while retaining schema 1–4 read compatibility and legacy default rendering.
- Add schema-5 styled-callout render/save/reopen tests and update project-format, requirements, README, architecture, test plan and parity matrix. Cross-host font fallback and glyph clipping remain acceptance tasks.

## 0.33.0-preview — direct annotation endpoint handles

- Add visible start/end handles for a single selected non-stroke annotation and allow direct endpoint dragging on the canvas.
- Validate edited geometry before commit; preserve one-step undo and existing explicit warnings when moving privacy effects or text patches.
- Hide endpoint handles for multi-layer selections and add an offscreen UI test for exact image-coordinate reporting. Native visual/accessibility acceptance remains pending.

## 0.33.0-preview — geometry-aware annotation hit testing

- Replace bounding-box-only hit selection for line/arrow segments, freehand paths, rectangle/ellipse outlines and filled regions with stroke-aware geometry tests.
- Keep text/callout hit regions conservative and explicit; add regression cases for diagonal-line false positives and transparent shape interiors.
- Preserve topmost visible-layer selection and existing group-operation safety restrictions. Antialias-exact hit masks and live visual acceptance remain pending.

## 0.33.0-preview — direct canvas multi-layer editing

- Add modifier-driven additive/toggle selection of visible annotation layers directly on the editing canvas (Shift, Ctrl or Command-click).
- Drag any selected layer to move the selected group in one bounded undo transaction; use existing anchor-alignment commands on the same group.
- Keep hidden layers, privacy effects and text patches out of group operations; preserve single-layer editing behavior and conservative anchor/glyph hit bounds.
- Add an offscreen UI regression for mouse modifier forwarding and update the capability matrix, README, architecture, requirements and test plan. Exact shape hit masks and live visual acceptance remain pending.

## 0.33.0-preview — live drag-region capture

- Add a live full-display selection overlay for region capture on providers with stable display identities (macOS CoreGraphics, Windows DXGI, Linux X11).
- Convert the global logical selection to physical frame pixels using the actual captured frame size and display geometry, including negative display origins and mixed-DPI scaling; round outward to avoid dropping selected edge pixels.
- Hide and dismiss the overlay before reading screen pixels; retain the frozen-frame selection path for Wayland portal sources where global overlays and stable display identity are unavailable.
- Add synthetic mapping tests for negative origins, mixed DPI, fractional scaling, out-of-display selections and invalid frame sizes. Native overlay focus, coordinate mapping and device acceptance remain pending.

## 0.32.0-preview — selected-window capture independent of recording

- Decouple the selected-window still-capture workflow from the optional recording studio; builds with CAPSNAGIT_BUILD_RECORDING=OFF retain window capture when Qt 6.6+ QWindowCapture is available.
- Gate the API by Qt version rather than the recording feature flag; preserve explicit source selection, countdown, cancel, timeout, bounded frame checks and no full-display fallback.
- Add a Linux CI editor-only build/test variant with recording disabled to verify still capture and selected-window compile support remain available.
- Native Windows WGC/provider behavior, macOS ScreenCaptureKit/window behavior, Wayland support and live device acceptance remain pending.

