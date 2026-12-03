"""Read the official STAR-PROJECT LFS batch endpoint and verify each binary by size and SHA-256."""
import argparse
import base64
from collections import Counter
from datetime import datetime, timezone
import hashlib
import http.client
import json
import os
from pathlib import Path
import re
import socket
import ssl
import subprocess
from urllib.error import HTTPError, URLError
from urllib.parse import urlsplit
from urllib.request import build_opener, HTTPRedirectHandler, Request


REPOSITORY = "https://github.com/zhanbo1208/STAR-PROJECT"
ENDPOINT = REPOSITORY + ".git/info/lfs/objects/batch"
EVIDENCE = "Docs/EnvironmentValidation/WindowsPhaseII/NativeEvidence.json"
MEDIA = "application/vnd.git-lfs+json"


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


OPENER = build_opener(NoRedirect())


def git(*args):
    return subprocess.check_output(["git", *args])


def inventory():
    revision = git("rev-parse", "HEAD").decode().strip()
    tracked = git("ls-tree", "-r", "-z", "--name-only", revision, "--", "Content").decode().split("\0")
    paths = {p for p in tracked if p.lower().endswith((".umap", ".uasset"))}
    entries = json.loads(git("lfs", "ls-files", "--json", "--include=Content/**", revision))["files"]
    pointers = {f["name"]: (f["oid"], f["size"]) for f in entries
                if f["oid_type"] == "sha256" and f["name"] in paths}
    if not paths or set(pointers) != paths:
        raise ValueError(f"Missing or invalid canonical LFS pointers: {sorted(paths - set(pointers))}")
    history = json.loads(git("show", f"{revision}:{EVIDENCE}"))["content_lfs"]["missing"]
    previous = {row["path"]: (row["sha256"], row["bytes"]) for row in history}
    mismatches = sorted(path for path in previous if previous[path] != pointers.get(path))
    if mismatches or len(previous) != len(history):
        raise ValueError(f"Historical records differ from current Git pointers: {mismatches}")
    return revision, [{"path": p, "oid": oid, "size": size, "in_historical_missing": p in previous}
                      for p, (oid, size) in sorted(pointers.items())]


def safe_message(text):
    """Remove URLs, transfer credentials and control characters from a server message."""
    text = re.sub(r"https?://\S+", "[URL]", str(text), flags=re.I)
    text = re.sub(r"(?i)\b(bearer|basic)\s+\S+|(?:github_pat_|gh[pousr]_)\S+", "[redacted]", text)
    return " ".join(text.split())[:360]


def failure(exc, scope):
    if isinstance(exc, HTTPError):
        status = exc.code
        with exc:
            data = exc.read(8192)
        try:
            message = safe_message(json.loads(data).get("message", ""))
        except (UnicodeError, ValueError, AttributeError):
            message = ""
        return {"status": f"{scope}_http_error", "http_status": status, "message": message}
    reason = getattr(exc, "reason", exc)
    if isinstance(reason, socket.gaierror):
        kind = "dns_error"
    elif isinstance(reason, (TimeoutError, socket.timeout)):
        kind = "timeout"
    elif isinstance(reason, ssl.SSLError):
        kind = "tls_error"
    else:
        kind = "transport_error"
    return {"status": f"{scope}_{kind}", "error_type": type(reason).__name__}


def batch(identities, token):
    body = {"operation": "download", "transfers": ["basic"], "hash_algo": "sha256",
            "objects": [{"oid": oid, "size": size} for oid, size in identities]}
    headers = {"Accept": MEDIA, "Content-Type": MEDIA}
    if token:
        credential = base64.b64encode(("x-access-token:" + token).encode()).decode()
        headers["Authorization"] = "Basic " + credential
    request = Request(ENDPOINT, data=json.dumps(body).encode(), headers=headers)
    try:
        with OPENER.open(request, timeout=25) as response:
            objects = json.load(response)["objects"]
    except (HTTPError, URLError, OSError, http.client.HTTPException) as exc:
        return {}, failure(exc, "batch")
    except (KeyError, ValueError, TypeError):
        return {}, {"status": "invalid_batch_response"}
    if not isinstance(objects, list) or any(not isinstance(o, dict) for o in objects):
        return {}, {"status": "invalid_batch_response"}
    lookup = {o.get("oid"): o for o in objects}
    if len(lookup) != len(objects):
        return {}, {"status": "duplicate_batch_response"}
    return lookup, None


