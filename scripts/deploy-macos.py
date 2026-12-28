#!/usr/bin/env python3
"""Deploy the Qt app with its only required SQL driver (SQLite).
The disposable CI SDK is temporarily filtered; every moved file is restored.
"""
import argparse
import re
import shutil
import subprocess
import tempfile
from pathlib import Path

SQLITE = "libqsqlite.dylib"


def deploy(bundle, plugins, tool):
    bundle = Path(bundle)
    plugins = Path(plugins)
    sql = plugins / "sqldrivers"
    if not bundle.is_dir() or bundle.suffix != ".app" or not (sql / SQLITE).is_file():
        raise RuntimeError("Missing app bundle or Qt SDK SQLite driver")
    # Same filesystem as the SDK, outside its plugin search directory.
    holding = Path(tempfile.mkdtemp(prefix="capsnagit-driver-hold-", dir=plugins.parent))
    moved = []
    try:
        for driver in sorted(sql.glob("*.dylib")):
            if driver.name == SQLITE:
                continue
            if not driver.is_file():
                raise RuntimeError(f"Unexpected SQL driver entry: {driver.name}")
            driver.rename(holding / driver.name)
            moved.append(driver.name)
        result = subprocess.run(
            [str(tool), str(bundle), "-verbose=1"], text=True,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False,
        )
        print(result.stdout, end="", flush=True)
        if result.returncode or re.search(r"^\s*ERROR:", result.stdout, re.MULTILINE | re.IGNORECASE):
            raise RuntimeError("macdeployqt reported an error; package withheld")
        deployed = bundle / "Contents" / "PlugIns"
        sql_names = sorted(p.name for p in (deployed / "sqldrivers").glob("*.dylib"))
        if sql_names != [SQLITE] or not (deployed / "sqldrivers" / SQLITE).is_file():
            raise RuntimeError("Deployed SQL drivers must contain only SQLite")
        if not (deployed / "platforms" / "libqcocoa.dylib").is_file():
            raise RuntimeError("Missing macOS platform plugin")
        print("PASS: deployed Cocoa platform and SQLite only; no macdeployqt errors")
    finally:
        for name in moved:
            source = holding / name
            target = sql / name
            if target.exists() or target.is_symlink():
                raise RuntimeError(f"Refusing to overwrite SDK driver during restoration; held at {source}")
            source.rename(target)
        holding.rmdir()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("bundle", type=Path)
    args = parser.parse_args()
    qmake = shutil.which("qmake")
    tool = shutil.which("macdeployqt")
    if not qmake or not tool:
        raise SystemExit("Matching Qt SDK deployment tools required")
    plugins = subprocess.check_output([qmake, "-query", "QT_INSTALL_PLUGINS"], text=True).strip()
    if not plugins or not Path(plugins).is_absolute():
        raise SystemExit("Qt SDK plugin directory unavailable")
    deploy(args.bundle, plugins, tool)


if __name__ == "__main__":
    main()
