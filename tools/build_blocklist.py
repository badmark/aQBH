#!/usr/bin/env python3
"""
Compile hosts / domain blocklists into a compact, sorted 64-bit FNV-1a hash
binary for the aQBH (ads Quantum Black Hole) flash partition (0x1E0000, max 2 MB).

Usage:
  python3 tools/build_blocklist.py --output data/blocklist.bin
  python3 tools/build_blocklist.py --output data/blocklist.bin --flash /dev/ttyACM0
"""

import argparse
import os
import re
import struct
import subprocess
import sys
import urllib.request
import zlib

MAGIC = 0x4548424C  # "EHBL"
VERSION = 1
PARTITION_OFFSET = 0x2D0000
PARTITION_SIZE = 0x110000  # 1,088 KB (dual-OTA 4MB layout)
MAX_ENTRIES = (PARTITION_SIZE - 16) // 8  # 139,262

DEFAULT_SOURCES = [
    ("StevenBlack Unified Hosts", "https://raw.githubusercontent.com/StevenBlack/hosts/master/hosts"),
    ("OISD Small", "https://small.oisd.nl/domainswild2"),
]

DOMAIN_RE = re.compile(r"^(?:[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?\.)+[a-z]{2,63}$")

IGNORE_DOMAINS = {
    "localhost",
    "localhost.localdomain",
    "local",
    "broadcasthost",
    "ip6-localhost",
    "ip6-loopback",
    "ip6-localnet",
    "ip6-mcastprefix",
    "ip6-allnodes",
    "ip6-allrouters",
    "ip6-allhosts",
    "0.0.0.0",
}


def fnv1a_64(domain: str) -> int:
    h = 14695981039346656037
    for b in domain.lower().encode("ascii"):
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return h


def parse_lines(lines) -> set[str]:
    domains: set[str] = set()
    for raw in lines:
        line = raw.strip()
        if not line or line.startswith("#") or line.startswith("!"):
            continue
        # Strip inline comments
        if "#" in line:
            line = line.split("#", 1)[0].strip()
        if not line:
            continue

        # Handle hosts format: "0.0.0.0 example.com" or "127.0.0.1 example.com"
        parts = line.split()
        if len(parts) >= 2 and parts[0] in ("0.0.0.0", "127.0.0.1", "::", "::1"):
            candidate = parts[1]
        elif len(parts) == 1:
            candidate = parts[0]
        else:
            continue

        # Handle wildcard format (*.example.com or ||example.com^)
        candidate = candidate.lower().strip(".")
        if candidate.startswith("*."):
            candidate = candidate[2:]
        if candidate.startswith("||"):
            candidate = candidate[2:]
        if candidate.endswith("^"):
            candidate = candidate[:-1]

        if candidate in IGNORE_DOMAINS:
            continue
        if len(candidate) > 253 or not DOMAIN_RE.match(candidate):
            continue
        domains.add(candidate)
    return domains


def prune_subdomains(domains: set[str]) -> set[str]:
    """Remove subdomains whose parent domain is already blocked (since ESP-Hole matches parents)."""
    kept: set[str] = set()
    for d in domains:
        parts = d.split(".")
        covered = False
        for i in range(1, len(parts) - 1):
            parent = ".".join(parts[i:])
            if parent in domains:
                covered = True
                break
        if not covered:
            kept.add(d)
    return kept


def fetch_source(name: str, url: str) -> set[str]:
    print(f"Fetching {name} ({url})...", flush=True)
    req = urllib.request.Request(url, headers={"User-Agent": "aQBH-Blocklist-Builder/1.0"})
    with urllib.request.urlopen(req, timeout=30) as resp:
        text = resp.read().decode("utf-8", errors="ignore")
    parsed = parse_lines(text.splitlines())
    print(f"  -> parsed {len(parsed):,} domains from {name}", flush=True)
    return parsed


def main():
    parser = argparse.ArgumentParser(description="Build aQBH binary blocklist.")
    parser.add_argument("--output", default="data/blocklist.bin", help="Output binary file path")
    parser.add_argument("--input", action="append", default=[], help="Local hosts/domain list file(s) to include")
    parser.add_argument("--no-default", action="store_true", help="Do not fetch default online blocklists")
    parser.add_argument("--flash", metavar="PORT", help="Flash the generated binary to ESP32 via esptool")
    parser.add_argument("--chip", default="auto", help="ESP chip type for esptool (default: auto, e.g. esp32c3, esp32c6)")
    args = parser.parse_args()

    all_domains: set[str] = set()

    if not args.no_default:
        for name, url in DEFAULT_SOURCES:
            try:
                all_domains |= fetch_source(name, url)
            except Exception as e:
                print(f"Warning: failed to fetch {name}: {e}", file=sys.stderr)

    for path in args.input:
        with open(path, "r", encoding="utf-8", errors="ignore") as f:
            parsed = parse_lines(f)
            print(f"Loaded {len(parsed):,} domains from {path}")
            all_domains |= parsed

    if not all_domains:
        print("Error: no domains collected!", file=sys.stderr)
        sys.exit(1)

    print(f"Total unique raw domains: {len(all_domains):,}")
    pruned = prune_subdomains(all_domains)
    print(f"After parent-domain deduplication: {len(pruned):,} domains")

    hashes = sorted({fnv1a_64(d) for d in pruned})
    if len(hashes) > MAX_ENTRIES:
        print(f"Warning: truncating {len(hashes):,} entries to partition max {MAX_ENTRIES:,}")
        hashes = hashes[:MAX_ENTRIES]

    body = struct.pack(f"<{len(hashes)}Q", *hashes)
    crc = zlib.crc32(body) & 0xFFFFFFFF
    header = struct.pack("<IIII", MAGIC, VERSION, len(hashes), crc)

    os.makedirs(os.path.dirname(os.path.abspath(args.output)), exist_ok=True)
    with open(args.output, "wb") as f:
        f.write(header)
        f.write(body)

    size_kb = (len(header) + len(body)) / 1024.0
    print(f"Wrote {args.output}: {len(hashes):,} domains ({size_kb:.1f} KB, CRC32=0x{crc:08X})")

    if args.flash:
        cmd = [
            "esptool",
            "--chip", args.chip,
            "--port", args.flash,
            "--baud", "460800",
            "write-flash",
            hex(PARTITION_OFFSET),
            args.output,
        ]
        print("Flashing blocklist:", " ".join(cmd))
        subprocess.check_call(cmd)


if __name__ == "__main__":
    main()
