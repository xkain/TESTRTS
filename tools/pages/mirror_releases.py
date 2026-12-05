#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 xkain <https://github.com/xkain>
# Additional terms under AGPL-3.0 section 7(b): see LICENSE.ADDITIONAL-TERMS
"""Copy the "factory" images of several releases onto the Pages site.

GitHub Releases assets cannot be fetched by the browser: their final URL
(release-assets.githubusercontent.com) sends no Access-Control-Allow-Origin, whatever URL form is
used -- the API one included, whose redirect carries CORS but not its target. The web installer can
only read files served from ITS OWN origin, hence this server-side copy.

The .zip ARCHIVES are copied, not the extracted images: the browser unpacks them itself (see
lireArchive() in online/js/installer.js). That is a quarter of the bytes on the site for the same
transfer, since the Pages CDN gzips .bin files anyway.

Nothing here depends on build artifacts, which expire after 90 days. Images are recognised by their
NAME, following the published conventions, and the write offset is 0 for all of them (merged
image, with its own bootloader and partition table).

The window is simply the last N published releases, all lines together, not a quota per
generation. Image recognition does depend on the line: 2.x and 3.x name their assets differently.
Releases outside the window can still be installed by manual upload, and the selector says so.

Usage:
    mirror_releases.py --repo <owner/name> --site <dir> [--cache <dir>] [--nombre 5]
"""

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from datetime import datetime, timezone

# Chip families as ESP Web Tools expects them, per site board id. These ids are those of HARDWARE
# in online/js/installer.js AND of matrix.env in build.yaml: all three must stay aligned.
PUCES = {
    "esp32": "ESP32",
    "esp32wrover": "ESP32",
    "esp32c3": "ESP32-C3",
    "esp32s2": "ESP32-S2",
    "esp32s3": "ESP32-S3",
    "esp32c6": "ESP32-C6",
    "box_wifi": "ESP32",
    "box_eth": "ESP32",
}

# v3: ESPSomfyRTS_<tag>_factory_<board>.zip. The BOX marker may come before or after the board
# name: both forms exist in published releases.
RE_V3 = re.compile(r"^ESPSomfyRTS_.+_factory_(.+)\.zip$")

# v2: SomfyController.onboard.<carte>.bin.zip
RE_V2 = re.compile(r"^SomfyController\.onboard\.(.+)\.bin\.zip$")

RE_FS_LANGS = re.compile(r"^installer_.+_fs_langs\.json$")


def carte_v3(nom):
    m = RE_V3.match(nom)
    if not m:
        return None
    reste = m.group(1)
    if "BOX_wifi" in reste:
        return "box_wifi"
    if "BOX_eth" in reste:
        return "box_eth"
    return reste if reste in PUCES else None


def carte_v2(nom):
    m = RE_V2.match(nom)
    if not m:
        return None
    carte = m.group(1)
    # esp32s3_4mb and esp32s3_8mb target the same site board with two flash sizes, and nothing
    # tells which one is connected: the 2.x ESP32-S3 stays on manual upload.
    return carte if carte in PUCES else None


def majeur(tag):
    m = re.match(r"^v?(\d+)\.", tag)
    return int(m.group(1)) if m else 0


def numero(tag):
    """Tag -> comparable tuple, to order the selector by version rather than by date.

    The most RECENT releases are kept, but listed from the HIGHEST version to the lowest.
    """
    m = re.match(r"v?(\d+)\.(\d+)\.(\d+)(?:-(alpha|beta|rc)\.?(\d*))?", tag)
    if not m:
        return (0,)
    rang = ("alpha", "beta", "rc").index(m[4]) + 1 if m[4] else 4
    return (int(m[1]), int(m[2]), int(m[3]), rang, int(m[5] or 0))


def lister_releases(repo):
    """All published releases, most recent first."""
    sortie = subprocess.run(
        ["gh", "api", "--paginate", f"repos/{repo}/releases", "--jq",
         ".[] | {tag: .tag_name, nom: .name, draft: .draft, pre: .prerelease, "
         "date: .published_at, assets: [.assets[].name]}"],
        check=True, capture_output=True, text=True,
    ).stdout
    releases = [json.loads(l) for l in sortie.splitlines() if l.strip()]
    releases = [r for r in releases if not r["draft"] and r.get("date")]
    releases.sort(key=lambda r: r["date"], reverse=True)
    return releases


def telecharger(repo, tag, asset, destination):
    subprocess.run(
        ["gh", "release", "download", tag, "--repo", repo, "--pattern", asset,
         "--dir", os.path.dirname(destination), "--clobber"],
        check=True, capture_output=True, text=True,
    )
    recu = os.path.join(os.path.dirname(destination), asset)
    os.replace(recu, destination)


