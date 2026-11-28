#!/usr/bin/env python3
"""Public release metadata, deliberately separate from reviewed byte/device evidence."""
from __future__ import annotations

import argparse
import html
import json
import re
from datetime import date, datetime, timezone
from pathlib import Path
from urllib.request import Request, urlopen

ROOT = Path(__file__).resolve().parents[1]
SNAPSHOT = ROOT / "site/native-reader-releases.json"
REPO = "https://github.com/VrUaCom/DMC-Native-Reader"
API = "https://api.github.com/repos/VrUaCom/DMC-Native-Reader/releases"
SCHEMA = "dmc-native-reader.public-release-inventory.v1"
TAG = re.compile(r"(android|windows|linux|ios|macos)-[A-Za-z0-9_.-]+")
NAME = re.compile(r"[A-Za-z0-9_.-]+\.(apk|zip|ipa|tar\.gz|appimage|dmg|pkg)", re.I)
DIGEST = re.compile(r"[a-f0-9]{64}")
PLATFORMS = {"android": "Android", "windows": "Windows", "linux": "Linux", "ios": "iOS", "macos": "macOS"}


def _require(ok, message):
    if not ok:
        raise ValueError("Native Reader inventory: " + message)


def validate(data):
    _require(isinstance(data, dict) and data.get("schema") == SCHEMA, "wrong schema")
    date.fromisoformat(data["checked_on"])
    rows = data.get("releases")
    _require(isinstance(rows, list) and rows, "empty releases")
    tags = set()
    for row in rows:
        tag = row["tag"]
        _require(isinstance(tag, str) and TAG.fullmatch(tag) and tag not in tags, "invalid or duplicate tag")
        tags.add(tag)
        _require(isinstance(row["published_at"], str) and re.fullmatch(r"\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}Z", row["published_at"]), "invalid publication timestamp")
        datetime.fromisoformat(row["published_at"].replace("Z", "+00:00"))
        _require(type(row["prerelease"]) is bool, "invalid prerelease flag")
        assets = row["assets"]
        _require(isinstance(assets, list) and assets, "missing packages")
        names = set()
        for asset in assets:
            name = asset["name"]
            _require(isinstance(name, str) and NAME.fullmatch(name) and name not in names, "invalid or duplicate asset name")
            names.add(name)
            _require(type(asset["size_bytes"]) is int and asset["size_bytes"] > 0, "invalid asset size")
            digest = asset["sha256"]
            _require(digest is None or isinstance(digest, str) and DIGEST.fullmatch(digest), "invalid reported digest")
    return data


def normalize(raw, checked_on):
    rows = []
    for release in raw:
        tag = release.get("tag_name")
        if release.get("draft") or not isinstance(tag, str) or not TAG.fullmatch(tag):
            continue
        assets = []
        for asset in release.get("assets", []):
            name = asset.get("name")
            if asset.get("state") != "uploaded" or not isinstance(name, str) or not NAME.fullmatch(name):
                continue
            _require(asset.get("browser_download_url") == REPO + "/releases/download/" + tag + "/" + name, "unexpected asset URL")
            digest = asset.get("digest")
            sha = digest[7:] if isinstance(digest, str) and digest.startswith("sha256:") and DIGEST.fullmatch(digest[7:]) else None
            assets.append({"name": name, "size_bytes": asset["size"], "sha256": sha})
        if assets:
            rows.append({"tag": tag, "published_at": release["published_at"], "prerelease": release["prerelease"], "assets": sorted(assets, key=lambda a: a["name"])})
    rows.sort(key=lambda row: (row["published_at"], row["tag"]), reverse=True)
    return validate({"schema": SCHEMA, "checked_on": checked_on, "releases": rows})


def refresh(path=SNAPSHOT):
    raw = []
    for page in range(1, 11):
        request = Request(API + f"?per_page=100&page={page}", headers={"Accept": "application/vnd.github+json", "User-Agent": "DMC-Native-Reader-release-inventory"})
        with urlopen(request, timeout=30) as response:
            batch = json.load(response)
        _require(isinstance(batch, list), "API returned non-list")
        raw.extend(batch)
        if len(batch) < 100:
            break
    else:
        raise ValueError("release pagination limit exceeded")
    data = normalize(raw, datetime.now(timezone.utc).date().isoformat())
    temp = path.with_suffix(".tmp")
    temp.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    temp.replace(path)
    return data


def load(path=SNAPSHOT):
    return validate(json.loads(path.read_text(encoding="utf-8")))


def latest(data):
    rows = {}
    for row in sorted(data["releases"], key=lambda item: (item["published_at"], item["tag"]), reverse=True):
        platform = TAG.fullmatch(row["tag"]).group(1)
        rows.setdefault(platform, row)
    return rows


def inventory_html(data):
    def e(value):
        return html.escape(str(value), quote=True)
    cards = []
    rows = latest(data)
    for platform, label in PLATFORMS.items():
        row = rows.get(platform)
        if row is None:
            cards.append(f'<article class="download-card"><h3>{label}</h3><p>No recognized package-bearing tag in this inventory.</p></article>')
            continue
        tag = row["tag"]
        boundary = "Review the release notes; publication is not runtime acceptance."
        if platform == "ios" and "unsigned" in tag:
            boundary = "Unsigned developer artifact; signing is required."
        elif tag == "android-v151-1.0.124":
            boundary = "Debug/device-test APK; emulator checked in release notes, physical-phone acceptance not established."
        elif "preview" in tag:
            boundary = "Technical preview; feature parity is not established."
        elif row["prerelease"]:
            boundary = "GitHub prerelease; review the stated limitations."
        assets = []
        for asset in row["assets"]:
            digest = asset["sha256"] or "Not provided by GitHub"
            assets.append(f'<li><code>{e(asset["name"])}</code> ({asset["size_bytes"]:,} bytes)<br>GitHub-reported SHA-256: <code>{e(digest)}</code></li>')
        cards.append(f'<article class="download-card"><h3>{label}</h3><p><strong>{e(tag)}</strong> · {e(row["published_at"][:10])}</p><p>{e(boundary)}</p><ul>{"".join(assets)}</ul><a class="download-action" href="{REPO}/releases/tag/{e(tag)}">Open release and download files →</a></article>')
    return ('<section class="release-picker" id="public-release-inventory"><h2>Latest published packages by platform</h2>'
            f'<p>GitHub metadata checked <time datetime="{e(data["checked_on"])}">{e(data["checked_on"])}</time>. '
            'Dates, sizes and reported digests describe the published listing, not independently downloaded bytes, source identity or device validation. Multiple package files remain distinct.</p>'
            '<div class="download-grid">' + "".join(cards) + '</div>'
            f'<p><a href="{REPO}/releases">All releases and complete release notes →</a></p></section>')


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--refresh", action="store_true", required=True)
    parser.parse_args()
    print(f"Refreshed {len(refresh()['releases'])} published release records.")