def download(obj, oid, size):
    if obj is None or obj.get("oid") != oid or obj.get("size") != size:
        return {"status": "missing_or_mismatched_batch_response"}
    if "error" in obj:
        err = obj["error"]
        return {"status": "object_error", "code": err.get("code"), "message": safe_message(err.get("message", ""))}
    action = obj.get("actions", {}).get("download", {})
    href = action.get("href", "")
    url = urlsplit(href)
    if url.scheme != "https" or not url.hostname or url.username or url.password:
        return {"status": "invalid_download_action"}
    # Only the credentials supplied for this transfer are ever sent to the transfer service.
    headers = action.get("header", {})
    for _ in range(5):
        try:
            with OPENER.open(Request(href, headers=headers), timeout=30) as response:
                digest = hashlib.sha256()
                received = 0
                prefix = b""
                for chunk in iter(lambda: response.read(1 << 20), b""):
                    if not prefix:
                        prefix = chunk[:64]
                    digest.update(chunk)
                    received += len(chunk)
                    if received > size:
                        return {"status": "oversize_payload", "bytes_read_at_least": received}
                if prefix.startswith(b"version https://git-lfs.github.com/spec/"):
                    return {"status": "pointer_received", "actual_size": received}
                actual = digest.hexdigest()
                return {"status": "verified" if received == size and actual == oid else "payload_mismatch",
                        "actual_size": received, "actual_sha256": actual, "download_http_status": response.status}
        except HTTPError as exc:
            if exc.code in (301, 302, 303, 307, 308):
                with exc:
                    href = exc.headers.get("Location", "")
                redirect = urlsplit(href)
                if redirect.scheme != "https" or not redirect.hostname or redirect.username or redirect.password:
                    return {"status": "invalid_download_redirect"}
                headers = {}
                continue
            return failure(exc, "download")
        except (URLError, OSError, http.client.HTTPException) as exc:
            return failure(exc, "download")
    return {"status": "excessive_download_redirects"}


def verify_group(group, token):
    objects, error = batch(group, token)
    return {key: error or download(objects.get(key[0]), *key) for key in group}


def verify(rows, token):
    keys = list(dict.fromkeys((r["oid"], r["size"]) for r in sorted(rows, key=lambda r: not r["in_historical_missing"])))
    # Inspect one representative group, then process the rest in bounded batches.
    groups = [keys[:3]] + [keys[i:i + 30] for i in range(3, len(keys), 30)]
    results = {}
    for group in groups:
        if group:
            results.update(verify_group(group, token))
    # A second, fresh download request corroborates object-level loss independently of batch-level errors.
    failures = [k for k, r in results.items() if r["status"] == "object_error" and r["code"] in (404, 410)]
    for start in range(0, len(failures), 30):
        confirmation = verify_group(failures[start:start + 30], token)
        for key, retry in confirmation.items():
            first = results[key]
            if retry["status"] == "verified":
                results[key] = {**retry, "first_attempt": first}
            else:
                results[key] = {**first, "confirmation": retry}
    return [{**row, **results[(row["oid"], row["size"])]} for row in rows]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--inventory-only", action="store_true")
    args = parser.parse_args()
    revision, rows = inventory()
    token = os.environ.get("STAR_LFS_READ_TOKEN")
    tested = rows if args.inventory_only else verify(rows, token)
    counts = dict(Counter(row.get("status", "not_requested") for row in tested))
    report = {"revision": revision, "endpoint": ENDPOINT, "authenticated_request": bool(token),
              "utc": datetime.now(timezone.utc).isoformat(), "historical_missing": sum(r["in_historical_missing"] for r in rows),
              "counts": counts, "files": tested}
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"Revision {revision}, {len(rows)} paths, {report['historical_missing']} historical missing: {counts}", flush=True)
    for row in tested:
        if row.get("status") != "verified" and not args.inventory_only:
            print(json.dumps(row), flush=True)
    return int(not args.inventory_only and counts != {"verified": len(rows)})


if __name__ == "__main__":
    raise SystemExit(main())
