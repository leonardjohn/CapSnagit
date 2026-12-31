# Changelog

## 0.32.0-preview — selected-window capture independent of recording

- Decouple the selected-window still-capture workflow from the optional recording studio; builds with CAPSNAGIT_BUILD_RECORDING=OFF retain window capture when Qt 6.6+ QWindowCapture is available.
- Gate the API by Qt version rather than the recording feature flag; preserve explicit source selection, countdown, cancel, timeout, bounded frame checks and no full-display fallback.
- Add a Linux CI editor-only build/test variant with recording disabled to verify still capture and selected-window compile support remain available.
- Native Windows WGC/provider behavior, macOS ScreenCaptureKit/window behavior, Wayland support and live device acceptance remain pending.

## 0.31.0-preview — native Windows and Wayland still-capture providers

- Add Windows still-display capture through Qt Multimedia's FFmpeg/DXGI backend instead of the generic Qt screen grab fallback.
- Add Wayland still capture through the system XDG Desktop Portal ScreenCast flow and PipeWire, using an ephemeral portal-selected source token; the system controls source selection.
- Explicitly disable all-display composition, repeat-region reuse and periodic fixed-display capture for portal-selected Wayland sources; cancel/deny/backend errors fail closed.
- Require Qt Multimedia for still-capture provider support and add capability/contract regression checks. Exact-commit CI, actual Windows capture, and live Wayland portal/PipeWire tests remain pending.

