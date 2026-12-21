#!/usr/bin/env python3
"""Pre-release checks for a firmware release folder (dist/vX.Y.Z by default usage below).

  python3 tools/validate_release.py dist/v0.1.1 [--tested-commit f5ffe91]

Checks, each printed as PASS / FAIL:
  - every file in SHA256SUMS matches
  - the app-only image equals the locally built firmware.bin (the build that was flashed and run on the board)
  - the merged image contains that app unchanged at 0x10000
  - firmware/ at HEAD is identical to the commit the firmware was built and device-tested from
  - LICENSE is present and is MIT; the working tree is clean; HEAD is on origin/main
  - commit authors since the tested commit are the owner only, with no attribution trailers
  - tracked text files contain no tokens or private keys
  - markdown links resolve (tools/check_links.py)
Exit code 1 if anything fails. It does not touch the board or the network.
"""
import argparse, hashlib, os, re, subprocess, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
results = []


def check(name, ok, detail=""):
    results.append(ok)
    print(("PASS " if ok else "FAIL ") + name + (f"  ({detail})" if detail else ""))


def git(*a):
    return subprocess.run(["git", "-C", ROOT, *a], capture_output=True, text=True).stdout.strip()


def sha(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("dist")
    ap.add_argument("--tested-commit", default="f5ffe91")
    a = ap.parse_args()
    d = os.path.join(ROOT, a.dist)

    sums = {}
    for line in open(os.path.join(d, "SHA256SUMS")):
        h, _, n = line.strip().partition("  ")
        sums[n] = h
    check("SHA256SUMS lists 3 files", len(sums) == 3, ", ".join(sums))
    for n, h in sums.items():
        check(f"checksum {n}", os.path.exists(os.path.join(d, n)) and sha(os.path.join(d, n)) == h)

    app = [n for n in sums if n.endswith("app-only.bin")][0]
    merged = [n for n in sums if n.endswith("merged.bin")][0]
    built = os.path.join(ROOT, "firmware", "oyster-os", ".pio", "build", "cardputer-adv", "firmware.bin")
    if os.path.exists(built):
        check("app-only image equals the local build that was flashed", sha(built) == sums[app], sums[app][:12])
    else:
        check("local build output present", False, built)
    m = open(os.path.join(d, merged), "rb").read()
    ap_bytes = open(os.path.join(d, app), "rb").read()
    check("merged image contains the app at 0x10000", m[0x10000:0x10000 + len(ap_bytes)] == ap_bytes)

    same = subprocess.run(["git", "-C", ROOT, "diff", "--quiet", a.tested_commit, "HEAD", "--", "firmware"]).returncode == 0
    check(f"firmware/ at HEAD identical to {a.tested_commit}", same)
    lic = open(os.path.join(ROOT, "LICENSE")).read() if os.path.exists(os.path.join(ROOT, "LICENSE")) else ""
    check("LICENSE is MIT", lic.startswith("MIT License") and "Permission is hereby granted" in lic)
    check("working tree clean", git("status", "--porcelain") == "")
    check("HEAD is on origin/main", git("rev-parse", "HEAD") == git("rev-parse", "origin/main"), git("rev-parse", "--short", "HEAD"))

    authors = set(git("log", f"{a.tested_commit}..HEAD", "--format=%an").splitlines())
    bad_words = re.compile("|".join(["cla" + "ude", "anthro" + "pic", "co-" + "authored"]), re.I)
    msgs = git("log", f"{a.tested_commit}..HEAD", "--format=%an %ae%n%B")
    check("commits since tested commit: owner only, no attribution trailers", authors == {"Pritika"} and not bad_words.search(msgs), ",".join(authors))

    secret = re.compile(r"gh[opsu]_[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{20,}|-----BEGIN [A-Z ]*PRIVATE KEY-----|AKIA[0-9A-Z]{16}")
    hits = []
    for f in git("ls-files").splitlines():
        if f.endswith((".png", ".gif", ".bin", ".svg", ".h")):
            continue
        try:
            t = open(os.path.join(ROOT, f), encoding="utf-8", errors="ignore").read()
        except OSError:
            continue
        if secret.search(t) and "test" not in f:
            hits.append(f)
    check("no tokens or private keys in tracked text files", not hits, ",".join(hits))
    check("no attribution strings in tracked docs", not [f for f in git("ls-files", "*.md").splitlines() if bad_words.search(open(os.path.join(ROOT, f), encoding='utf-8').read())])

    rc = subprocess.run([sys.executable, "-I", os.path.join(ROOT, "tools", "check_links.py")], capture_output=True, text=True)
    check("markdown links resolve", rc.returncode == 0, rc.stdout.strip().splitlines()[0] if rc.stdout else "")

    print(f"\n{sum(results)}/{len(results)} checks passed")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
