# CapSnagit v0.47.0-preview — development validation
Public repository (owner changed visibility for standard CI 2026-12-27); this is a preview, not production/hardware certification.

## Verified baseline and corrected historical errors
- Historical checkout errors 51920587630 and 51920938784 corrected in fcab1e0; 51921154269 successful.
- v0.4.0-preview run 51970882395 GCC X11 keysym and delayed checkout mismatch corrected in d79c339da1498418020b4ef1cea09ba36f3331c2a036edb14bfda2831ff0e0af; run 51971466317 attempt 2 passed all platforms after Intel queued cancellation retry.
- v0.5.0-preview 51976178166 (16/16 suites), v0.6.0-preview 51979767098 (20/20 suites) passed all platforms.
- v0.7.0-preview exact commit 1a312c2312218e074f3a4055438c83aff4c50b67587e984c731fefb78e12a4a2, run [51982464111](https://github.com/leonardjohn/CapSnagit/actions/runs/51982464111): all four platforms SUCCESS, 24/24 tests; three native artifacts (Intel 17924684184, Apple Silicon 17924628581, Windows 17925875411), source 17925128076 (72 files); source SHA-256 6b39e8a16286f494271800e96977332333949a1dc7b38c35cc2d374de0c1f6e6. All 72 remote blob hashes verified in local workspace. No unresolved baseline CI errors.

## Verified v0.8.0-preview recording baseline
- Initial run 52053674789 and first corrective run 52054204604 timed out at zero accepted recorder buffers on the three release platforms; Qt 6.8.3 first-buffer negotiation correction at e13db6f58c497cdeb53103ed809f69e024f113eee042b65c1cc1be3d81492e29 (tree 4a3242a2bbf12c9463e37f85af896905d844896f3b7c8f9b805f4ba3658f2ce7). Exact [run 52054752245](https://github.com/leonardjohn/CapSnagit/actions/runs/52054752245): all four SUCCESS, 34 passed / 2 skipped (Linux H.264 unavailable). Each native release platform passed 9/9 including video-only and A/V synthetic encodes. Source artifact 17954185861, Intel 17953952042, ARM 17953617487, Windows 17953887591. Source ZIP SHA-256 2b824313b17b5228a87268ee47578f42d7aaacc502f57744e2417fc9b56f1b33 matches local, all 79 source files verified by tree. Hardware capture and A/V sync unverified.

## Verified v0.9.0-preview baseline
Exact commit 02ed0d09c6ac632d11e6d4e9e788f6ae9c0be3ab10903fffda95fd1b5f8e31a5, tree 175620e65641b5ec40e25e88f02686f9f498cda878041ada12cfb09b63dd471f, [run 52076369789](https://github.com/leonardjohn/CapSnagit/actions/runs/52076369789). Four jobs SUCCESS; 43 suites passed, 5 separately skipped (Linux two Qt H.264 codec tests; three native media CLI tests missing tools). Linux actual seven-operation Qt adapter integration passed. Artifacts Intel 17963355323, ARM 17962409218, Windows 17962488131, source 17961559951 (88 files); source SHA-256 ae1d5d06bf48e1f24c43a81284e7abbec4881b2b1ab3630172d2c6acfcfe4060 matches local. Live playback/device acceptance remains unverified.

### v0.9 pre-push evidence (historical)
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

## Verified v0.10.0-preview baseline
Exact commit 88cd485bdc51e5f29e4d131812b789f013d887329ad3079b0f21b5c02a3bd362, tree 0adff58f5065b05696bc18713961274f6a3477f52dbaaa6d2d47fb6fa53cf023, [run 52078265311](https://github.com/leonardjohn/CapSnagit/actions/runs/52078265311). Four jobs SUCCESS; 47 suites passed, five explicit skips (2 Linux Qt encoder unavailable, 3 native external CLI tools unavailable). Editor suite passed all four platforms; Linux actual media adapter passed. Artifacts Intel 17963369188, ARM 17963039513, Windows 17963092643, source 17962813601 (91 files, SHA-256 c1e8cd7e76b2f940fd7dde21e77f615df861fcd0d9d29388cee1e162e076289d matches local). Actual device/gesture acceptance unverified.

### v0.10 pre-push evidence (historical)
- Portable core and typed media planner PASS locally; 95 matrix IDs checked.
- New editor suite: zoom mapping/fit/clamping, visible selection, anchor/stroke translation and snapping, vector and normalized raster stamp rendering, alpha and metadata stripping, schema 3 project roundtrip/rejection, local style settings persistence and malformed input. Native compilation/tests PENDING via CI; Qt/CMake unavailable locally.
- Live viewport scrolling, DPI, gesture selection, stamp/overlay editing and settings UI acceptance NOT RUN. Selection uses approximate bounds, alignment uses control points rather than exact glyph bounds. Custom raster stamps normalized, not vector conversion; no custom asset catalog or full theme system. Overlay is explicit current information, not original capture metadata.
- Source package and exact remote tree to be verified; three native target packages plus Linux compile/test gate required.

## Verified v0.11.0-preview baseline
Exact commit c6297b27397b62b53161a97531667c651652e67fcdfe3edf8a7008e9d39df778, tree cbb996fbd453f477da10c799188bcd2a8cca666743a549274f0833532b0a3219, [run 52079661958](https://github.com/leonardjohn/CapSnagit/actions/runs/52079661958). Four jobs SUCCESS; 51 suites passed, five explicit skips (2 Linux Qt encoder unavailable, 3 native external CLI tools unavailable). Local image suite passed all platforms; actual Linux media adapter passed. Artifacts Intel 17964685264, ARM 17964615062, Windows 17963794294, source 17963669756 (96 files; source SHA-256 ebf9953de8f4a6df943ea966c6080617e3fef8225f1284d1208a7b68e3c5c7c9 matches local). Real-device and UI visual acceptance unverified.

### v0.11 pre-push evidence (historical)
- Portable core and media planner PASS locally; matrix validation required.
- New local image operations suite: bounded exact/tolerant RGBA masks, region and alpha, disconnected selections, source preservation, zeroed transparent pixels, overlap-safe movement and opaque flat repair, invalid masks/offsets, deterministic component filtering/order, editable layers and undo. Native compilation/tests PENDING via CI; Qt/CMake unavailable locally.
- Live mask/region selection, candidate visual accuracy, responsiveness and resource use NOT RUN. No semantic segmentation, reconstructed background or automatic redaction. Raster edits explicitly bake visible layers; original/undo preserved within document limits.
- Source package and exact remote tree verification required; three native target packages plus Linux compile/test gate required.

## Verified v0.12.0-preview baseline
Exact commit e825d5be987d2c2549ffa0567bc69c3c900b8aaa8fea1e75634cb754a5f4bd15, tree 1469c6a013931d3a9d6ffef1cd9af78562b65d5df64eff04185824f22efe97cb, [run 52081010478](https://github.com/leonardjohn/CapSnagit/actions/runs/52081010478). Four jobs SUCCESS; 55 suites passed, five explicit skips (2 Linux Qt H.264 unavailable, 3 native external CLI tools unavailable). Batch suite passed all platforms; actual Linux media adapter passed. Artifacts Intel 17964676790, ARM 17964337065, Windows 17964956565, source 17964501797 (101 files; SHA-256 62f955fe13b15bef079a8938cedd2ace38e67e055c9b1bb1233eb18e5c338c8c matches local). Real hardware, UI and non-PNG batch codec acceptance unverified.

### v0.12 pre-push evidence (historical)
- Portable core/planner PASS locally; matrix rendering and exact source allowlist validation required.
- Batch regression suite: exact rotation, alpha/grayscale/border, no upscale, actual PNG encode/decode with fresh metadata, duplicate/corrupt/missing/symlink input, invalid path and output alias/case collision rejection, original bytes and staging cleanup. Native compile/tests PENDING via CI; Qt/CMake unavailable locally.
- Live UI cancellation, large-volume performance, non-PNG codec acceptance, filesystem race/interrupt tests NOT RUN. Batch is local and explicit, per-file not atomic across the batch, cancels between files and does not claim secure erasure or hostile filesystem protection.
- Exact remote tree, source ZIP hash and three native packages required before next milestone.

## v0.13.0-preview candidate
- Portable core/planner PASS locally; matrix and source package verification required.
- New catalog suite: one-instance lock, v2 migration (v1 already tested), original/project roundtrip, explicit streamed recording byte copy and cancellation, header-only fixture, collection/source search, sort and thumbnail, quota accounting, selected purge and staged recovery, orphan/unrecognized reporting and traversal rejection. Native build/test PENDING via CI; Qt/CMake unavailable locally.
- Live actual MP4 playback, large-volume copy and cap boundary, disk-full/abrupt termination, ACL auditing and UI acceptance NOT RUN. No backup/restore, secure deletion, encryption or hostile-filesystem race guarantee. External player behavior is outside CapSnagit.
- Exact remote tree, source archive and three native packages required before next milestone.

Matrix: 95 requirements, 1 core verified, 5 starter unverified, 76 preview partial, 6 planned, 4 local alternatives, 3 excluded.

## Verified v0.13.0-preview baseline
Exact commit 32b41ee5526c561ed051f916cdb7d28165631a453f8bc22a48f4da73c4f0ec0b, tree dc376ccc8cee672100d29b4b7b1c42d799f6c52390bf300e7e23b7fc6c832ddd, [run 52087077804](https://github.com/leonardjohn/CapSnagit/actions/runs/52087077804). Four jobs SUCCESS; 59 suites passed, five explicit skips (2 Linux Qt H.264 unavailable, 3 native external CLI tools unavailable). Catalog storage suite passed every platform; real Linux adapter passed. Intel 17966674100, ARM 17967470741, Windows 17967675073, source 17966009674 (102 files; source SHA-256 b2e4397ca0c4127a20f9062d4b09846949703a3a78aea451e9a6fa5a413efa3b matches local). Hardware and UI acceptance unverified.

## v0.14.0-preview candidate
- Portable core/planner and matrix validation required before push; native backup suite requires CI (no Qt developer environment locally).
- Backup suite: exact typed media, reviewed OCR and metadata, editable original and trash, canceled export/restore, existing target, traversal, tampering, unexpected file, POSIX link and orphan refusal; no source replacement.
- Real-device UI, disk-full/crash, ACL, large-volume latency and cross-host interchange remain untested. Plaintext and unauthenticated backups; restore only trusted sources. No hostile concurrent-file writer guarantee.
- Exact source tree and archive hash, four native CI jobs, three packages required before next milestone.

## Verified v0.14.0-preview baseline
Exact commit 7456d1c8f5e01a351a9f484e39c82252f9fdd5e2969fc44fa5695e01f08e0058, tree 7cfa5751ea3d59eab01c0f7d33e8b290c656e65d1994d724f81fa948b659a930, [run 52088949365](https://github.com/leonardjohn/CapSnagit/actions/runs/52088949365). Four jobs SUCCESS; 63 suites passed, five explicit skips (2 Linux Qt H.264 encoder unavailable, 3 native external CLI tools unavailable). Backup suite passed all four; actual Linux FFmpeg adapter passed. Artifacts Intel 17967459696, ARM 17967761743, Windows 17967669050, source 17968350676 (104 files; SHA-256 187a08304b2bbdc160b7637463e0ff10b859f41cd108f0c7393d68512fa1917b matches local). Hardware, UI, crash, ACL and large-volume backup acceptance pending.

## v0.15.0-preview candidate
- Portable core/planner, matrix and source package validation required. Dedicated cursor overlay tests: physical scale and negative origin, logical union and gap, crop/region bounds, movement, overlap, edge shrink, editing, hide/delete, undo, original preservation and project reload. Native tests PENDING.
- Actual pointer sampling, native cursor inclusion, compositor/driver behavior and interactive visual acceptance pending. Toggle does not alter native cursor compositing or sample when disabled; only display stills support the separate marker.
- Matrix: CAP-13 now preview partial; ED-01/EXP-01 updated from outdated starter status based on prior native image/PNG regression tests, not user hardware verification.

## Verified v0.15.0-preview baseline
Exact commit 67d26a7e17cd34dfb990299375467f4d1217ad5e9ad5f58f5017f19682ecd48e, tree fa1a37d92b444e2e2bf60750f37c0b5e987fec7b836cef2b2d9027df63bcafd8, [run 52090365792](https://github.com/leonardjohn/CapSnagit/actions/runs/52090365792). Four jobs SUCCESS; 67 suites passed, five explicit skips (2 Linux Qt H.264 encoder unavailable, 3 native external CLI tools unavailable). Cursor marker suite passed every target; actual Linux FFmpeg adapter passed. Artifacts Intel 17967804015, ARM 17968855464, Windows 17968288951, source 17968581786 (107 files; source SHA-256 fe88688436ab5fc58c949832f3278d6cbb382ecebac97b7b6ff1fecda3910949 matches local). Real cursor sampling/backend/device acceptance unverified.

## v0.16.0-preview candidate
- Portable core/planner, matrix, source verification required. Object geometry suite uses synthetic half-open rects, negative origins, edges, limits, invalid/password/offscreen and spanning monitor. Windows child invalid-request exact exit check verifies no capture for missing or wrong staging directory.
- Windows actual UI Automation provider and GDI behavior, mixed DPI, occlusion, protected surfaces, slow-provider timeout, permission and live preview acceptance remain untested. No other-platform native object query or secure redaction claim. Native compilation/test gate pending.

## v0.16.1 corrective candidate
Run 52091774954 for commit 21b07e559881f001e522427ab7cb34c949da8d5c9abf18b2ec54f772daf3bd8b failed on Windows during native UIAutomationCore.h compilation (C2146/C2371 declaration errors). Apple Silicon geometry suite passed. Correction includes native Windows COM headers before Qt and removes lean-header mode from that translation unit. v0.16.0 is not an accepted baseline; v0.16.1 must pass every native gate before further capability changes. Native object provider behavior remains hardware acceptance only.

## Verified v0.16.1-preview corrective baseline
Exact commit 768c08f8ea6a45607fac0daab44a089e0b79c74494ab7930320c410457bd9eb6, tree 0278ebb8259da66364c36ff53d096181271cc2bfa7cc8f78ea6c4ae2b0194740, [run 52092504415](https://github.com/leonardjohn/CapSnagit/actions/runs/52092504415). Four jobs SUCCESS; 72 suites passed, five explicit skips (2 Linux Qt H.264 encoder unavailable, 3 native external CLI tools unavailable). Windows SDK header conflict resolved; native adapter compiled and exact noncapture helper exit test passed. Object geometry suite passed all four; real Linux FFmpeg adapter passed. Artifacts Intel 17969512101, ARM 17969262953, Windows 17969870432, source 17969107498 (112 files; SHA-256 d27bc607540e9f011c8f6db2b406689d932ba114835dd622dfab29ac8749eb6d matches local). Live object lookup/real provider, GDI screen behavior and hardware acceptance not run.

## v0.17.0-preview candidate
- New core caption audio plan and synthetic stand-in compilation PASS locally. Actual local FFmpeg synthetic 2s input produced 2.000s PCM signed 16-bit 16000 Hz mono WAV. Dedicated native caption suite and Linux actual integration with stand-in pending; no real model inference locally or in CI.
- SRT UTF-8/ordered timestamps/size, import and edit review, VTT escapes, chapter excerpts, collision, cancellation and separate WAV preparation. Real model compatibility/latency/accuracy and unusual media offsets, native UI and device acceptance remain unverified.

## Verified v0.17.0-preview baseline
Exact commit 3d142a7aecedd84a67fe423691a63b02985a81040ec1e7aa5992b0b488a3a5e7, tree c9c3292d3aadc7c517f546b329639ea22363e09fa4272c77c62f63b17ef26ec2, [run 52095019404](https://github.com/leonardjohn/CapSnagit/actions/runs/52095019404) attempt 5. Previous four attempts blocked by exhausted private compute allowance; after owner changed repository to public, standard hosted jobs completed without billing changes. Four jobs SUCCESS: Windows 20 pass/1 skip, Linux 18 pass/2 skips, macOS Intel and ARM 19 pass/1 skip each; total 76 passed, five explicit skips (two Linux H.264 encoder unavailable, three optional native CLI integration unavailable). Caption suite passed all four; Linux actual FFmpeg + synthetic transcription stand-in passed. Artifacts Intel 17984131236, ARM 17982908967, Windows 17982549299, source 17982429597 (118 files); source SHA-256 5f8e2d4d0784473ed657923ba006dc9507eaccfbf9d7c4c0f805a8f27dda755c matches local. Real speech recognition and hardware acceptance not run.

## v0.18.0-preview candidate
- New keyboard-only image-pixel cursor, bounded pen/marker paths and explicit selection callback, Escape and focus/tool/image/zoom reset. Actual event-driven offscreen test target across four runners.
- Local Qt/CMake unavailable. Portable core (28 checks including 5,000 differential cases), media planner and 95-ID matrix PASS; source validation required before push; native compilation/tests and packages pending CI.
- Live keyboard focus order, screen reader, contrast, mixed-DPI display, region/dialog and all per-tool workflows remain unverified. Source/preview artifacts are public; no production licensing/signing or full-history audit claim.

## Verified v0.18.0-preview baseline
Exact commit 17b0cc715570640366b4ea7fd1d549728e24ae26ca595d40abd56f14e175e538, tree 1d1c9738124ea768543e726d6040ced7ccc3b03978a68e7c7def4e41f9624ded, [run 52130340308](https://github.com/leonardjohn/CapSnagit/actions/runs/52130340308) attempt 2 SUCCESS. First Intel job cancelled before steps and log unavailable; retried only failed jobs once; all four succeeded without another retry or billing change. Windows 21 pass/1 skip, Linux 19 pass/2 skips, macOS Intel/ARM each 20 pass/1 skip; total 80 passed, 5 explicit skips (two Linux H.264 encoding suites and three native optional external media CLI integrations). Keyboard suite passed all four. Artifacts Intel 17986362950, ARM 17985245243, Windows 17985160079, source 17985020369; exact 119-file source SHA-256 c847e865ff5e013a2a62420a71ccc077f3350539f97574acb074fc7694803c36 matches local and Linux job. Real keyboard/screen reader, mixed DPI, device and end-to-end acceptance pending.

## v0.19.0-preview candidate
- Local portable checks: 36 checks (including 5,000 differential overlap cases), media planner and matrix validation PASS. Qt/CMake not installed in local workspace; native resource suite and native packaging pending CI.
- Bounds actual raster bytes with depth, stride and byte-count checks, 256 MiB max individual and combined original/base or display inputs. History usage estimates and count/byte trimming; no process-RSS claim. Existing decoder allocation caps still apply, temporary allocations can exceed accepted-buffer limits.
- Native suite allocates actual synthetic image buffers, runs 100 1080p and 30 4K replacements, 100 shape objects on 4K, count/byte-limited history and invalid input/state preservation. CI logs four elapsed observations. No throughput or latency hardware certification, capture permissions, actual long-recording, disk-full or RSS measurement.

## Verified v0.19.0-preview baseline
Exact commit ecc32e91c3a485074cd49b6e95b20e21f60f0760a078fc2d8900e51e200db07f, tree fe0ad95034b83abb1b32af611cc324b0c58a5ec638fc51b72912b6001c6aadfa, [run 52136127369](https://github.com/leonardjohn/CapSnagit/actions/runs/52136127369) SUCCESS. Windows 22 pass/1 skip, Linux 20 pass/2 skips, macOS Intel and ARM each 21 pass/1 skip; 84 passed, 5 explicit skips, zero failures. Resource suite passed all targets. Artifacts Intel 17987476804, ARM 17986616760, Windows 17985909326, source 17987415268; exact 121-file source SHA-256 f2d41258b6e1f595288f7bc6ae2782c347aaf7354240387530902f52b7f79785 matches local and Linux job.

Observed elapsed synthetic operation totals (milliseconds, not live hardware performance thresholds):
| Target | 100×1080p replacements | 30×4K replacements | 4K 100-object commit | 7 raster edits + history |
|---|---:|---:|---:|---:|
| Windows x64 | 133 | 170 | 5 | 39 |
| Linux x64 | 45 | 136 | 3 | 58 |
| macOS ARM | 107 | 137 | 3 | 30 |
| macOS Intel | 54 | 175 | 6 | 106 |

## v0.20.0-preview candidate
- Portable core 36 checks, media planner, 95-ID traceability and isolated staged/history signature detector fixture PASS locally. Local mirror reachable history scanned before push (384 unique blobs / 4,378,098 bytes, zero matches for six signatures); index scan also required. Full remote HEAD ancestry Linux CI pending. No entropy or all-ref audit claim.
- Native security suite for new-file publication/collision, explicit replacement and failed writes, normal staging cleanup, POSIX modes and links, PNG pixels/metadata/trailing bytes and private original preservation pending native CI. Windows ACL acceptance and runtime/dependency network audit not run. No guarantee of power-loss durability, all-filesystem support, hostile-directory race resistance or secure erasure.
- Native Qt/CMake unavailable in local workspace; new CTest target and all four artifact gates required before next feature.

## v0.20.0-preview exact gate — PASS
- Commit: `6ffed7620a1e5cda9ea703264f6aa63a2787336d575317559d0cea2e552c3e45`; tree: `161ef40526590644207f1ca0feedacae4b02fbf8582faf8d5a522f4dab2b0ada`.
- Actions run [52139116730](https://github.com/leonardjohn/CapSnagit/actions/runs/52139116730), all four jobs green. Windows x64 23 pass/1 skip; Linux 21 pass/2 skips; macOS arm64 and x86_64 each 22 pass/1 skip; total 88 pass/5 skips, zero failures. Native security suite passed everywhere.
- Linux Qt H.264 audio/video and video-only encoding explicitly skipped; Windows and both macOS external CLI integration skipped; Linux CLI integration passed.
- Linux exact HEAD ancestry and index signature scan 566 unique blobs / 5,822,139 bytes / 0 findings; synthetic detections passed. Local candidate staged/history scan 409 blobs / 4,741,042 bytes / 0 findings. Bounded six-signature checks only, not an independent audit.
- Artifacts: Windows 17987986978, Linux source 17988311414, macOS arm64 17987899573, macOS x86_64 17987767658; exact head SHA verified, all unexpired at gate. Local/CI source ZIP SHA-256 `d3418e446d51be05f2e7e41c9582a948e4277f70d2dc1e6dc8b59ba47db534d6` (127 files). Native hardware acceptance pending.

## v0.21.0-preview candidate
- New synthetic grid CTest target: exact alpha-bearing 2×2, 3×3, 4×4 reconstructions; under-minimum overlap, wrong count/dimensions, ambiguous and repeated content, localized horizontal and vertical seam mismatch, unchanged inputs and previous workspace, fresh raster, and estimated aggregate storage/overflow safeguards. Native CI required before advancing.
- Reuse explicit local image decoder and display-only preview; actual file selection, zoom, review and replacement UI on hardware still require user acceptance. No automated scroll or dynamic seam reconstruction. Local environment lacks Qt/CMake.

## v0.21.0-preview initial gate — incomplete
- Commit `5bd11bfbde895ced50a66b867385813bbc11009cd2e32b42429395715e4d6c53`; tree `11a0dc183406815fa1b1da04afbb2937f612d6f8bcf5d9aaea9348d96972485a`; run [52140818867](https://github.com/leonardjohn/CapSnagit/actions/runs/52140818867). Linux 22 pass/2 skip, Windows 24 pass/1 skip, Intel 23 pass/1 skip, including grid tests; total 69 passes and 4 explicit skips. ARM cancelled without any steps/logs; no ARM test or artifact evidence. Source signature scan 584 blobs / 6,153,781 bytes / 0 findings.
- Local and CI source ZIP hash `35d70a0705717da02fe077fa8456b011e365c90c8bd90458161c840265eb37e6` (128 files). Exact-commit artifacts 17987604846 (source), 17988357517 (Windows), 17988048617 (Intel), but CI incorrectly named each v0.20.0 due to a hardcoded workflow label. Do not treat these as the accepted v0.21 package.
- v0.21.1 corrective candidate keeps the same grid features and automatically derives artifact/archive names from the source identity. Traceability script checks version consistency and forbids hardcoded CI preview names. Full four-platform gate pending.

## v0.21.1-preview exact corrective gate — PASS
- Commit `078a002a1ea41130abf1e1577bdb1d88dc7c1b9f0b6e482c577704a5f1699a5b`; tree `9bdf6cd319051e896b1e3f08756016035069c89a3051f81bf0f5344ac97b67fb`.
- Actions [52143015377](https://github.com/leonardjohn/CapSnagit/actions/runs/52143015377) attempt 2 success after one retry of the Apple Silicon job (initially cancelled without steps or logs). Windows 24/1 skip, Linux 22/2 skips, Intel and ARM 23/1 skip each; 92 pass/5 skips and zero failures. All tile grid and resource/security suites passed; Linux H.264 media encoding and video-only encoding skipped; Windows and both Macs external CLI integration skipped.
- Exact HEAD/index signature scan: 597 unique blobs, 6,405,700 bytes, 0 findings (six bounded signatures, not comprehensive). Source local/CI SHA-256 `1925f6b11a3776401671be0e1f6683e194ffc67922bf2c036a512b5534b54b0c`, 128 files; exact source artifact 17989900959, Windows 17988449997, Intel 17989654696, ARM 17989419954. All four names corrected to v0.21.1, exact head SHA confirmed, unexpired at verification.
- No native hardware acceptance or parity claim.

## v0.22.0-preview candidate
- New isolated stamp catalog CTest covers import/alpha, hidden RGB, source path/metadata absence, strict validation and combined budget, POSIX permissions, lock and stale digest rejection, rename, removal and independent project copy, malformed-file fail closed. Four-platform native CI required.
- No encrypted storage, secure erasure or adversarial filesystem guarantee. UI thumbnail review, placement, persistent catalog, actual OS ACL and concurrent process behavior require local acceptance.

## v0.22.0-preview exact gate — PASS
- Commit `6901c4c43942e021a8311def45ade3cdf3db02a15a9e431aed5746e29b5617de`; tree `ef8daa4c6b9741bed73e178b6808db1e02ac26a32f0fbb79b7d746306022a90b`. Actions run [52147303031](https://github.com/leonardjohn/CapSnagit/actions/runs/52147303031), first attempt success: Windows 25 pass/1 skip, Linux 23 pass/2 skips, Intel and ARM 24 pass/1 skip each; 96 pass/5 skips and zero failures. All stamp catalog tests passed.
- Linux H.264 media encoding/video-only encoding skipped; Windows and both Macs external CLI integration skipped. Linux exact HEAD/index signature scan: 617 blobs / 6,745,748 bytes / 0 findings. Static bounded signatures only.
- All exact-commit artifact labels confirmed: Intel 17991577627, Windows 17991436879, source 17991158261, ARM 17990948914. Local/CI deterministic source ZIP SHA-256 `5a826cd544453c6b7dc2aa96151f9df4ff2cda874f6ec513310eb9af5d460b31` (133 files).
- Native hardware, real-user workflow and filesystem ACL acceptance remain pending.

## v0.23.0-preview candidate
- Group editing native CTest includes common translation/clamp/snap, six selection-union alignments, stroke and unaffected layer preservation, invalid indices/hidden/privacy refusal, no-op history, extreme inputs, project persistence and exact single-state undo/redo. Native four-platform gate pending.
- Numeric group commands are layer-manager only. Bounds concern model anchors rather than rendered pixels. Hidden covers, other privacy effects and text patches are intentionally excluded from batch movement.

## v0.23.0-preview exact gate — PASS
- Commit `8b7a2dc51a9d4ff53eb4889a3f252f1dd7469637078ef5b06b2c576ca910079b`; tree `1faa609be29d5960d656d1bb52cb789dee762c0168b18d00e31b41d17db9d25c`; Actions [52149021680](https://github.com/leonardjohn/CapSnagit/actions/runs/52149021680). First attempt success: Windows 26 pass/1 skip, Linux 24 pass/2 skip, Intel and ARM 25 pass/1 skip each; 100 pass/5 skips and zero failures. Group editor suite passed everywhere.
- With Linux H.264 AV/video-only encoding skipped, external CLI integration skipped on Windows and both Macs. Linux exact HEAD/index signature scan 637 blobs / 7,108,128 bytes / 0 findings (bounded signatures only).
- Verified exact source 17991278774, Windows 17991348625, ARM 17991589514, Intel 17992167362, all correct names and unexpired at gate; 134-file deterministic source local/CI SHA-256 `4f6d55b6c39d4cf8d6d2d3349821c34d28b36166b75dedb680db3abb8906664e`.
- No full parity or hardware acceptance claim.

## v0.24.0-preview candidate
- Manual seam synthetic CTest validates exact and mismatched vertical/horizontal RGBA, cutoff endpoints, zero overlap, failed previews preserving inputs, malformed dimensions/axis and resource cap, fresh raster and undo. Four target native gate pending.
- UI review is deliberate with regenerated preview and mismatch evidence, not automatic confidence-based alignment or a secure redacted export. Unverified native interaction remains acceptance work.

## v0.24.0-preview exact gate — PASS
- Commit `d00ca09d93f11365e81c92bcb0348c0d4806b35c05a342703f17700ccf3ff8f4`; tree `58114b2dd904a8eb41b2a261c4d86cdf783c662d4d797ac73691ee4678761b9d`; Actions [52224459814](https://github.com/leonardjohn/CapSnagit/actions/runs/52224459814). First attempt success: Windows 27 pass/1 skip, Linux 25 pass/2 skips, Intel and ARM 26 pass/1 skip each; 104 pass/5 skips and zero failures. Manual seam suite passed across all four.
- Linux Qt H.264 AV and video-only encoding skipped; optional external CLI integration skipped on other targets. Linux exact HEAD/index signature scan 655 blobs / 7,466,260 bytes / 0 findings, bounded signature scope.
- Exact artifacts: Windows 18020968008, Linux source 18020039940, Intel 18021852766, ARM 18021338418. All correctly labeled and unexpired at gate; 135-file deterministic source ZIP local/CI SHA-256 `7c95632c37c7eb2935e52e205170fa33917299d75d7242a16e1619744fdc50f7`.
- Hardware and parity acceptance not claimed.

## v0.25.0-preview candidate
- Literal OCR CTest covers same-line substring/phrase, case, punctuation, Unicode, overlapping and duplicate geometry, invalid query/geometry, two bounded count guards and failure preservation. Explicit geometry-only reviewed cover, secure raster and undo fixture included. Full native CI pending.
- Search does not correct recognition errors or cover text automatically; all region results must be reviewed, and separate secure export is required. UI and real Tesseract accuracy remain hardware acceptance.

## v0.25.0-preview exact gate — PASS (packaging diagnostic follow-up)
- Commit `b3d6a3475c7eebfbd6e50f114b909b167bd8868e7e0a8031c6d2b8f1dafd9cc2`; tree `434b986993df5336e438bc066f78d7f6e358503e9a3f69db35458875bd46befb`; Actions [52226161997](https://github.com/leonardjohn/CapSnagit/actions/runs/52226161997). All four success: Windows 28 pass/1 skip, Linux 26 pass/2 skips, Intel and ARM 27 pass/1 skip each; 108 pass/5 skips, zero CTest failures. Literal OCR suite passed everywhere.
- Linux Qt H.264 AV and video-only encodes skipped; other targets optional external CLI integration skipped. Exact HEAD/index signature scan 673 blobs / 7,825,818 bytes / 0 findings (bounded signatures only).
- Artifacts Windows 18021044417, source 18022108077, Intel 18021778385, ARM 18022197327, exact labels and commit, unexpired at gate. 136-file local/CI deterministic source ZIP SHA-256 `19c4ce32ad352018775ee6dfdd37d7130418a76adfc9fb406f4d27a0a9edad80`.
- Despite successful package steps, macdeployqt logged missing Mimer, ODBC and PostgreSQL client dependencies. The app only requests QSQLITE. Prefer the corrective package, not a claim that the earlier app bundle is fully self-contained.

## v0.25.1-preview candidate
- Portable five-test fixture: non-SQLite plugins held only during deployment, SDK restored on success/error/exception, unwanted or missing deployed SQL drivers refused. macdeployqt errors, missing Cocoa and missing SQLite block artifact publication. Native runtime launch, signing and hardware acceptance remain unverified. Four-platform gate pending.

## v0.25.1-preview exact corrective gate — PASS
- Commit `76582a3a73891750e63c44727befada18b3586371969525747c78f94ec8fc978`; tree `73d615b9d8626de1adca622ba9556562498d4c2ab5d2b6811f8979d7cc6175c4`; Actions [52227832378](https://github.com/leonardjohn/CapSnagit/actions/runs/52227832378). All four SUCCESS: Windows 28 pass/1 skip, Linux 26 pass/2 skips, Intel/ARM each 27 pass/1 skip, 108 passed/5 skips, zero CTest failures. Five mocked deployment-filter tests passed separately on Linux.
- Both macOS logs contain explicit Cocoa/SQLite-only check and no macdeployqt ERROR diagnostics. Linux Qt H.264 AV and video-only encode skipped; optional external CLI integration skipped elsewhere; Linux exact HEAD/index scan 687 blobs / 8,105,496 bytes / 0 findings (limited signatures).
- Exact correctly labeled artifacts: Windows 18023496298, Intel 18023317035, ARM 18023830653, source 18022338519. Local/CI matching 138-file source ZIP SHA-256 `d9561e68ddb689ca959305913b7471294994b3c2368446353bf2318b3ee176bf`. Clean-machine launch, signing and hardware acceptance still required.

## v0.26.0-preview candidate
- New native compact guide CTest: five short steps create three PDF pages, adjacent long-text fallback, final singleton, 32-step limit, schema 1/2 compatibility and mismatch refusal, order/text/marker/pixel roundtrip, no source metadata, overwrite/error preservation. Native CI pending; PDF page-object counts are not visual acceptance.
- Actual glyph fit, image/marker presentation, cross-host font variation and clean-machine launch require local review. Compact CAPGUID1 schema 2 is intentionally unsupported by old builds.

## v0.26.0-preview exact gate — PASS
- Commit `6d2342541ac447bfce230a97d781331a59efd8d2ac0a3669eb8fcdfa1ced4434`; tree `5542fafdbb2a1e954c025cfe9c0c81d3243771f7894d884460973c3e6ff875a6`; Actions [52229382815](https://github.com/leonardjohn/CapSnagit/actions/runs/52229382815). Windows 29 pass/1 skip, Linux 27 pass/2 skips, Intel/ARM 28 pass/1 skip each; 112 passed/5 skips, zero failures. Compact guide suite passed everywhere; both macOS deployment checks were clean.
- Linux Qt H.264 AV/video-only encode skipped; optional external CLI integration skipped on other targets. Linux exact history/index signature scan 706 blobs / 8,495,736 bytes / 0 findings (limited signatures).
- Exact artifacts Windows 18024021034, source 18023981739, Intel 18024595699, ARM 18023403188. Correct names, exact source commit, unexpired at gate; local/CI deterministic source ZIP SHA-256 `e161f0db19dccb4f8d93667988ef9307d8e285eaaa65a4f7ae18de0f7755eb9c` (139 files).
- Native visual PDF and device acceptance remain unverified.

## v0.27.0-preview candidate
- New line-style native fixture covers distinctive pixel geometry, open/double arrowheads and dash gaps, bounded short/reversed/vertical lines, anchor and field validation, style/brush edits, undo, group movement, mixed schema-4/stamp roundtrip and legacy/downgraded/unknown schema cases. Four-platform CI pending.
- Additional styles are original, not proprietary UI/assets. No direct endpoint handles, visual rendering or hardware acceptance claim.

## v0.27.0-preview exact gate — PASS
- Commit `fb3e02198565896b386b5bdf1f86375351f3b42f0d5b6730b0f7daf71326d144`; tree `683ac0d07a66ae54270cc5c83488834d3f37bb5512544796b87c303931aad6b4`; Actions [52231857874](https://github.com/leonardjohn/CapSnagit/actions/runs/52231857874): Windows 30 pass/1 skip, Linux 28 pass/2 skips, Intel/ARM each 29 pass/1 skip, 116 pass/5 skips, zero failures. New line-style suite passed everywhere; both macOS deployment checks clean.
- Linux Qt H.264 AV and video-only encoding skipped; optional external CLI integration skipped elsewhere. Exact history/index signature scan 730 blobs / 8,952,153 bytes / 0 findings (limited signatures).
- Exact artifact IDs Windows 18025011002, source 18024232465, Intel 18025516264, ARM 18024628064. Names and commit match, unexpired at gate. Deterministic 140-file source ZIP local/CI SHA-256 `02f694d39af1f2a48d342471ebfb78145bd2ba2471e2fc658690fce08cecea70`.
- Actual pointer/visual/device acceptance remains pending.

## v0.29.0-preview candidate
- New local project preview native fixture: isolated schema-4 rendering, visible cover/arrow and hidden layer, metadata omitted, exact saved bytes unchanged, no extra catalog row/file, wrong type and ID, trash, missing/symlink/truncated/oversized refusal and restored project, aspect cap. Native gate pending.
- Explicit preview only, not secure redaction; 64 MiB encoded bound and existing project raster limits. Actual UI selection-clearing and native filesystem/hardware acceptance pending.


## v0.29.0-preview P1.1 candidate — native macOS CoreGraphics still capture
- Adds a dedicated Objective-C++ CoreGraphics backend for active display enumeration and still capture, with `CGDirectDisplayID` identity, Qt logical geometry/DPI revalidation and bounded pixel/raster allocation.
- Rechecks Screen Recording permission immediately before reading pixels; first-time permission request remains in the explicit capture coordinator. Cancellation and typed failure states are preserved.
- Local checks from the working source package: project/matrix validator PASS; synthetic secret-scan fixture PASS; macOS deployment helper tests 5/5 PASS. Qt SDK and Apple frameworks are unavailable in the Linux working container, so native compilation/CTest NOT RUN locally.
- Exact candidate four-platform CI is required before merge. Physical macOS permission, Retina orientation/color, protected-content and revocation acceptance remains NOT RUN and is reserved for final owner acceptance.


### P1.1 native CI corrections
- The first Apple Silicon build compiled the CoreGraphics adapter; its capture test showed permission preflight ran before stale display-ID validation. Reordered validation so malformed/stale identities and topology changes return deterministic typed errors before checking Screen Recording permission; permission is still rechecked immediately before pixels are read.
- The macOS stale-display fixture now uses a syntactically valid but impossible `cg-display:4294967295` identity.
- The initial four-platform run also exposed that the custom exact-revision step tried to resolve the PR event SHA as a commit object, although `actions/checkout` had checked out the synthetic PR merge ref. The gate now verifies the merge commit's second parent against the fetched PR head; push/manual runs verify the fetched event branch.

### P1.1 CI repository-format correction
- Run 52536591443 confirmed Linux completed successfully, while Windows checkout failed before build with `fatal: mismatched algorithms: client sha1; server sha256`. The CapSnagit Git repository uses SHA-256 object IDs; the custom `GIT_DEFAULT_HASH=sha256` initialization must therefore remain in place on every runner. The earlier fix removes only the incorrect comparison to the synthetic PR event SHA, not the SHA-256 repository initialization.
- Restore the explicit SHA-256 object-format setup before `actions/checkout`; the exact-revision gate then compares the PR merge commit's second parent with the fetched PR head. Re-run all four platforms on the corrected commit.


### Follow-up review correction
- Review of the final PR diff found the Screen Recording preflight still occurred before stale source/topology validation. The backend now validates every requested CoreGraphics display identity and its current geometry/scale first, then checks permission immediately before reading pixels. This prevents a missing/stale display from being masked by a permission error. The exact corrective commit `c62d4d279dc8b356dc02e2d7901019a1a431686ed8b35d634443e5e1f884dcc5` passed Build and Test on all four CI targets in run [52538455042](https://github.com/leonardjohn/CapSnagit/actions/runs/52538455042): Linux x64, Windows x64, macOS Intel and macOS Apple Silicon. Packaging/upload steps were skipped because this was a pull-request run. Physical macOS permission, Retina orientation/color, protected-content and revocation acceptance remains NOT RUN.


## v0.30.0-preview P1.2 candidate — periodic/time-lapse capture
- Adds a fixed-display periodic session with a 2–60 second interval, immediate first frame, explicit Start/Stop, up to 60 frames, 64 Mi-pixel / 256 MiB aggregate bounds, in-memory review, and explicit selection of one accepted frame. The app is hidden during each still capture; no automatic file writes.
- Adds an offscreen fake-backend UI regression that checks immediate capture, the two-second repeat interval, source identity, hidden-app capture, Stop, explicit acceptance, pixel preservation, invalid interval refusal, cancellation and app-window restoration.
- Exact-commit four-platform CI and native permission/interval/load acceptance are pending. No hardware or full P1 acceptance is claimed.


### P1.2 test-driven lifecycle correction
- The first Linux run of P1.2 commit 64efbdc compiled successfully but the new periodic UI test failed immediately: hiding a modal dialog from QDialog::exec() ends that nested dialog loop. Replaced the blocking dialog execution with non-blocking open() plus a dedicated QEventLoop, allowing the dialog and parent application to be hidden during capture without ending the session. A fresh exact-commit run must pass before merge.


### P1.2 follow-up UI test selector correction
- The QEventLoop correction passed the periodic test through two captures, Stop, explicit frame acceptance, interval lower/upper bounds and window restoration. The subsequent cancellation assertion revealed the test object name had been attached to the unrelated multiple-region dialog cancel button. Moved the stable test selector to the periodic dialog cancel control; no capture behavior was changed. Re-run exact commit CI before merge.


## v0.31.0-preview P1.3 candidate — Windows DXGI and Wayland ScreenCast portal
- Added Windows still-display capture through Qt Multimedia's FFmpeg/DXGI provider, with the existing source identity, geometry/scale validation and bounded image checks.
- Added Wayland still capture through Qt Multimedia's XDG Desktop Portal ScreenCast/PipeWire integration. The portal chooses the source; the app uses an ephemeral token and explicitly disables all-display composition, repeat-region identity and periodic fixed-display sessions on this provider.
- Added capability checks for periodic and all-display operations and regression assertions for portal token/capability boundaries.
- Exact-commit Linux, Windows and macOS CI has not yet run for this P1.3 commit. Apple Silicon P1.2 hosted runner acquisition is separately pending. No native Windows frame, Wayland compositor, permission, protected-content or live device acceptance is claimed.


## v0.32.0-preview P1.4 candidate — selected-window capture decoupled from recording
- Moved the QWindowCapture still-image workflow behind a Qt-version capability (Qt 6.6+) instead of CAPSNAGIT_RECORDING. The optional recording studio can now be disabled without removing supported selected-window still capture.
- Added a Linux editor-only CI build with CAPSNAGIT_BUILD_RECORDING=OFF, compiling the app and running capture backend, periodic capture, object capture and desktop smoke tests.
- Exact-commit CI has not yet run for P1.4. Native WGC/ScreenCaptureKit provider behavior, Wayland window support, permission changes and live device acceptance remain unverified.


## v0.33.0-preview P1.5 candidate — live drag-region selection
- Added a topmost translucent live-region overlay for stable-display sources and a bounded logical-to-physical mapping helper that accounts for negative origins and mixed/fractional DPI.
- The overlay is dismissed before the screen read; Wayland portal-selected sources retain frozen-frame selection because the portal controls source selection and does not expose stable display identity.
- Added synthetic mapping tests. Exact-commit CI, native overlay focus, physical pixel fidelity, permission changes and display-topology acceptance remain pending.

- Added an offscreen Qt overlay interaction test for drag coordinates, undersized-selection rejection and Escape cancellation. It does not replace native focus/compositor/device acceptance.


## Integrated P1.2 / P2 / P3 candidate — 2027-01-01

Exact main commit `62725ad8b9af14d4805555a74e13a33dfa849eb0cf96ffd20a2cb2b7dc8620b9` passed the exact-commit GitHub Actions workflow [53115867243](https://github.com/leonardjohn/CapSnagit/actions/runs/53115867243) on 2027-01-01. All four hosted build jobs completed successfully: Linux x64, Windows x64, macOS Intel x86_64 and macOS Apple Silicon arm64. The run includes the integrated periodic capture, advanced editor, guided scrolling, click-triggered guide capture and local sensitive-data review candidate. This is hosted compile/test evidence only; native hardware, OS permission, compositor, camera/microphone, real recording playback/A/V synchronization, network observation, signing/notarization and independent security acceptance remain NOT RUN. No release was published by this verification.


## Merged P4–P7 maintenance evidence — 2027-01-02

The following changes are merged into `main`; the cited hosted workflows passed all four configured targets (Linux x64, Windows x64, macOS Intel x86_64 and macOS Apple Silicon arm64):

- **P4 synthetic recording decode:** PR #44 merge `ef3bab92aa58b467af6fefc76d207f844a50f0af389e8d902508af7ed3cdc4bb`; exact-head run [53128652516](https://github.com/leonardjohn/CapSnagit/actions/runs/53128652516). Synthetic video-only and silent audio/video MP4 fixtures are played back through Qt; Linux codec/encoder availability remains explicitly limited.
- **P5 exact-alpha object movement:** PR #47 merge `d784bd6e925d8f7d246123c999c38b56e2e754937a4ff7b404576fe15cd9950e` was reviewed and merged after four-platform checks. Exact-head run [53240065036](https://github.com/leonardjohn/CapSnagit/actions/runs/53240065036) passed all four targets. Selected partial-alpha and zero-alpha pixels are copied exactly rather than blended.
- **P6 local recording preview:** PR #48 merge `8f8f1b8f02f3c4c58f216463bfee4dfef57a89619a7550e83c0463e0d9c4091c`; post-merge main run [53246909945](https://github.com/leonardjohn/CapSnagit/actions/runs/53246909945) passed all four targets. Preview is explicit, local and muted; this is not a complete media-inspection or cross-host codec certification. PR #52 then added backend-reported dimensions/duration and stronger synthetic decode assertions; it merged as `48fa84ffe83340a4831adac8f55c7e86ad0d33bb31caeb6c5bf3aaab4a22b1eb`, with exact-head four-platform run [53261432025](https://github.com/leonardjohn/CapSnagit/actions/runs/53261432025) passing. The post-merge main run [53262411980](https://github.com/leonardjohn/CapSnagit/actions/runs/53262411980) subsequently completed successfully on all four targets.
- **P7 source security safeguards:** PR #51 merge `a71cac037b576d286725ad47934d03f0122b3ee48e8bc3b75e4dff1772bf8edd`; exact-head run [53247649491](https://github.com/leonardjohn/CapSnagit/actions/runs/53247649491) passed all four targets. The synthetic secret scanner tests six signature families and the static network boundary check covers selected APIs only.

These are CI and source-test results, not physical-device acceptance. No claim is made for camera/microphone hardware, real recording synchronization, native permission behavior, production signing/notarization, exhaustive security, or full Snagit parity. PR #52's recording-preview metadata extension is merged; the separate post-merge main workflow remains pending, so no post-merge CI pass is claimed yet.