def recopier_langues(repo, release, dossier_cache, dossier_site):
    tag = release["tag"]
    desc_asset = next((a for a in release["assets"] if RE_FS_LANGS.match(a)), None)
    if not desc_asset:
        return None
    desc_fichier = os.path.join(dossier_cache, "fs_langs.json")
    if not (os.path.exists(desc_fichier) and os.path.getsize(desc_fichier) > 0):
        telecharger(repo, tag, desc_asset, desc_fichier)
    try:
        with open(desc_fichier, encoding="utf-8") as f:
            desc = json.load(f)
    except ValueError:
        print(f"::warning::{tag}: unreadable language descriptor, languages skipped.")
        return None
    assets = set(release["assets"])
    packs = {}
    for code, archives in sorted(desc.get("langs", {}).items()):
        if not archives or not all(a in assets for a in archives.values()):
            print(f"::warning::{tag}: incomplete language archives for '{code}', language skipped.")
            continue
        chemins = {}
        for variante, asset in sorted(archives.items()):
            fichier = os.path.join(dossier_cache, f"fs_{code}_{variante}.zip")
            if os.path.exists(fichier) and os.path.getsize(fichier) > 0:
                etat = "cache"
            else:
                telecharger(repo, tag, asset, fichier)
                etat = f"{os.path.getsize(fichier)} B"
            os.makedirs(os.path.join(dossier_site, "fs"), exist_ok=True)
            shutil.copyfile(fichier, os.path.join(dossier_site, "fs", f"{code}_{variante}.zip"))
            chemins[variante] = f"firmware/{tag}/fs/{code}_{variante}.zip"
            print(f"  {tag}/fs/{code}_{variante:4} <- {asset}  ({etat})")
        packs[code] = chemins
    if not packs:
        return None
    return {"offsets": desc.get("offsets", {}), "natives": desc.get("natives", {}), "packs": packs}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--repo", required=True)
    ap.add_argument("--site", required=True)
    ap.add_argument("--cache", default="")
    ap.add_argument("--nombre", type=int, default=5,
                    help="number of releases copied, from the most recent to the oldest")
    args = ap.parse_args()

    releases = lister_releases(args.repo)
    if not releases:
        print("No published release: site published without images.")
        return 0

    # Most recent by publication DATE, whatever the line.
    retenues = [r for r in releases if majeur(r["tag"]) >= 2][:args.nombre]
    tags_retenus = {r["tag"] for r in retenues}
    # Cache folder per tag AND publication date: otherwise a release deleted and republished under
    # the same tag would silently serve its old archives.
    def dossier_de(r):
        return r["tag"] + "@" + re.sub(r"[^0-9]", "", r["date"])
    dossiers_retenus = {dossier_de(r) for r in retenues}

    cache = args.cache or tempfile.mkdtemp(prefix="mirror_releases-")
    os.makedirs(cache, exist_ok=True)

    # The cache is restored from one deployment to the next: without pruning it would keep the
    # versions that left the window forever.
    for vieux in os.listdir(cache):
        if vieux not in dossiers_retenus and os.path.isdir(os.path.join(cache, vieux)):
            shutil.rmtree(os.path.join(cache, vieux))
            print(f"cache: {vieux} pruned")

    versions = []
    for r in retenues:
        tag = r["tag"]
        reconnaitre = carte_v3 if majeur(tag) >= 3 else carte_v2
        trouvees = {}
        for asset in r["assets"]:
            carte = reconnaitre(asset)
            if carte and carte not in trouvees:
                trouvees[carte] = asset
        if not trouvees:
            print(f"::warning::{tag}: no recognised image, version skipped.")
            continue

        dossier_cache = os.path.join(cache, dossier_de(r))
        dossier_site = os.path.join(args.site, "firmware", tag)
        os.makedirs(dossier_cache, exist_ok=True)
        os.makedirs(dossier_site, exist_ok=True)

        cartes = {}
        for carte, asset in sorted(trouvees.items()):
            fichier = os.path.join(dossier_cache, f"{carte}.zip")
            if os.path.exists(fichier) and os.path.getsize(fichier) > 0:
                etat = "cache"
            else:
                telecharger(args.repo, tag, asset, fichier)
                etat = f"{os.path.getsize(fichier)} B"
            shutil.copyfile(fichier, os.path.join(dossier_site, f"{carte}.zip"))
            # Path relative to the site ROOT, not to the index file: installer.js resolves it
            # against the root. A "../" here would leave the site's sub-path on github.io.
            cartes[carte] = f"firmware/{tag}/{carte}.zip"
            print(f"  {tag}/{carte:12s} <- {asset}  ({etat})")

        # The TAG, not the release name: the name is free text and may differ from the version
        # it stands for. The tag is what the device compares with its own version.
        version = {
            "tag": tag,
            "majeur": majeur(tag),
            "prerelease": bool(r["pre"]),
            "cartes": cartes,
        }
        langues = recopier_langues(args.repo, r, dossier_cache, dossier_site)
        if langues:
            version["langues"] = langues
        versions.append(version)

    # The other releases still exist on GitHub: the selector greys them out, installable through
    # the upload button.
    versions.sort(key=lambda v: numero(v["tag"]), reverse=True)

    manuelles = [
        {"tag": r["tag"], "majeur": majeur(r["tag"])}
        for r in releases if r["tag"] not in tags_retenus and majeur(r["tag"]) >= 2
    ][:25]
    manuelles.sort(key=lambda v: numero(v["tag"]), reverse=True)

    index = {
        "genere": datetime.now(timezone.utc).replace(microsecond=0).isoformat(),
        "puces": PUCES,
        "versions": versions,
        "manuelles": manuelles,
    }
    os.makedirs(os.path.join(args.site, "manifests"), exist_ok=True)
    chemin = os.path.join(args.site, "manifests", "index.json")
    with open(chemin, "w", encoding="utf-8") as f:
        json.dump(index, f, indent=2, ensure_ascii=False)
    print(f"\n{len(versions)} version(s) copied, {len(manuelles)} for manual upload "
          f"-> {chemin}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
