# References (consulted December 26, 2026)
Public feature descriptions are used only for functionality comparison, not copied assets or interface.
- S1: TechSmith feature catalog: https://www.techsmith.com/snagit/features/
- S2: Product and feature overview: https://www.techsmith.com/snagit/
- S3: Editions overview: https://support.techsmith.com/hc/en-us/articles/41688272400781-What-Is-the-Difference-Between-Snagit-Pro-Snagit-Create-and-Snagit
- T1: Qt development platforms: https://doc.qt.io/qt-6/get-and-install-qt.html
- T2: QScreen platform behavior: https://doc.qt.io/qt-6/qscreen.html
- T3: Qt Linux recording limitations: https://doc.qt.io/qt-6/qtmultimedia-linux.html
- T4: Apple macOS capture: https://developer.apple.com/documentation/screencapturekit/capturing-screen-content-in-macos
- T5: Microsoft screen capture: https://learn.microsoft.com/en-us/windows/apps/develop/media-authoring-processing/screen-capture
- T6: Qt supported platforms (verify archived reference SDK and actual targets before release): https://doc.qt.io/qt-6/supported-platforms.html

- T7: Qt 6.8 supported configurations: https://doc.qt.io/qt-6.8/supported-platforms.html
- T8: GitHub-hosted runner labels: https://docs.github.com/en/actions/how-tos/write-workflows/choose-where-workflows-run/choose-the-runner-for-a-job

Scope note: product/edition details change. Local substitutes and target feature assessments require testing; sources do not prove CapSnagit implementation or parity.

## Global shortcuts
- T9: Windows RegisterHotKey and posted WM_HOTKEY: https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerhotkey
- T10: Carbon Event Manager reference (archived historical documentation; modern SDK compilation and device testing required): https://leopard-adc.pepas.com/documentation/Carbon/Reference/Carbon_Event_Manager_Ref/index.html
- T11: XCB passive key grab: https://manpages.ubuntu.com/manpages/focal/man3/xcb_grab_key.3.html
- T12: Qt native event filter: https://doc.qt.io/qt-6/qabstractnativeeventfilter.html

## Local OCR and process management (consulted December 27, 2026)
- T13: Tesseract CLI TSV format and language selection: https://tesseract-ocr.github.io/tessdoc/Command-Line-Usage.html
- T14: Qt QProcess arguments, output handling, process signals and local execution: https://doc.qt.io/qt-6.5/qprocess.html

## Local guide rendering
- T15: Qt QPdfWriter (Qt Gui, local paint-device PDF creation): https://doc.qt.io/qt-6/qpdfwriter.html

## Local recording studio (Qt 6.8 reference)
- T16: Qt custom video frame input and FFmpeg backend requirement: https://doc.qt.io/qt-6.8/qvideoframeinput.html
- T17: Qt custom audio buffer input and audio source: https://doc.qt.io/qt-6.8/qaudiobufferinput.html ; https://doc.qt.io/qt-6.8/qaudiosource.html
- T18: Qt explicit device permission requests and Apple usage declarations: https://doc.qt.io/qt-6.8/permissions.html
- T19: Qt QSaveFile local atomic file commit: https://doc.qt.io/qt-6/qsavefile.html

- T20: Qt Multimedia v6.8.3 encoder initialization and readiness (upstream source; inspected for compatibility, not incorporated): https://github.com/qt/qtmultimedia/blob/v6.8.3/src/plugins/multimedia/ffmpeg/recordingengine/qffmpegencodinginitializer.cpp ; https://github.com/qt/qtmultimedia/blob/v6.8.3/src/plugins/multimedia/ffmpeg/recordingengine/qffmpegencoderthread_p.h

## Local video editing (consulted December 27, 2026)
- T21: FFmpeg command line, stream mapping, metadata, seeking and encoding options: https://ffmpeg.org/ffmpeg.html ; FFprobe structured metadata: https://ffmpeg.org/ffprobe.html
- T22: FFmpeg filters for trim, concatenate, silence, palette generation/application and denoising: https://ffmpeg.org/ffmpeg-filters.html ; protocol restrictions: https://ffmpeg.org/ffmpeg-protocols.html
- T23: FFmpeg upstream licensing and distribution considerations (configuration-dependent): https://ffmpeg.org/legal.html . CLI is separately installed by the user, not incorporated or redistributed by the CapSnagit media editor. Release dependency/license review still required.

