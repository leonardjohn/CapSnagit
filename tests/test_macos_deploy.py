#!/usr/bin/env python3
"""Portable fixture for the CI packaging filter; actual macdeployqt is tested in macOS CI."""
import contextlib
import io
import runpy
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

deploy = runpy.run_path(str(Path(__file__).resolve().parents[1] / "scripts/deploy-macos.py"))["deploy"]


class DeployTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        root = Path(self.temp.name)
        self.plugins = root / "sdk" / "plugins"
        self.sql = self.plugins / "sqldrivers"
        self.sql.mkdir(parents=True)
        self.originals = ["libqsqlite.dylib", "libqsqlmimer.dylib", "libqsqlodbc.dylib", "libqsqlpsql.dylib"]
        for name in self.originals:
            (self.sql / name).write_text(name)
        self.bundle = root / "stage" / "CapSnagit.app"
        self.bundle.mkdir(parents=True)

    def complete(self, args, **kwargs):
        self.assertEqual(args, ["macdeployqt", str(self.bundle), "-verbose=1"])
        self.assertEqual([p.name for p in self.sql.iterdir()], ["libqsqlite.dylib"])
        out = self.bundle / "Contents" / "PlugIns"
        (out / "sqldrivers").mkdir(parents=True)
        (out / "platforms").mkdir()
        (out / "sqldrivers" / "libqsqlite.dylib").write_text("sqlite")
        (out / "platforms" / "libqcocoa.dylib").write_text("cocoa")
        return subprocess.CompletedProcess(args, 0, "deployed\n")

    def assert_restored(self):
        self.assertEqual(sorted(p.name for p in self.sql.iterdir()), sorted(self.originals))
        for name in self.originals:
            self.assertEqual((self.sql / name).read_text(), name)
        self.assertFalse(list(self.plugins.parent.glob("capsnagit-driver-hold-*")))

    def test_success(self):
        with patch("subprocess.run", side_effect=self.complete), contextlib.redirect_stdout(io.StringIO()):
            deploy(self.bundle, self.plugins, "macdeployqt")
        self.assert_restored()

    def test_nonfatal_error_is_failure(self):
        def error(args, **kwargs):
            result = self.complete(args, **kwargs)
            result.stdout = "ERROR: missing dependency\n"
            return result
        with patch("subprocess.run", side_effect=error), contextlib.redirect_stdout(io.StringIO()):
            with self.assertRaisesRegex(RuntimeError, "package withheld"):
                deploy(self.bundle, self.plugins, "macdeployqt")
        self.assert_restored()

    def test_exception_restores_sdk(self):
        with patch("subprocess.run", side_effect=OSError("fixture")):
            with self.assertRaises(OSError):
                deploy(self.bundle, self.plugins, "macdeployqt")
        self.assert_restored()

    def test_missing_plugin_refused(self):
        with patch("subprocess.run", return_value=subprocess.CompletedProcess([], 0, "")):
            with self.assertRaisesRegex(RuntimeError, "only SQLite"):
                deploy(self.bundle, self.plugins, "macdeployqt")
        self.assert_restored()

    def test_unwanted_deployed_driver_refused(self):
        def extra(args, **kwargs):
            result = self.complete(args, **kwargs)
            (self.bundle / "Contents/PlugIns/sqldrivers/libqsqlpsql.dylib").write_text("extra")
            return result
        with patch("subprocess.run", side_effect=extra), contextlib.redirect_stdout(io.StringIO()):
            with self.assertRaisesRegex(RuntimeError, "only SQLite"):
                deploy(self.bundle, self.plugins, "macdeployqt")
        self.assert_restored()


if __name__ == "__main__":
    unittest.main()
