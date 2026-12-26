# CapSnagit editable project format — schema 1

Introduced in v0.3.0-preview. Independently designed, private local document format, filename extension **.capsnap**. It is not SNAG/SNAGX and does not import proprietary formats. No ZIP dependency, extraction paths, external references, executable macros, user tracking or network access. Not a sanitized sharing format.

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

Exactly two top-level keys: integer `schema` (currently 1), and array `layers` (at most 100 objects). Layers are drawn bottom to top, in working-bitmap physical pixel coordinates. Example:
```json
{"schema":1,"layers":[{"tool":"arrow","x1":12,"y1":15,"x2":100,"y2":80,"width":4,"color":"#fff05443","text":"","visible":true}]}
```

Every layer has exactly nine fields, with valid types and bounded values:
- Tool identifier: arrow, rectangle, ellipse, line, highlight, text, pixelate, solid-cover.
- Integer x1/y1 and x2/y2 must be within the working image. Identical endpoints allowed for text only.
- Integer width 1–128 (specific effects may ignore it); alpha/R/G/B color as eight hex digits prefixed by # (solid-cover always black; highlight uses fixed alpha).
- Text: nonempty for text tool, at most 2048 UTF-16 units; empty for other tools. Rendering uses system font availability; cross-host text rasterization may vary.
- Visible: JSON boolean. Invisible layers are retained but omitted from rendered image.

Original/base PNG payloads represent decoded image pixels, not original file encoding or exact external metadata. PNG encoder/decoder behavior for unusual color profiles and bit depths still needs device testing.

## Safety and workflow

Write via QSaveFile with direct-write fallback disabled, explicit replace authorization, reject symbolic-link destinations. The file is local only and not encrypted. Existing-file detection does not guarantee a cross-process atomic no-clobber handshake. Reader validates structure, lengths, schema and layer fields, decodes and renders staged data before replacing the workspace. No automatic save, project migrations, authentication or cryptographic integrity signatures. Unknown versions fail closed. Session undo/redo is not persisted.

Drawing annotations preserves immutable original and working pixels. Crop/resize/rotate/stitch explicitly bake visible annotations into a derived bitmap; hidden objects are omitted; undo can restore editable layers within the bounded session history. The original remains available via Restore original. Future typed reversible geometric transformations are planned.

A .capsnap file contains sensitive original pixels and hidden layers even when visible covers have been applied. Use only for private editing. Flattened output and the library are separate from the project; hiding a cover exposes pixels in flattened output. Ordinary flattened export is not a certified secure redaction workflow.