## Windows accessible object capture (consulted December 27, 2026)
- T24: UI Automation point lookup, physical coordinates, bounding rectangle and offscreen properties: https://learn.microsoft.com/en-us/windows/desktop/api/UIAutomationClient/nf-uiautomationclient-iuiautomation-elementfrompoint ; https://learn.microsoft.com/en-us/windows/win32/api/uiautomationclient/nf-uiautomationclient-iuiautomationelement-get_currentboundingrectangle ; https://learn.microsoft.com/en-us/windows/win32/api/uiautomationclient/nf-uiautomationclient-iuiautomationelement-get_currentisoffscreen ; https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-screenscaling
- T25: Per-monitor-v2 startup and GDI visible pixels: https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setprocessdpiawarenesscontext ; https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-bitblt ; https://learn.microsoft.com/en-us/windows/desktop/api/wingdi/nf-wingdi-createdibsection

## Local speech-to-caption adapter (consulted December 27, 2026)
- T26: whisper.cpp local CLI supported flags, model and audio inputs, output SRT: https://github.com/ggml-org/whisper.cpp/blob/master/examples/cli/README.md ; https://github.com/ggml-org/whisper.cpp . Separate user-provided executable and model; no upstream model/binary copied, packaged or downloaded by CapSnagit. Actual inference compatibility depends on the selected installation.


## macOS accessible object capture
- T27: Apple Accessibility API point hit-testing uses top-left-relative screen coordinates; AXUIElementCopyAttributeValue retrieves requested attributes; AXIsProcessTrustedWithOptions can prompt asynchronously for user-granted Accessibility trust. These API references document the provider contract, not CapSnagit acceptance: https://developer.apple.com/documentation/applicationservices/1462077-axuielementcopyelementatposition ; https://developer.apple.com/documentation/applicationservices/1462085-axuielementcopyattributevalue ; https://developer.apple.com/documentation/applicationservices/1459186-axisprocesstrustedwithoptions ; https://developer.apple.com/documentation/applicationservices/1459345-axuielementsetmessagingtimeout


## Click-triggered guide capture (P3.2)
- T28: Windows low-level mouse hook (WH_MOUSE_LL) observes the left-button-down notification only: https://learn.microsoft.com/en-us/windows/win32/winmsg/lowlevelmouseproc
- T29: macOS listen-only Core Graphics event taps and Input Monitoring consent: https://developer.apple.com/documentation/coregraphics/cgeventtapcreate ; https://developer.apple.com/documentation/coregraphics/cgpreflightlisteneventaccess ; https://developer.apple.com/documentation/coregraphics/cgrequestlisteneventaccess
- T30: XCB QueryPointer reports the current pointer button mask; the X11 listener polls only Button1Mask and retains no event history: https://xcb.freedesktop.org/manual/group__XCB__Core__API.html


## Local sensitive-data pattern references (P3.3)
- T31: GitHub personal access token types and prefixes: https://docs.github.com/en/authentication/keeping-your-account-and-data-secure/managing-your-personal-access-tokens
- T32: AWS access-key identifiers and credential handling: https://docs.aws.amazon.com/IAM/latest/UserGuide/id_credentials_access-keys.html
- T33: Google Cloud API keys: https://cloud.google.com/docs/authentication/api-keys
- T34: Stripe API keys, including live/test distinctions: https://docs.stripe.com/keys
- T35: SWIFT IBAN format and check-digit standard: https://www.swift.com/standards/data-standards/iban-international-bank-account-number
- T36: Social Security number validation guidance: https://www.ssa.gov/employer/ssnv.htm
- T37: JSON Web Token structure (RFC 7519): https://www.rfc-editor.org/rfc/rfc7519
- T38: Textual encoding of cryptographic keys and certificates (RFC 7468): https://www.rfc-editor.org/rfc/rfc7468
