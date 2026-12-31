---
name: capsnagit-development
description: Implement and verify an incremental CapSnagit milestone across macOS, Windows and Linux while preserving local processing, original UI, and honest feature-parity evidence.
---
# CapSnagit development workflow
1. Establish the exact source revision, clean status and requested milestone. Read repository requirements, architecture, parity matrix and test plan.
2. Identify impacted capability IDs and OS differences. Define acceptance cases and prerequisites; surface unsupported capture permissions explicitly.
3. Implement the smallest complete layer, including user-facing error paths and tests. Capture only with user initiation; no outbound networking or secret logging. Use synthetic test inputs.
4. Run portable core, matrix validation, Qt build/tests when available, and native acceptance where available. Mark unexecuted tests NOT RUN, including reason.
5. Update canonical matrix, render Markdown, changelog and test evidence. Review file list and secret scan before staging. Do not push or publish without authorization.
6. Prepare source release, checksums and verified delivery; report actual artifacts and unresolved gates.


## Capture implementation guardrails
- macOS still-display capture uses the native CoreGraphics backend and stable display identities; validate topology/scale before permission preflight, then recheck Screen Recording permission immediately before reading pixels. Never bypass protected content.
- Periodic/time-lapse still capture must be explicitly started and stopped, bind to one fixed display, take the first frame on Start, constrain intervals to 2–60 seconds, and cap retained sessions to 60 frames / 64 Mi-pixels / 256 MiB. Hide the application during capture, keep frames in memory for review, require explicit user acceptance, and do not write files automatically.
- Test timed capture with a deterministic synthetic backend and offscreen Qt UI; verify immediate/repeated frames, source identity, cancellation, app visibility restoration, interval rejection and resource bounds. Keep device timing, permission-revocation and long-session checks explicitly pending until tested on real hosts.


## Platform still-capture providers
- macOS: use the CoreGraphics adapter with stable display IDs and revalidate topology/scale before checking permission and reading pixels.
- Windows: use Qt Multimedia's FFmpeg/DXGI still-screen provider; do not label this as the separate Windows.Graphics.Capture (WGC) API. Verify the FFmpeg plugin is deployed and keep permission/protected-content failures visible.
- Linux X11: use the Qt screen provider only when the session is actually X11.
- Linux Wayland: use Qt Multimedia FFmpeg with XDG Desktop Portal ScreenCast/PipeWire. The portal owns source selection; use an ephemeral source token, do not persist or infer a monitor identity, and do not silently fall back to XWayland. Disable all-display composition, repeat-region reuse and fixed-display periodic capture for portal-selected sources. Cancellation, denial, missing services and timeouts must preserve the previous workspace.
- Test Wayland portal and PipeWire on real GNOME/KDE sessions; offscreen CI verifies only source/capability contracts, not compositor behavior.


## Selected-window still capture
- Keep still-window capture independent of the optional recording studio. Gate QWindowCapture by the Qt API version (Qt 6.6+), not by CAPSNAGIT_BUILD_RECORDING.
- Require explicit source selection and one bounded frame; cancel, source disappearance, permission failure and timeout must preserve the existing workspace.
- Never fall back to a full-display image when selected-window capture is unsupported. Record the actual provider on each OS; do not claim Windows WGC or macOS ScreenCaptureKit unless runtime evidence confirms it. Do not assume Wayland window capture from monitor ScreenCast support.
- Verify a build with CAPSNAGIT_BUILD_RECORDING=OFF still exposes supported selected-window still capture.


## Live region selection
- Use a transient topmost overlay only for stable-display providers. Hide the overlay before reading pixels; never include its own pixels in the result.
- Convert global logical coordinates to physical frame pixels using the returned frame geometry and actual frame size; account for negative origins, independent X/Y scales and outward rounding. Reject stale topology, invalid scale and out-of-bounds results.
- On Wayland, do not attempt a global overlay or bypass the portal. Use the system-selected source and frozen-frame region selection.


## Standalone camera still guardrails
- Keep the still-camera preview available independently of the optional recording-studio build flag when Qt Multimedia is present.
- Request OS camera permission before starting the selected camera; validate every converted frame against the shared raster-storage limits, accept only a fresh frame after explicit user action, and stop/detach the camera on every exit path.
- Never save a camera frame automatically. Denial, timeout, stale frames, disconnect or cancel must preserve the existing workspace. Test the editor-only build with recording disabled and retain physical permission/indicator/device acceptance as pending until performed.
