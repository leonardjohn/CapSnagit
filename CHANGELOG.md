# Changelog

## 0.31.0-preview — native Windows and Wayland still-capture providers

- Add Windows still-display capture through Qt Multimedia's FFmpeg/DXGI backend instead of the generic Qt screen grab fallback.
- Add Wayland still capture through the system XDG Desktop Portal ScreenCast flow and PipeWire, using an ephemeral portal-selected source token; the system controls source selection.
- Explicitly disable all-display composition, repeat-region reuse and periodic fixed-display capture for portal-selected Wayland sources; cancel/deny/backend errors fail closed.
- Require Qt Multimedia for still-capture provider support and add capability/contract regression checks. Exact-commit CI, actual Windows capture, and live Wayland portal/PipeWire tests remain pending.

## 0.30.0-preview — bounded periodic capture session

- Add an explicit local periodic/time-lapse capture workflow for one fixed display, with a 2–60 second interval, immediate first frame, Start/Stop controls and frame review before accepting one image.
- Bound sessions to 60 frames, 64 Mi-pixels and 256 MiB retained raster data; hide the application during each still capture and restore it afterward; never write frames automatically.
- Add an offscreen synthetic-backend UI regression test; native interval accuracy, permission revocation and long-duration device acceptance remain pending.

