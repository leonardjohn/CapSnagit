# CapSnagit v0.9.0-preview — development validation
Private repository; this is a preview, not production/hardware certification.

## Verified baseline and corrected historical errors
- Historical checkout errors 51920587630 and 51920938784 corrected in fcab1e0; 51921154269 successful.
- v0.4.0-preview run 51970882395 GCC X11 keysym and delayed checkout mismatch corrected in d79c339da1498418020b4ef1cea09ba36f3331c2a036edb14bfda2831ff0e0af; run 51971466317 attempt 2 passed all platforms after Intel queued cancellation retry.
- v0.5.0-preview 51976178166 (16/16 suites), v0.6.0-preview 51979767098 (20/20 suites) passed all platforms.
- v0.7.0-preview exact commit 1a312c2312218e074f3a4055438c83aff4c50b67587e984c731fefb78e12a4a2, run [51982464111](https://github.com/leonardjohn/CapSnagit/actions/runs/51982464111): all four platforms SUCCESS, 24/24 tests; three native artifacts (Intel 17924684184, Apple Silicon 17924628581, Windows 17925875411), source 17925128076 (72 files); source SHA-256 6b39e8a16286f494271800e96977332333949a1dc7b38c35cc2d374de0c1f6e6. All 72 remote blob hashes verified in local workspace. No unresolved baseline CI errors.

## Verified v0.8.0-preview recording baseline
- Initial run 52053674789 and first corrective run 52054204604 timed out at zero accepted recorder buffers on the three release platforms; Qt 6.8.3 first-buffer negotiation correction at e13db6f58c497cdeb53103ed809f69e024f113eee042b65c1cc1be3d81492e29 (tree 4a3242a2bbf12c9463e37f85af896905d844896f3b7c8f9b805f4ba3658f2ce7). Exact [run 52054752245](https://github.com/leonardjohn/CapSnagit/actions/runs/52054752245): all four SUCCESS, 34 passed / 2 skipped (Linux H.264 unavailable). Each native release platform passed 9/9 including video-only and A/V synthetic encodes. Source artifact 17954185861, Intel 17953952042, ARM 17953617487, Windows 17953887591. Source ZIP SHA-256 2b824313b17b5228a87268ee47578f42d7aaacc502f57744e2417fc9b56f1b33 matches local, all 79 source files verified by tree. Hardware capture and A/V sync unverified.

## v0.9.0-preview candidate
| Check | Evidence before push |
|---|---|
| Exact verified v0.8 tree/CI | PASS |
| Portable core | PASS: 28 core assertions (5,000 differential overlap cases), typed media plan and rejection tests |
| Actual portable media plan integration | PASS: Debian FFmpeg 7.1.6; all seven synthetic operations: trim/remove/join (mixed audio), GIF, still matching red pixels, fixed denoise, slideshow with synthetic narration; verify track/codec/duration and preserve originals and prior output. |
| Qt compile and adapter integration | NOT RUN locally (Qt/CMake unavailable); exact four-platform CI required |
| Native candidate packages | PENDING; 12 suites per platform, Linux recording codec skips distinguished, Linux FFmpeg editor integration required |
| Source | Allowlist and reproducible package required |
| Real device capture, media playback/A/V sync, filter quality, network/resource audit and signing | NOT RUN |

The native adapter tests cover bounded JSON metadata parse, invalid stream conditions, actual seven CLI operations, cancellation and no existing output overwrite. Native media-edit integration may skip only when trusted CLI executables or required encoders unavailable on macOS/Windows; Linux fixture test is required. No FFmpeg CLI binary is bundled.

## Boundaries and limitations
The media editor requires a separately installed, trusted FFmpeg/FFprobe pair. It forces allowlisted file inputs, disables MOV external data references, uses typed commands without shell/filter path interpolation, monitors output size and deadline, maps only selected streams, and restricts same-volume staging directory on POSIX; not a full sandbox or network proof. Device/remote filesystems, hostile executables or mounted/synced folders are outside the trust boundary. Normal cancellation cleans temporary output; crash or OS failure may leave it. Content-level redaction not implied. Approximate timestamp normalization and fixed noise filter require listening/playback; no live narration recorder in slideshow dialog. Recording hardware, system loopback/mixing, Wayland capture, other partially implemented/planned items and distribution signing remain incomplete.

Matrix: 95 requirements, 1 core verified, 5 starter unverified, 68 preview partial, 14 planned, 4 local alternatives, 3 excluded.
