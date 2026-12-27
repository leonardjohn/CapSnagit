# CapSnagit contributor instructions
This is the user's independently designed, local-first screen capture application.
Read README.md, docs/REQUIREMENTS.md, docs/ARCHITECTURE.md, docs/FEATURE-PARITY-MATRIX.md and docs/TEST-PLAN.md before changing a capability. Use .agents/skills/capsnagit-development/SKILL.md for milestone implementation.
- Preserve local-only processing and explicit user consent. Never introduce capture/upload/telemetry or silent permission fallback.
- Maintain platform separation and Linux Wayland restrictions. No Snagit interface/asset replication or proprietary project format reconstruction.
- Prefer isolated, tested modules; do not add dependencies without source/license/platform review.
- Update canonical CSV and re-render Markdown with `python3 tests/validate_project.py --render`. Mark implementation status accurately; do not claim PASS for unexecuted tests.
- Run available tests, note real-device limitations, update CHANGELOG.md and release evidence.
- Never commit secrets, captures, recordings or personal data; use synthetic fixtures. The owner explicitly switched the source repository to public on 2026-12-27 for standard CI runners. Keep visibility, billing and license unchanged without explicit authorization; no unrequested remote actions. Do not commit or upload real user data.
