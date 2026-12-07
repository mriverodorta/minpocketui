#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-only
# Copyright (C) 2026 Maikel Dorta
"""Source audit: blocks private or unsafe material from entering the repository.

  audit.py                      scan the working tree (tracked + untracked, not ignored)
  audit.py --staged             scan the index (git pre-commit hook)
  audit.py --commits REV...     scan the files added or changed by each commit in
                                `git rev-list REV...`, and the commit messages
                                (git pre-push hook, CI)
  audit.py --check-golden-sums  verify tests/golden/SHA256SUMS

What it blocks:
- credentials: private keys, cloud/API/GitHub tokens, password/secret/token assignments;
- environment, key, keystore and Wi-Fi configuration files; Wi-Fi SSID/PSK lines;
- personal data: absolute home-directory paths, e-mail addresses, IPv4 and MAC addresses;
- private workspace references and folders (developer workspace, journals, provisioning, design studies);
- images, disk/firmware images, archives, ROMs and save files; any binary that is not an approved synthetic
  golden image listed in tests/golden/SHA256SUMS; files over 1 MiB.

A finding cannot be silenced inline. If a rule is wrong, change the rule here in a reviewed commit.
Patterns are split into pieces so that this file does not match itself.
"""
import hashlib
import os
import re
import subprocess
import sys

MAX_BYTES = 1 << 20
GOLDEN_SUMS = "tests/golden/SHA256SUMS"
SKIP_DIRS = {".git", ".cache", "__pycache__"}

CONTENT_RULES = [
    ("private key", re.compile(r"-----BEGIN [A-Z ]*PRIVATE" r" KEY-----")),
    ("ssh public key", re.compile(r"\bssh-(?:rsa|ed25519|dss) AAAA")),
    ("GitHub token", re.compile(r"\b(?:gh[pousr]_[A-Za-z0-9]{30,}|github" r"_pat_[A-Za-z0-9_]{20,})")),
    ("AWS key", re.compile(r"\bAKIA[0-9A-Z]{16}\b")),
    ("Slack token", re.compile(r"\bxox[abprs]-[A-Za-z0-9-]{10,}")),
    ("API key", re.compile(r"\b(?:sk-" r"ant-|sk-[A-Za-z0-9]{32,}|AIza[0-9A-Za-z_-]{35})")),
    ("credential assignment", re.compile(
        r"(?i)\b(?:password|passwd|passphrase|secret|api[_-]?key|access[_-]?token|auth[_-]?token)\b"
        r"\s*[:=]\s*['\"]?[^\s'\"<>{}()$]{4,}")),
    ("Wi-Fi configuration", re.compile(r"(?im)^\s*(?:ssid|psk|wpa_pass" r"phrase|sae_password)\s*=")),
    ("home-directory path", re.compile(r"(?:/Us" r"ers/|/ho" r"me/[a-z][a-z0-9_-]*/|[A-Za-z]:\\\\?Us" r"ers\\)")),
    ("private workspace reference", re.compile(
        r"(?i)\b(?:local" r"dev|side-session" r"-notes|provision" r"ing/|sc\.fr" r"\.env|KNOWN" r"-GOOD\.md)")),
    ("e-mail address", re.compile(r"\b[A-Za-z0-9._%+-]+@(?!example\.(?:com|org)\b)[A-Za-z0-9-]+(?:\.[A-Za-z0-9-]+)*"
                                  r"\.[A-Za-z]{2,}\b")),
    ("MAC address", re.compile(r"(?i)\b(?:[0-9a-f]{2}:){5}[0-9a-f]{2}\b")),
]
IPV4 = re.compile(r"(?<![\w.])(\d{1,3})\.(\d{1,3})\.(\d{1,3})\.(\d{1,3})(?![\w.])")
IPV4_ALLOWED = {"0.0.0.0", "127.0.0.1", "255.255.255.255"}
EMAIL_ALLOWED = re.compile(r"(?i)^(?:[0-9]+\+)?[a-z0-9-]+@users\.noreply\.github\.com$|^noreply@github\.com$")

