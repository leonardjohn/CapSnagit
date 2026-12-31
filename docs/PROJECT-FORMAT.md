# CapSnagit editable project format — schemas 1–8

Schema 1 was introduced in v0.3.0-preview, schema 2 in v0.5.0-preview, schema 3 in v0.10.0-preview, schema 4 in v0.27.0-preview, schema 5 in v0.36.0-preview and schema 6 in v0.37.0-preview and schema 7 in v0.38.0-preview and schema 8 in v0.40.0-preview (same binary framing). Independently designed, private local document format, filename extension **.capsnap**. It is not SNAG/SNAGX and does not import proprietary formats. No ZIP dependency, extraction paths, external references, executable macros, user tracking or network access. Not a sanitized sharing format.

## Binary framing

All integers are unsigned big-endian 32-bit values.

| Offset | Length | Meaning |
|---:|---:|---|
| 0 | 8 | Literal ASCII magic `CAPSNAP1` |
| 8 | 4 | UTF-8 JSON manifest byte length (1–1,048,576) |
| 12 | 4 | Original PNG byte length (nonzero) |
| 16 | 4 | Working-base PNG byte length (zero means share original image) |
| 20 | manifest length | Compact JSON |
| following | original length | Original PNG data |
| following | base length | Derived working bitmap PNG, when present |

File length must exactly equal the sum; trailing chunks and unsupported schemas are rejected. File size at most 256 MiB. Dimensions: max 32,768 pixels per axis, 64 Mi pixels combined across separate original/base images (shared original counted once). Image dimensions are checked before decoding and rechecked afterward. Qt image readers also have an allocation cap. Projects with unusually large separate images may be editable in memory but not saveable under these limits. No claim of exhaustive adversarial parser certification.

## Manifest

Exactly two top-level keys: integer `schema` (1, 2, 3, 4, 5, 6, 7 or 8), and array `layers` (at most 100 objects). Layers are drawn bottom to top, in working-bitmap physical pixel coordinates. Example:
```json
{"schema":1,"layers":[{"tool":"arrow","x1":12,"y1":15,"x2":100,"y2":80,"width":4,"color":"#fff05443","text":"","visible":true}]}
```

Schema 1 layers have exactly nine fields, with valid types and bounded values:
- Tool identifier: arrow, rectangle, ellipse, line, highlight, text, pixelate, solid-cover.
- Integer x1/y1 and x2/y2 must be within the working image. Identical endpoints allowed for text only.
- Integer width 1–128 (specific effects may ignore it); alpha/R/G/B color as eight hex digits prefixed by # (solid-cover always black; highlight uses fixed alpha).
- Text: nonempty for text tool, at most 2048 UTF-16 units; empty for other tools. Rendering uses system font availability; cross-host text rasterization may vary.
- Visible: JSON boolean. Invisible layers are retained but omitted from rendered image.

Schema 2 extends the allowed tools with pen, marker, callout, step, spotlight, magnify, blur, filled-rectangle, filled-ellipse, text-patch and filled Polygon (v0.39.0). Every schema 2 layer has ten fields: the existing nine and `points` (an array of objects, each exactly integer `x`, `y`). Pen/marker require 2–512 in-bounds points with at least two distinct points, endpoints matching x1/y1, x2/y2. Polygon requires 3–512 in-bounds points, at least three distinct vertices, nonzero shoelace area and matching first/last endpoint fields; the renderer closes and fills the path using the layer color. Other tools require an empty array. Identical endpoints permitted for looped pen paths and numbered steps. Callouts require nonblank text and distinct position/target; step marker text is a canonical decimal string 1–999, identical endpoints. Text-patch requires a nonempty rectangle and opaque background color, with bounded replacement text or empty removal; text is clipped and contrast color selected automatically. Not secure redaction. Older schema 2 readers reject unknown text-patch and Polygon identifiers. Other field rules and 1 MiB manifest limit remain. Schemas 1–4 preserve their historical field layouts; schema 5–7 add text presentation metadata as described below. Older readers reject unknown schemas. Unknown/mismatched schemas and invalid paths fail closed.

Schema 3 adds **stamp** and exactly one field `stampPng` on every layer (canonical standard base64 or empty string). The stamp has distinct anchors, no stroke points, and text identifier check/cross/warning/star/pointer/cursor-marker (original vector, empty payload; cursor-marker introduced in v0.15, older readers reject the unknown ID) or custom (required bounded PNG). Other tools require empty stampPng. PNG must decode to 1–96 pixels per axis, at most 48 KiB encoded; all payloads together at most 512 KiB. Import normalizes image pixels to a new PNG, not the original path, file bytes or metadata. Resizing or moving the anchors preserves the embedded image. Old readers reject schema 3 and no external references are loaded.

Schema 4 extends schema 3 with tool identifiers `arrow-open`, `arrow-double`, and `line-dashed`. All eleven existing fields retain the same validation. Line styles require distinct in-bounds anchors, empty text, points and stampPng; mixed projects can contain any valid older tools and stamps. The writer chooses schema 4 when a new style is present and no schema 5, 6 or 7 metadata is required; schema 1–3 readers reject the new schema and schema 1–3 manifests cannot declare the new identifiers.

