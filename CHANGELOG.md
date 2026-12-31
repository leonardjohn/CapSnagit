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

- Preserve the exact unique-overlap path, then use bounded sampled color-difference scoring when minor pixel changes prevent an exact match.
- Require a unique low-error alignment, verify the complete overlap, and refuse repeated/ambiguous patterns or large content changes.
- Support vertical and horizontal guided scroll append; retain manual seam correction and user-controlled scrolling.
- Return exact-versus-tolerant match status to the UI and explicitly warn users to inspect tolerant seams.
- Add sparse-change acceptance, match-status, large-change, full-repeat, ambiguous-content and strict tile-grid rejection regressions. This does not automate scrolling or guarantee dynamic-content reconstruction.

## 0.43.0-preview — precise canvas hit testing

- Use actual line/arrow/polyline distance, ellipse equations, rectangle borders and polygon point-in-path geometry when selecting annotations.
- Distinguish filled shape interiors from unfilled outlines; reject false hits in ellipse and polygon bounding-box corners.
- Expand hit bounds for rendered arrowheads and thick marker strokes; retain approximate text/callout control-box hits.
- Add synthetic hit tests for filled/outline rectangles and ellipses, concave polygons, lines and freehand paths. Native pointer and visual hit-target acceptance remain pending.

## 0.42.0-preview — direct canvas multi-selection

- Add Shift-drag marquee selection and Shift-click membership toggling for visible annotation layers.
- Drag any selected layer to move the selected group with one common snapped/clamped offset and one undo entry.
- Exclude hidden layers, privacy effects and information overlays from group selection; expose the gesture in canvas accessibility descriptions only while Select mode is active.
- Add modifier-aware canvas interaction and accessibility lifecycle regressions; precise geometry hit testing and native acceptance remain open.

## 0.41.0-preview — reject self-intersecting polygons

- Validate polygon edges with bounded integer segment-intersection checks and reject self-crossing or self-touching geometry before rendering or project acceptance.
- Preserve valid concave polygons and explicit closing vertices; keep the existing bounded point-list and schema 2 representation.
- Add nonzero-area bow-tie rejection and explicit-close acceptance regressions.

## 0.40.0-preview — configurable shape fills

- Add tool-default, no-fill, solid, linear-gradient and hatch fill styles to rectangles, ellipses and polygons.
- Add a secondary gradient color control and undoable selected-layer fill editing.
- Introduce editable project schema 8 with strict fillStyle/fillColor2 metadata; continue reading schemas 1–7 unchanged.
- Add gradient/hatch rendering, invalid-metadata, undo/redo and project roundtrip regressions. Texture libraries and advanced gradient controls remain open.

## 0.39.0-preview — filled polygon annotations

- Add a freehand filled-polygon drawing tool using the existing bounded stroke point pipeline.
- Require at least three distinct non-collinear vertices, preserve point coordinates through layer movement and project schema 2, and render a filled interior with the selected color.
- Add polygon validation, interior/exterior pixel rendering and project save/reopen regressions. Pattern and gradient fills remain open.

## 0.38.0-preview — italic and underline typography

- Extend the Text and Callout font picker with italic and underline styles.
- Apply style metadata to rendering and hit bounds; persist changes through the existing undo/redo path.
- Introduce editable project schema 7 with strict per-layer italic/underline booleans; continue reading schemas 1–6 unchanged.
- Add rendering, validation, and schema 7 text/callout project roundtrip regressions. Cross-host font rasterization and advanced typography remain open.

## 0.37.0-preview — font family and weight controls

- Add a font picker for Text and Callout annotations, storing the selected family and normal/bold weight per layer.
- Render and hit-test using the selected font while preserving the legacy system-font bold default when no explicit metadata is set.
- Introduce editable project schema 6 with bounded font-family and weight metadata; continue reading schemas 1–5 unchanged.
- Add rendering and schema 6 project roundtrip regressions. Italic/underline, advanced typography and cross-host font rasterization remain open.

## 0.36.0-preview — editable text alignment

- Add left/center/right alignment controls for bounded text annotations and callouts, including editable text boxes with word wrapping.
- Allow selected text/callout layers to update alignment in one undoable edit; preserve the legacy point-text and default callout rendering when alignment is not explicitly set.
- Introduce editable project schema 5 with strict per-layer alignment validation and backward reading of schemas 1–4; add rendering, hit-testing and save/reopen regressions.
- Font family/style selection and cross-host typography validation remain open.

## 0.35.0-preview — direct callout anchor editing

- Extend the canvas endpoint-handle interaction to selected callouts, exposing independent text-box anchor and leader-target handles.
- Preserve callout text and color while moving either anchor; use the existing atomic undo/redo document update path and clamp coordinates to the image.
- Add capability and hit-target regressions for callout anchors; retain explicit native visual and screen-reader acceptance requirements.

## 0.34.0-preview — direct line and arrow endpoint editing

- Add visible draggable endpoint handles for selected solid/dashed lines and open/filled/double-ended arrows.
- Drag either endpoint independently in image coordinates; preserve annotation style and project schema, clamp to image bounds, and reject zero-length geometry.
- Commit endpoint changes as one document update so normal undo/redo restores the prior geometry; add offscreen Qt interaction tests for both endpoints, cancellation and unchanged normal selection.
- Native visual, high-DPI and accessibility acceptance remain pending.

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

