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
