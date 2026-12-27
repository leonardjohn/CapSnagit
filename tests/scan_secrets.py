#!/usr/bin/env python3
"""Bounded signature scan of selected Git blobs; never print matched content.

Not an entropy scanner or exhaustive security audit. HEAD history is not all
remote refs. Scan staged content before publication; CI is a second check.
"""
import argparse
import re
import subprocess

PATTERNS = {
    "private-key": rb"-----BEGIN (?:RSA |EC |OPENSSH |DSA |ENCRYPTED )?PRIVATE KEY-----",
    "github-token": rb"gh[pousr]_[A-Za-z0-9]{30,}",
    "github-fine-grained": rb"github_pat_[A-Za-z0-9_]{40,}",
    "aws-access-key": rb"AKIA[0-9A-Z]{16}",
    "slack-token": rb"xox[baprs]-[A-Za-z0-9-]{20,}",
    "api-project-token": rb"sk-(?:proj|live)-[A-Za-z0-9_-]{24,}",
}
MAX_BLOB = 16 * 1024 * 1024
MAX_TOTAL = 128 * 1024 * 1024


def git(*args, data=None):
    return subprocess.run(["git", *args], input=data, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, check=True).stdout


def scan(history, staged):
    objects = set()
    if history:
        objects.update(git("rev-list", "--objects", "--no-object-names", "HEAD").splitlines())
    if staged:
        for line in git("ls-files", "-s", "-z").split(b"\0"):
            if not line:
                continue
            meta = line.split(b"\t", 1)[0].split()
            if len(meta) != 3 or meta[2] != b"0":
                raise ValueError("unmerged or invalid staged entry")
            if meta[0] != b"160000":
                objects.add(meta[1])
    if not objects:
        raise ValueError("no selected Git objects")
    request = b"".join(oid + b"\n" for oid in sorted(objects))
    info = git("cat-file", "--batch-check=%(objectname) %(objecttype) %(objectsize)", data=request)
    blobs = []
    total = 0
    for line in info.splitlines():
        fields = line.split()
        if len(fields) != 3:
            raise ValueError("missing or unreadable Git object")
        oid, kind, raw_size = fields
        if kind != b"blob":
            continue
        size = int(raw_size)
        total += size
        if size < 0 or size > MAX_BLOB or total > MAX_TOTAL:
            raise ValueError("source scan byte limit exceeded; manual audit required")
        blobs.append((oid, size))
    data = git("cat-file", "--batch", data=b"".join(oid+b"\n" for oid, _ in blobs))
    pos = 0
    findings = 0
    for oid, size in blobs:
        sep = data.find(b"\n", pos)
        if sep < 0 or data[pos:sep] != oid+b" blob "+str(size).encode():
            raise ValueError("Git blob framing mismatch")
        start, end = sep+1, sep+1+size
        if data[end:end+1] != b"\n":
            raise ValueError("incomplete Git blob")
        blob = data[start:end]
        for name, pattern in PATTERNS.items():
            if re.search(pattern, blob):
                print(f"FINDING: {name}; blob {oid.decode('ascii')} (content withheld)")
                findings += 1
        pos = end+1
    if pos != len(data):
        raise ValueError("unexpected Git blob data")
    print(f"Signature scan: {len(blobs)} unique blobs, {total} bytes, {findings} findings")
    return 1 if findings else 0


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--history", action="store_true", help="scan all reachable HEAD objects")
    parser.add_argument("--staged", action="store_true", help="scan complete index")
    args = parser.parse_args()
    if not args.history and not args.staged:
        parser.error("select --history and/or --staged")
    try:
        return scan(args.history, args.staged)
    except (ValueError, OSError, subprocess.CalledProcessError):
        print("FAIL: incomplete signature scan; inspect Git availability and byte bounds")
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
