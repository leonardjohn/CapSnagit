# Changelog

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

