#!/usr/bin/env python3
"""Build the preview source archive from a narrow, explicit allowlist."""
import argparse
import hashlib
from pathlib import Path
import zipfile
ROOT = Path(__file__).resolve().parents[1]
VERSION = "0.47.0-preview"
FILES = [
    ".agents/skills/capsnagit-development/SKILL.md",
    ".github/workflows/ci.yml", ".gitignore", "AGENTS.md", "BUILD-INFO.txt", "CHANGELOG.md",
    "CMakeLists.txt", "CMakePresets.json", "LICENSE", "LICENSE-NOTICE.md", "README.md", "TEST-REPORT.md",
    "docs/SECURITY-REVIEW.md", "docs/ARCHITECTURE.md", "docs/FEATURE-PARITY-MATRIX.csv", "docs/FEATURE-PARITY-MATRIX.md",
    "docs/REQUIREMENTS.md", "docs/PROJECT-FORMAT.md", "docs/architecture.svg", "docs/RELEASE-ACCEPTANCE.md", "docs/SOURCES.md", "docs/TEST-PLAN.md",
    "scripts/test-core.sh", "scripts/package-source.py", "scripts/deploy-macos.py", "tests/test_macos_deploy.py", "tests/verify_recording_fixture.py",
    "src/core/media_plan.hpp", "src/core/media_plan.cpp", "tests/media_plan_tests.cpp", "tests/media_cli_integration.py",
    "src/desktop/media_edit.hpp", "src/desktop/media_edit.cpp", "src/desktop/media_edit_dialog.hpp", "src/desktop/media_edit_dialog.cpp", "tests/media_edit_tests.cpp",
    "src/desktop/captions.hpp", "src/desktop/captions.cpp", "src/desktop/caption_dialog.hpp", "src/desktop/caption_dialog.cpp", "tests/caption_tests.cpp", "tests/caption_fixture_cli.cpp",
    "src/core/workspace.cpp", "src/core/workspace.hpp", "src/core/stitch.cpp", "src/core/stitch.hpp",
    "src/desktop/batch_image.cpp", "src/desktop/batch_image.hpp", "src/desktop/batch_dialog.cpp", "src/desktop/batch_dialog.hpp", "tests/batch_image_tests.cpp",
    "src/desktop/local_image_ops.cpp", "src/desktop/local_image_ops.hpp", "src/desktop/local_image_dialog.cpp", "src/desktop/local_image_dialog.hpp", "tests/local_image_ops_tests.cpp",
    "src/desktop/editor_tools.cpp", "src/desktop/editor_tools.hpp", "tests/editor_tests.cpp", "tests/group_editor_tests.cpp",
    "src/desktop/stamp_catalog.cpp", "src/desktop/stamp_catalog.hpp", "src/desktop/stamp_catalog_dialog.cpp", "src/desktop/stamp_catalog_dialog.hpp", "tests/stamp_catalog_tests.cpp",
    "src/desktop/image_document.cpp", "src/desktop/image_document.hpp",
    "src/desktop/main.cpp", "src/desktop/main_window.cpp", "src/desktop/main_window.hpp", "src/desktop/camera_capture.hpp", "src/desktop/camera_capture.cpp",
    "tests/canvas_keyboard_tests.cpp", "src/desktop/canvas.cpp", "src/desktop/canvas.hpp", "src/desktop/edit_operations.cpp", "src/desktop/edit_operations.hpp", "src/desktop/recording_dialog.cpp", "src/desktop/recording_dialog.hpp",
    "src/desktop/capture_support.hpp", "src/desktop/capture_support.cpp", "src/desktop/capture_backend.hpp", "src/desktop/capture_backend.cpp", "src/desktop/capture_backend_mac.mm", "tests/capture_backend_tests.cpp", "tests/capture_support_tests.cpp", "tests/capture_overlay_tests.cpp", "tests/periodic_capture_tests.cpp", "src/desktop/cursor_overlay.hpp", "src/desktop/cursor_overlay.cpp", "tests/cursor_overlay_tests.cpp",
    "src/desktop/object_capture.hpp", "src/desktop/object_capture.cpp", "src/desktop/object_capture_win.cpp", "src/desktop/object_capture_mac.mm", "tests/object_capture_tests.cpp", "tests/object_child_test.cmake",
    "src/desktop/capture_dialogs.hpp", "src/desktop/capture_dialogs.cpp",
    "tests/library_storage_tests.cpp", "tests/library_grouping_tests.cpp", "tests/library_backup_tests.cpp", "tests/library_preview_tests.cpp",
    "src/desktop/capture_library.hpp", "src/desktop/capture_library.cpp", "src/desktop/library_backup.cpp",
    "src/desktop/library_dialog.hpp", "src/desktop/library_dialog.cpp",
    "src/desktop/annotation.hpp", "src/desktop/annotation.cpp",
    "src/desktop/ocr.hpp", "src/desktop/ocr.cpp", "src/desktop/ocr_dialog.hpp", "src/desktop/ocr_dialog.cpp", "tests/ocr_tests.cpp", "tests/ocr_literal_tests.cpp",
    "src/desktop/Info.plist.in", "src/desktop/recording_support.hpp", "src/desktop/recording_support.cpp",
    "src/desktop/recording_audio.hpp", "src/desktop/recording_audio.cpp", "tests/recording_tests.cpp", "tests/media_encoding_tests.cpp",
    "src/desktop/guide_document.hpp", "src/desktop/guide_document.cpp", "src/desktop/guide_dialog.hpp", "src/desktop/guide_dialog.cpp", "tests/guide_tests.cpp", "tests/guide_compact_tests.cpp", "tests/line_style_tests.cpp",
    "src/desktop/project_file.hpp", "src/desktop/project_file.cpp",
    "src/desktop/layer_dialog.hpp", "src/desktop/layer_dialog.cpp",
    "src/desktop/capture_presets.hpp", "src/desktop/capture_presets.cpp",
    "src/desktop/preset_dialog.hpp", "src/desktop/preset_dialog.cpp",
    "src/desktop/global_hotkeys.hpp", "src/desktop/global_hotkeys.cpp", "src/desktop/global_click_capture.hpp", "src/desktop/global_click_capture.cpp", "tests/hotkey_tests.cpp", "tests/click_capture_tests.cpp",
    "src/desktop/local_output.hpp", "src/desktop/local_output.cpp", "tests/security_tests.cpp", "tests/tile_grid_tests.cpp", "tests/manual_seam_tests.cpp", "tests/scan_secrets.py", "tests/test_secret_scan.py", "tests/test_runtime_network_boundary.py", "src/desktop/image_storage.hpp", "tests/resource_tests.cpp", "tests/core_tests.cpp", "tests/image_tests.cpp", "tests/validate_project.py",
]
def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--version", action="version", version=VERSION)
    parser.add_argument("--output", type=Path, default=ROOT.parent / f"CapSnagit-v{VERSION}-source.zip")
    args = parser.parse_args()
    output = args.output.resolve()
    if output.exists():
        raise SystemExit("Refusing overwrite: choose a fresh archive path")
    output.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(output, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for rel in sorted(FILES):
            p = ROOT / rel
            if not p.is_file() or p.is_symlink():
                raise SystemExit(f"Invalid source file: {rel}")
            info = zipfile.ZipInfo(f"CapSnagit/{rel}", date_time=(2026, 12, 26, 0, 0, 0))
            info.create_system = 3
            info.external_attr = (0o100755 if rel == "scripts/test-core.sh" else 0o100644) << 16
            info.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(info, p.read_bytes(), compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
    with zipfile.ZipFile(output) as archive:
        assert archive.testzip() is None, "CRC failure"
        assert sorted(archive.namelist()) == sorted(f"CapSnagit/{rel}" for rel in FILES)
    print(f"{hashlib.sha256(output.read_bytes()).hexdigest()}  {output.name}")
if __name__ == "__main__":
    main()
