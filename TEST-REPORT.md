# CapSnagit v0.8.0-preview — development validation
Private repository; this is a preview, not production/hardware certification.

## Verified baseline and corrected historical errors
- Historical checkout errors 51920587630 and 51920938784 corrected in fcab1e0; 51921154269 successful.
- v0.4.0-preview run 51970882395 GCC X11 keysym and delayed checkout mismatch corrected in d79c339da1498418020b4ef1cea09ba36f3331c2a036edb14bfda2831ff0e0af; run 51971466317 attempt 2 passed all platforms after Intel queued cancellation retry.
- v0.5.0-preview 51976178166 (16/16 suites), v0.6.0-preview 51979767098 (20/20 suites) passed all platforms.
- v0.7.0-preview exact commit 1a312c2312218e074f3a4055438c83aff4c50b67587e984c731fefb78e12a4a2, run [51982464111](https://github.com/leonardjohn/CapSnagit/actions/runs/51982464111): all four platforms SUCCESS, 24/24 tests; three native artifacts (Intel 17924684184, Apple Silicon 17924628581, Windows 17925875411), source 17925128076 (72 files); source SHA-256 6b39e8a16286f494271800e96977332333949a1dc7b38c35cc2d374de0c1f6e6. All 72 remote blob hashes verified in local workspace. No unresolved baseline CI errors.

## v0.8.0-preview corrective gate
Initial run 52053674789 at 8daf95dac601eb935e1c6acee918729e5d54589b5359657e4cc56dd8dcd04e56: Apple Silicon compiled, 7 suites passed, synthetic custom-input encoding timed out at zero submitted buffers. The Qt FFmpeg backend can initialize the actual recorder state only after initial input. Corrected both the application and test to submit bounded authorized input after record() without waiting for the asynchronous RecordingState notification, and disable pause during startup. Linux passed its seven executable suites, synthetic MP4 SKIP because H.264/AAC encode format was unavailable. Require a fresh exact-revision four-platform run.

## Candidate v0.8.0-preview
| Check | Evidence before push |
|---|---|
| Exact v0.7 source and CI gate | PASS |
| Portable core, matrix | 28 core assertions (includes 5,000 differential overlap cases), 95 canonical rows; candidate tests run locally |
| Local Qt compilation | NOT RUN; local executor lacks CMake and Qt SDK |
| Native compile, CTest, native package | Pending exact-revision four-platform CI; eight suites per platform, synthetic media encode may SKIP only if format unsupported |
| Source package | 79 tracked-source allowlist; verified locally and CI required |
| Device permission, capture, actual recording and sync | NOT RUN; user real-device acceptance |
| Security/performance, fuzzing, signing | NOT RUN |

Matrix: 95 requirements, 1 core verified, 5 starter unverified, 61 preview partial, 21 planned, 4 local alternatives, 3 excluded.

## New automated coverage (native CI pending)
- Authorized recorder-state transition guard including stop/pause, no frame admission while inactive.
- Fixed compositor resolution, exact region crop and black letterbox, metadata removal, camera inset shape/placement, explicit camera-only switch, pointer ring, manual arrow, invalid input.
- PCM format/level/mute, complete-sample chunking, bounded half-second backpressure, no consume until encoder accepts.
- Pending file IDs/path bounds, recognized media listing, atomic copy and no overwrite; synthetic data only, no device activation.
- Separate custom video/audio input encoder smoke creates a short synthetic red/blue + silent PCM MP4, checks accepted buffer counts and container boxes. A codec-unavailable runner skips, not a live playback test.
- macOS usage descriptions checked in native package workflow. Existing core/image/OCR/guide/hotkey/desktop tests retained.

## Limitations and safety
Runtime source permissions, actual video/audio tracks and A/V synchronization remain unverified. Screen/window/region depends on Qt FFmpeg backend and OS; Wayland screen capture intentionally disabled. Camera-only may be available. No native system loopback discovery or simultaneous audio mixing; select an OS-provided loopback only if present. Whole-camera blur is not background segmentation or secure masking. Configured camera remains active during composition switching; pause stops sources and resume rechecks. Pointer highlight is explicit; no global click hook/animation. Preview-based arrows are local overlays, not system-wide drawing. Pending files can remain after interruption, and MP4 may be corrupt; explicit copy/discard without repair. Disk/time/size guards and lock reduce risks but do not guarantee crash recovery, race-free path safety or secure erasure. No production signature or real-device certification.