BLOCKED_NAMES = [
    ("environment file", re.compile(r"(?:^|/)\.env(?:\.[^/]*)?$|\.env$")),
    ("key or certificate", re.compile(r"(?i)\.(?:pem|key|p12|pfx|jks|keystore|kdbx|gpg|asc|der|crt)$")),
    ("ssh key", re.compile(r"(?:^|/)id_(?:rsa|dsa|ecdsa|ed25519)(?:\.pub)?$")),
    ("Wi-Fi configuration", re.compile(r"(?i)(?:^|/)wpa_supplicant[^/]*\.conf$|\.nmconnection$")),
    ("image file", re.compile(r"(?i)\.(?:png|jpe?g|gif|bmp|webp|heic|tiff?|ico|psd|ase|aseprite|ppm|pgm|pbm|qoi)$")),
    ("disk/firmware image or archive", re.compile(
        r"(?i)\.(?:img|fit|iso|dtb|itb|squashfs|ext4|bin|elf|so|dylib|a|o|zip|7z|rar|gz|xz|zst|bz2|tar|tgz)$")),
    ("ROM or save file", re.compile(
        r"(?i)\.(?:gba|gbc|gb|nes|fds|sfc|smc|n64|z64|v64|nds|3ds|gen|sms|gg|pce|chd|cue|pbp|cso|rvz|wbfs|srm|sav|"
        r"state\d*|mcd|mcr)$")),
    ("private folder", re.compile(
        r"(?i)(?:^|/)(?:local" r"dev|journal|provision" r"ing|design|resources|original|screenshots|captures)/")),
]


def git(*args, binary=False):
    out = subprocess.run(["git", *args], check=True, capture_output=True).stdout
    return out if binary else out.decode("utf-8", "replace")


def in_git():
    try:
        return subprocess.run(["git", "rev-parse", "--is-inside-work-tree"], capture_output=True).returncode == 0
    except FileNotFoundError:
        return False


def golden_sums(reader):
    try:
        text = reader(GOLDEN_SUMS)
    except (OSError, subprocess.CalledProcessError, KeyError):
        return {}
    if text is None:
        return {}
    sums = {}
    for line in text.decode("utf-8", "replace").splitlines():
        parts = line.split()
        if len(parts) == 2 and re.fullmatch(r"[0-9a-f]{64}", parts[0]):
            sums["tests/golden/" + parts[1].lstrip("*")] = parts[0]
    return sums


TRAILER = re.compile(r"(?im)^(?:Signed-off-by|Co-authored-by|Reviewed-by|Acked-by|Tested-by): [^\n]*$")


def scan_text(label, text, findings, message=False):
    trailers = [m.span() for m in TRAILER.finditer(text)] if message else []
    for name, pattern in CONTENT_RULES:
        for match in pattern.finditer(text):
            if name == "e-mail address" and (EMAIL_ALLOWED.match(match.group(0)) or
                                             any(a <= match.start() < b for a, b in trailers)):
                continue
            line = text.count("\n", 0, match.start()) + 1
            findings.append(f"{label}:{line}: {name}")
    for match in IPV4.finditer(text):
        octets = [int(g) for g in match.groups()]
        if all(o <= 255 for o in octets) and match.group(0) not in IPV4_ALLOWED:
            line = text.count("\n", 0, match.start()) + 1
            findings.append(f"{label}:{line}: IPv4 address")


def scan_file(path, data, sums, findings):
    approved = path in sums and hashlib.sha256(data).hexdigest() == sums[path]
    for name, pattern in BLOCKED_NAMES:
        if pattern.search(path) and not (approved and name == "image file"):
            findings.append(f"{path}: {name}")
    if len(data) > MAX_BYTES:
        findings.append(f"{path}: larger than {MAX_BYTES} bytes")
    if b"\0" in data[:8192]:
        if not approved:
            findings.append(f"{path}: binary file not listed in {GOLDEN_SUMS}")
        return
    if approved:  # a reviewed golden image without zero bytes: its pixels are not text
        return
    scan_text(path, data.decode("utf-8", "replace"), findings)


