#!/usr/bin/env python3
"""Static guard against direct network-client APIs in the local-only app."""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
SOURCE_ROOTS = (ROOT / "src" / "core", ROOT / "src" / "desktop")
EXTENSIONS = {".cpp", ".hpp", ".h", ".mm", ".cc", ".cxx"}
FORBIDDEN = (
    ("Qt Network module include", re.compile(r'^\\s*#\\s*include\\s*[<"]QtNetwork/', re.MULTILINE)),
    ("Qt network manager/reply", re.compile(r"\\bQNetwork(?:AccessManager|Reply|Request|CookieJar|Configuration)\\b")),
    ("Qt socket/websocket", re.compile(r"\\b(?:QTcpSocket|QUdpSocket|QSslSocket|QWebSocket)\\b")),
    ("Qt WebEngine", re.compile(r"\\bQWebEngine[A-Za-z0-9_]*\\b")),
    ("Apple network session", re.compile(r"\\b(?:NSURLSession|URLSession|CFNetwork)\\b")),
    ("Windows HTTP client", re.compile(r"\\b(?:WinHttp[A-Za-z0-9_]*|InternetOpen[A-Za-z0-9_]*)\\b")),
    ("libcurl client", re.compile(r"\\bcurl_easy_[A-Za-z0-9_]*\\b")),
)

files = sorted(path for root in SOURCE_ROOTS for path in root.rglob("*")
               if path.is_file() and path.suffix in EXTENSIONS)
if not files:
    print("FAIL: no application source files found", file=sys.stderr)
    raise SystemExit(2)

findings = []
for path in files:
    text = path.read_text(encoding="utf-8", errors="replace")
    for label, pattern in FORBIDDEN:
        for match in pattern.finditer(text):
            line = text.count("\\n", 0, match.start()) + 1
            findings.append(f"{path.relative_to(ROOT)}:{line}: {label}")

cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
if re.search(r"\\bQt6::Network\\b|find_package\\s*\\(\\s*Qt6[^)]*\\bNetwork\\b",
             cmake, re.IGNORECASE | re.DOTALL):
    findings.append("CMakeLists.txt: Qt Network dependency")

if findings:
    print("FAIL: direct network-client API boundary violations:")
    print("\\n".join(findings))
    raise SystemExit(1)

print(f"PASS: checked {len(files)} application source files; no direct network-client APIs or Qt Network link")
