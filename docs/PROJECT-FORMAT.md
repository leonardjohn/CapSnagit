# CapSnagit editable project format — schemas 1–7

Schema 1 was introduced in v0.3.0-preview, schema 2 in v0.5.0-preview, schema 3 in v0.10.0-preview, schema 4 in v0.27.0-preview, schema 5 with editable text styling, schema 6 with italic/underline and schema 7 with shape fill metadata (same binary framing). Independently designed, private local document format, filename extension **.capsnap**. It is not SNAG/SNAGX and does not import proprietary formats. No ZIP dependency, extraction paths, external references, executable macros, user tracking or network access. Not a sanitized sharing format.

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

Exactly two top-level keys: integer `schema` (1, 2, 3, 4, 5, 6 or 7), and array `layers` (at most 100 objects). Layers are drawn bottom to top, in working-bitmap physical pixel coordinates. Example:
```json
{"schema":1,"layers":[{"tool":"arrow","x1":12,"y1":15,"x2":100,"y2":80,"width":4,"color":"#fff05443","text":"","visible":true}]}
```

Schema 1 layers have exactly nine fields, with valid types and bounded values:
- Tool identifier: arrow, rectangle, ellipse, line, highlight, text, pixelate, solid-cover.
- Integer x1/y1 and x2/y2 must be within the working image. Identical endpoints allowed for text only.
- Integer width 1–128 (specific effects may ignore it); alpha/R/G/B color as eight hex digits prefixed by # (solid-cover always black; highlight uses fixed alpha).
- Text: nonempty for text tool, at most 2048 UTF-16 units; empty for other tools. Rendering uses system font availability; cross-host text rasterization may vary.
- Visible: JSON boolean. Invisible layers are retained but omitted from rendered image.

Schema 2 extends the allowed tools with pen, marker, callout, step, spotlight, magnify, blur, filled-rectangle, filled-ellipse and text-patch (v0.6.0). Every schema 2 layer has ten fields: the existing nine and `points` (an array of objects, each exactly integer `x`, `y`). Pen/marker require 2–512 in-bounds points with at least two distinct points, endpoints matching x1/y1, x2/y2; other tools require empty array. Identical endpoints permitted for looped pen paths and numbered steps. Callouts require nonblank text and distinct position/target; step marker text is a canonical decimal string 1–999, identical endpoints. Text-patch requires a nonempty rectangle and opaque background color, with bounded replacement text or empty removal; text is clipped and contrast color selected automatically. Not secure redaction. Older schema 2 readers reject unknown text-patch. Other field rules and 1 MiB manifest limit remain. Writer uses schema 1 for legacy-only layers, schema 2 for nonlegacy layers without stamps, schema 3 when a stamp is present, schema 4 when any new line style is present, schema 5 when any text, callout or text-patch layer has non-default font family, weight or alignment, and schema 6 when any such layer uses italic or underline. Schema 7 is used when any shape layer has a non-default fill style or secondary gradient color. Older readers reject new schemas. Unknown/mismatched schemas and invalid paths fail closed.
Polygon and filled-polygon are additional schema-2 tools. Each requires a closed 4–512-point path (first and last point identical), nonzero area, no consecutive duplicate points or self-intersections; x1/y1 and x2/y2 both equal the first point. Outline polygons hit only their stroke; filled polygons also hit their interior. The existing bounded points array is reused without changing the project schema.

Schema 3 adds **stamp** and exactly one field `stampPng` on every layer (canonical standard base64 or empty string). The stamp has distinct anchors, no stroke points, and text identifier check/cross/warning/star/pointer/cursor-marker (original vector, empty payload; cursor-marker introduced in v0.15, older readers reject the unknown ID) or custom (required bounded PNG). Other tools require empty stampPng. PNG must decode to 1–96 pixels per axis, at most 48 KiB encoded; all payloads together at most 512 KiB. Import normalizes image pixels to a new PNG, not the original path, file bytes or metadata. Resizing or moving the anchors preserves the embedded image. Old readers reject schema 3 and no external references are loaded.

Schema 4 extends schema 3 with tool identifiers `arrow-open`, `arrow-double`, and `line-dashed`. All eleven existing fields retain the same validation. Line styles require distinct in-bounds anchors, empty text, points and stampPng; mixed projects can contain any valid older tools and stamps. The writer chooses schema 4 only when a new style is present; schema 1–3 readers reject the new schema and schema 1–3 manifests cannot declare the new identifiers.


Schema 5 adds exactly three fields to every layer: `fontFamily` (string, at most 128 UTF-16 units; empty means the system default), `textAlignment` (integer 0 left, 1 center, 2 right), and `bold` (boolean). Text, callout and text-patch layers may customize them; other tools must retain empty/0/true defaults. Text and callout default to bold, while text-patch retains its legacy normal-weight default when no explicit font family is stored. Font files are never embedded or downloaded. Schema 1–4 text keeps its legacy weight and default family when read. Text point anchors align around the anchor; callout and text-patch text align within their boxes. Cross-host font fallback and glyph metrics can differ.
Schema 6 adds exactly two boolean fields to every layer: `italic` and `underline`. Text, callout and text-patch layers may set either flag; all other tools must keep both false. Schema 1–5 projects load with both flags disabled. The flags affect rendering and the corresponding font-metric hit bounds; no font files are embedded. Cross-host glyph rasterization and accessibility remain acceptance items.
Schema 7 adds exactly two fields to every layer: integer `fillStyle` (-1 tool default, 0 none, 1 solid, 2 linear gradient, 3 hatch) and string `fillColor2` (empty except for linear gradients, where it must be a valid eight-digit ARGB color). Rectangle, ellipse, filled-rectangle, filled-ellipse, polygon and filled-polygon layers may use fill metadata; all other tools must keep -1 and empty defaults. Gradient runs from the primary annotation color at the shape bounds' top-left to `fillColor2` at bottom-right; the primary color remains the outline/hatch color. Schemas 1–6 load with tool defaults. Invalid or inapplicable metadata fails closed.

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