def worktree_files():
    if in_git():
        names = git("ls-files", "-z", "--cached", "--others", "--exclude-standard").split("\0")
        return sorted({n for n in names if n and os.path.isfile(n)})
    result = []
    for root, dirs, files in os.walk("."):
        dirs[:] = [d for d in dirs if d not in SKIP_DIRS and not d.startswith("build")]
        result.extend(os.path.relpath(os.path.join(root, f)) for f in files)
    return sorted(result)


def read_disk(path):
    with open(path, "rb") as handle:
        return handle.read()


def audit_worktree(findings):
    files = worktree_files()
    sums = golden_sums(read_disk)
    for path in files:
        scan_file(path, read_disk(path), sums, findings)
    return len(files)


def audit_index(findings):
    entries = {}
    for line in git("ls-files", "-s", "-z").split("\0"):
        if line:
            meta, path = line.split("\t", 1)
            entries[path] = meta.split()[1]
    blob = lambda path: git("cat-file", "blob", entries[path], binary=True) if path in entries else None
    sums = golden_sums(blob)
    for path in sorted(entries):
        scan_file(path, blob(path), sums, findings)
    return len(entries)


def audit_commits(revs, findings):
    commits = [c for c in git("rev-list", *revs).split() if c]
    for commit in commits:
        scan_text(f"commit {commit[:12]} message", git("log", "-1", "--format=%B", commit), findings,
                  message=True)
        tree_blob = lambda path, c=commit: git("cat-file", "blob", f"{c}:{path}", binary=True)
        sums = {}
        try:
            sums = golden_sums(tree_blob)
        except subprocess.CalledProcessError:
            pass
        raw = git("diff-tree", "--root", "-r", "-z", "--no-commit-id", "--diff-filter=ACMRT", commit)
        fields = [f for f in raw.split("\0")]
        i = 0
        while i < len(fields) - 1:
            meta = fields[i]
            if not meta.startswith(":"):
                i += 1
                continue
            status = meta.split()[-1]
            path = fields[i + 2] if status[0] in "RC" else fields[i + 1]
            i += 3 if status[0] in "RC" else 2
            blob_id = meta.split()[3]
            if meta.split()[1] == "160000":
                continue
            scan_file(path, git("cat-file", "blob", blob_id, binary=True), sums, findings)
    return len(commits)


def check_golden_sums():
    sums = golden_sums(read_disk)
    errors = []
    for path, digest in sums.items():
        if not os.path.isfile(path):
            errors.append(f"{path}: listed but missing")
        elif hashlib.sha256(read_disk(path)).hexdigest() != digest:
            errors.append(f"{path}: SHA-256 differs from {GOLDEN_SUMS}")
    for name in os.listdir("tests/golden"):
        path = "tests/golden/" + name
        if name not in ("SHA256SUMS", "README.md") and path not in sums:
            errors.append(f"{path}: not listed in {GOLDEN_SUMS}")
    for error in errors:
        print("audit: " + error, file=sys.stderr)
    if not errors:
        print(f"audit: {len(sums)} golden image(s) match {GOLDEN_SUMS}")
    return 1 if errors else 0


def main(argv):
    findings = []
    if argv[1:2] == ["--check-golden-sums"]:
        return check_golden_sums()
    if argv[1:2] == ["--staged"]:
        what, count = "staged files", audit_index(findings)
    elif argv[1:2] == ["--commits"] and len(argv) > 2:
        what, count = "commits", audit_commits(argv[2:], findings)
    elif len(argv) == 1:
        what, count = "files", audit_worktree(findings)
    else:
        sys.exit(__doc__)
    if findings:
        print("audit: BLOCKED. Private or unsafe material found:", file=sys.stderr)
        for finding in findings:
            print("  " + finding, file=sys.stderr)
        return 1
    print(f"audit: OK ({count} {what})")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
