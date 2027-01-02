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
    signatures = {
        "private-key": "-----BEGIN " + "PRIVATE KEY-----",
        "github-token": "gh" + "p_" + "A"*36,
        "github-fine-grained": "github_pat_" + "B"*40,
        "aws-access-key": "AKIA" + "C"*16,
        "slack-token": "xoxb-" + "D"*20,
        "api-project-token": "sk-proj-" + "E"*24,
    }
    payload = "\\n".join(signatures.values())
    f.write_text(payload, encoding="utf-8")
    git("add", "test.txt")
    r = scan("--staged")
    output = r.stdout + r.stderr
    assert r.returncode == 1 and all(name.encode() in output for name in signatures)
    assert all(value.encode() not in output for value in signatures.values())
    git("commit", "-qm", "synthetic signature families")
    f.write_text("safe again", encoding="utf-8")
    git("add", "test.txt")
    git("commit", "-qm", "remove synthetic signatures")
    assert scan("--staged").returncode == 0
    r = scan("--history")
    output = r.stdout + r.stderr
    assert r.returncode == 1 and all(name.encode() in output for name in signatures)
    assert all(value.encode() not in output for value in signatures.values())
print("PASS: all six synthetic signature families detected in staged/history blobs; removed findings remain detectable; content withheld")
