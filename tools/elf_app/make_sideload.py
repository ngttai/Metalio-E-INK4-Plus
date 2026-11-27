#!/usr/bin/env python3
"""Package a built ELF app for manual install on the SD card (no App Store server).

Writes <out>/<installed-name>/manifest.json and <installed-name>.elf. Copy that
folder to metalio/e-ink/apps/ on the card; the device scan accepts it when the
manifest passes the same checks as a store install (app_store.cc Parse) and the
ELF size/SHA-256 match.

  python3 tools/elf_app/make_sideload.py tools/elf_app/calculator/calculator.elf \
      --app-id calculator --name 计算器 --name-en Calculator --version 1.0.0 -o out/
"""
import argparse, hashlib, json, re, shutil
from pathlib import Path


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("elf", type=Path)
    ap.add_argument("--app-id", required=True, help="lowercase id: [a-z][a-z0-9_-]{0,47}")
    ap.add_argument("--name", required=True, help="Chinese name")
    ap.add_argument("--name-en", required=True)
    ap.add_argument("--installed-name", help="folder/ELF name on the card (default: --name-en)")
    ap.add_argument("--version", default="1.0.0")
    ap.add_argument("--description", default="")
    ap.add_argument("--description-en", default="")
    ap.add_argument("-o", "--out", type=Path, required=True)
    a = ap.parse_args()

    if not re.fullmatch(r"[a-z][a-z0-9_-]{0,47}", a.app_id):
        raise SystemExit("bad --app-id")
    if not re.fullmatch(r"(0|[1-9]\d{0,5})\.(0|[1-9]\d{0,5})\.(0|[1-9]\d{0,5})", a.version):
        raise SystemExit("bad --version (x.y.z)")
    data = a.elf.read_bytes()
    if data[:4] != b"\x7fELF" or not 1 <= len(data) <= 32 * 1024 * 1024:
        raise SystemExit("not an ELF app")
    installed = a.installed_name or a.name_en
    if re.search(r'[\x00-\x1f\x7f/\\:*?"<>|]', installed) or installed.startswith(".") or installed[-1] in ". ":
        raise SystemExit("bad installed name")

    manifest = {
        # Stable per app id, so re-sideloading the same app keeps its private data folder.
        "id": hashlib.md5(f"sideload:{a.app_id}".encode()).hexdigest(),
        "appId": a.app_id,
        "installedName": installed,
        "name": a.name,
        "nameEn": a.name_en,
        "description": a.description,
        "descriptionEn": a.description_en,
        "summary": "",
        "summaryEn": "",
        "category": "",
        "categoryEn": "",
        "languages": "zh-CN,en",
        "provider": "Sideload",
        "releaseNotes": "",
        "releaseNotesEn": "",
        "uploadedAt": "",
        "version": a.version,
        "sha256": hashlib.sha256(data).hexdigest(),
        "target": "esp32s31",
        "abiVersion": 1,
        "size": len(data),
    }
    folder = a.out / installed
    folder.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(a.elf, folder / f"{installed}.elf")
    (folder / "manifest.json").write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding="utf-8")
    print(f"{folder}: {len(data)} bytes sha256={manifest['sha256']}")


if __name__ == "__main__":
    main()
