#!/usr/bin/env python3
"""Upload a release archive to VirusTotal v3, poll until complete, and print the report URL."""
import hashlib
import json
import os
import sys
import time
import urllib.request
import uuid


def main() -> int:
    if len(sys.argv) < 2:
        print("Usage: python tools/vt_scan.py <path-to-file>")
        return 2
    key = os.environ.get("VT_API_KEY", "").strip()
    if not key:
        print("ERROR: VT_API_KEY environment variable is not set.")
        return 2

    target = sys.argv[1]
    with open(target, "rb") as f:
        data = f.read()

    sha256 = hashlib.sha256(data).hexdigest()
    vt_url = f"https://www.virustotal.com/gui/file/{sha256}"
    filename = os.path.basename(target)

    boundary = uuid.uuid4().hex
    body = (
        f"--{boundary}\r\n"
        f'Content-Disposition: form-data; name="file"; filename="{filename}"\r\n'
        f"Content-Type: application/octet-stream\r\n\r\n"
    ).encode("utf-8") + data + f"\r\n--{boundary}--\r\n".encode("utf-8")

    req = urllib.request.Request(
        "https://www.virustotal.com/api/v3/files",
        data=body,
        headers={
            "x-apikey": key,
            "Content-Type": f"multipart/form-data; boundary={boundary}",
        },
        method="POST",
    )
    with urllib.request.urlopen(req, timeout=120) as resp:
        res = json.loads(resp.read().decode("utf-8"))
    aid = res["data"]["id"]
    print(f"[vt] Uploaded {filename} ({len(data)} bytes) -> {vt_url}")

    for attempt in range(40):
        time.sleep(10)
        areq = urllib.request.Request(
            f"https://www.virustotal.com/api/v3/analyses/{aid}",
            headers={"x-apikey": key},
        )
        with urllib.request.urlopen(areq, timeout=60) as aresp:
            ares = json.loads(aresp.read().decode("utf-8"))
        attrs = ares["data"]["attributes"]
        status = attrs.get("status")
        if status == "completed":
            stats = attrs.get("stats", {})
            mal = stats.get("malicious", 0)
            susp = stats.get("suspicious", 0)
            und = stats.get("undetected", 0)
            print(f"[vt] COMPLETED: malicious={mal}, suspicious={susp}, undetected={und}")
            print(f"[vt] Report URL: {vt_url}")
            if mal > 0 or susp > 0:
                for eng, detail in attrs.get("results", {}).items():
                    if detail.get("category") in ("malicious", "suspicious"):
                        print(f"[vt] FLAGGED: {eng}: {detail.get('result')}")
                return 1
            return 0
        print(f"[vt] poll {attempt + 1}: status={status}")

    print("[vt] TIMEOUT waiting for VirusTotal analysis")
    return 3


if __name__ == "__main__":
    raise SystemExit(main())