Schema 5 extends schema 4 with exactly one integer field `textAlignment` on every layer (12 fields total). Values are -1 (tool default), 0 (left), 1 (center), or 2 (right); non-default values are valid only for bounded Text boxes and Callout layers; point-text and all other tools require -1. Text annotations may use distinct x1/y1 and x2/y2 to define a bounded word-wrapped text box; identical anchors retain the legacy point-text behavior. Explicit text-box dimensions must be at least two pixels per axis. Callout alignment expands its text box to a bounded width when needed. Older readers reject schema 5; schema 1–4 files continue to load with tool-default alignment. Invalid alignment metadata fails closed.\n\nSchema 6 extends schema 5 with exactly two fields on every layer: `fontFamily` (string, empty for the system default, otherwise trimmed and at most 128 characters with no control characters) and `fontWeight` (integer -1, 0 or 1). Non-default font metadata is valid only for Text and Callout. Weight -1 preserves the legacy bold style, 0 is normal and 1 is bold. Font family is passed to the local Qt font resolver; availability and rasterization can vary by host. Older readers reject schema 6; schema 1–5 files continue to load with the legacy system font and bold weight. Invalid font metadata fails closed.\n\nSchema 7 extends schema 6 with exactly two boolean fields on every layer: `fontItalic` and `fontUnderline` (16 fields total). They default to false and may be true only for Text and Callout. The renderer applies these styles to both glyphs and corresponding hit bounds. Older readers reject schema 7; schema 1–6 files continue to load with italic and underline disabled. Invalid style metadata fails closed.

Writer schema selection uses the highest required presentation schema: schema 8 when any shape has an explicit fill style or secondary fill color; schema 7 when italic or underline is enabled; schema 6 when a font family or explicit weight is set; schema 5 when explicit text alignment is set; otherwise schema 4 for new line styles, schema 3 for stamps, schema 2 for other nonlegacy layers, or schema 1 for legacy-only layers.
Schema 8 extends schema 7 with exactly two fields on every layer: `fillStyle` (integer -1, 0, 1, 2 or 3) and `fillColor2` (string, empty or a valid ARGB hex color; 18 fields total). Fill metadata is valid only for Rectangle, Ellipse, FilledRectangle, FilledEllipse and Polygon. -1 uses the tool default (outline Rectangle/Ellipse are unfilled; filled shapes and Polygon are solid), 0 means no fill, 1 solid, 2 linear gradient from the layer's top-left bounds to bottom-right using the layer color and `fillColor2`, and 3 a dense hatch using the layer color. Gradient style requires a valid secondary color; all other styles require an empty secondary color. Invalid fill metadata fails closed. Polygon point arrays must describe a simple non-self-intersecting path; self-crossing, self-touching and degenerate polygons are rejected while an explicit repeated first vertex is accepted as a closing marker. Older readers reject schema 8; schema 1–7 continue to load with tool-default fills.
Original/base PNG payloads represent decoded image pixels, not original file encoding or exact external metadata. PNG encoder/decoder behavior for unusual color profiles and bit depths still needs device testing.

## Safety and workflow

Write via QSaveFile with direct-write fallback disabled, explicit replace authorization, reject symbolic-link destinations. The file is local only and not encrypted. Existing-file detection does not guarantee a cross-process atomic no-clobber handshake. Reader validates structure, lengths, schema and layer fields, decodes and renders staged data before replacing the workspace. No automatic save, external-reference migration, authentication or cryptographic integrity signatures. Unknown versions fail closed. Session undo/redo is not persisted.

Drawing annotations preserves immutable original and working pixels. Crop/cut-out/frame/resize/rotate/stitch explicitly bake visible annotations into a derived bitmap; hidden objects are omitted; undo can restore editable layers within the bounded session history. The original remains available via Restore original. Future typed reversible geometric transformations are planned.

A .capsnap file contains sensitive original pixels and hidden layers even when visible covers have been applied. Use only for private editing. Flattened output and the library are separate from the project; hiding a cover exposes pixels in flattened output. Ordinary flattened export is not secure redaction. Separate reviewed PNG masks solid-covered pixels before sampling and again last, refuses hidden privacy layers and encodes fresh pixels only. User must review missed content and copies baked into the base; no certification or encryption claimed.


## Standalone guide format (v0.7.0-preview; schema 2 added v0.26)

CapSnagit .capguide is separate from .capsnap. It stores editable page-order metadata and **flattened opaque** images only, not original annotation layers or source paths. A user may explicitly add reviewed redacted current pixels; a normal guide does not certify redaction. Alpha is composited onto white and source metadata is not inherited.

- Eight-byte ASCII magic CAPGUID1; one big-endian unsigned 32-bit manifest length (12-byte header).
- UTF-8 JSON object with exactly schema (integer 1 or 2), title (1–120 single-line characters), layout (0 illustrated / 1 instruction-first for schema 1; 2 compact for schema 2), and steps (1–32). Layout/schema mismatches are rejected. Existing layouts continue writing schema 1; earlier app versions reject schema 2 instead of interpreting it incorrectly.
- Each step contains exactly description (0–1000 characters, up to 21 lines), width, height, pngBytes, markerX and markerY (both -1 when absent, otherwise in-bounds physical pixel).
- The ordered PNG payloads follow the manifest, each with its declared length and dimensions. No paths, external references, archive extraction, trailing bytes, or dynamic content.
- Bounds: 256 KiB manifest, 192 MiB complete file, 32 Mi pixels across all decoded steps, core image-side bounds. Strict lengths and dimensions checked before decode; invalid input does not replace an active guide.
- QSaveFile with direct-write fallback disabled; an existing target requires explicit replacement; files are local plaintext. The preview does not claim race-free multi-process replacement, crash recovery, encryption, or secure deletion.
- PDF is a separate flattened export with title, ordered instructions, optional visual marker and image. The two original layouts use one A4 page per step; compact fits two consecutive steps per page only if both fit, otherwise one step uses the full page; neither source layers nor original files are attached. Excess layout text is refused rather than silently clipped. Viewer and privacy acceptance are still required.
