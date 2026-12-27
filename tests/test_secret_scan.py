#!/usr/bin/env python3
"""Synthetic isolated fixture: verify detection without printing token contents."""
import pathlib
import subprocess
import sys
import tempfile

SCANNER = pathlib.Path(__file__).with_name("scan_secrets.py").resolve()
with tempfile.TemporaryDirectory() as tmp:
    def git(*args):
        subprocess.run(["git", *args], cwd=tmp, check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    def scan(*args):
        return subprocess.run([sys.executable, str(SCANNER), *args], cwd=tmp,
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    git("init", "-q")
    git("config", "commit.gpgsign", "false")
    git("config", "user.name", "Synthetic fixture")
    git("config", "user.email", "fixture@example.invalid")
    f = pathlib.Path(tmp) / "test.txt"
    f.write_text("safe fixture\n", encoding="utf-8")
    git("add", "test.txt")
    git("commit", "-qm", "safe fixture")
    assert scan("--history", "--staged").returncode == 0
    token = "gh" + "p_" + "A"*36
    f.write_text(token, encoding="utf-8")
    git("add", "test.txt")
    r = scan("--staged")
    assert r.returncode == 1 and b"FINDING" in r.stdout and token.encode() not in r.stdout+r.stderr
    git("commit", "-qm", "synthetic token")
    f.write_text("safe again", encoding="utf-8")
    git("add", "test.txt")
    git("commit", "-qm", "remove synthetic token")
    assert scan("--staged").returncode == 0
    r = scan("--history")
    assert r.returncode == 1 and token.encode() not in r.stdout+r.stderr
print("PASS: safe index/history, synthetic staged token detection, removed historical token detection, content withheld")
