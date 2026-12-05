#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 xkain <https://github.com/xkain>
# Additional terms under AGPL-3.0 section 7(b): see LICENSE.ADDITIONAL-TERMS
"""Minify the assembled Pages site, on the deployment COPY -- never on online/.

Deliberately independent of build_data_image.py, which serves the firmware under its own
constraints (fit in LittleFS, be served by an ESP32 without a CDN). Coupling the two chains would
make each one break the other.

The CDN's gzip does not remove comments, and they are visible in the browser's inspector.

HTML is handled here; CSS and JS by esbuild when given (--esbuild): the workflow already installs
it to bundle flash.js, and it also renames local variables.

Usage:
    minify_site.py <dir> [--esbuild <path>]
"""

import argparse
import glob
import os
import re
import subprocess
import sys

# Content that must not be touched: whitespace is significant (<pre>, <textarea>) or the syntax is
# not HTML (<script>, <style>).
INTOUCHABLES = re.compile(r"(?is)<(pre|textarea|script|style)\b.*?</\1\s*>")

# A tag, allowing for attribute values that contain a '>'.
BALISE = re.compile(r"""<(?:"[^"]*"|'[^']*'|[^'">])*>""")

COMMENTAIRE = re.compile(r"<!--.*?-->", re.S)


def minify_html(texte):
    """Strip comments and indentation without ever gluing two words together.

    Any whitespace run containing a newline becomes ONE space, not nothing: between two inline
    elements that newline IS a space for the browser. Only TEXT is touched: attributes inside
    tags, SVG paths included, stay intact.
    """
    coffre = []

    def ranger(m):
        coffre.append(m.group(0))
        return "\x00%d\x00" % (len(coffre) - 1)

    texte = INTOUCHABLES.sub(ranger, texte)
    texte = COMMENTAIRE.sub("", texte)

    morceaux = []
    position = 0
    for m in BALISE.finditer(texte):
        morceaux.append(re.sub(r"\s*\n\s*", " ", texte[position:m.start()]))
        morceaux.append(m.group(0))
        position = m.end()
    morceaux.append(re.sub(r"\s*\n\s*", " ", texte[position:]))
    texte = "".join(morceaux)

    texte = texte.strip()
    return re.sub(r"\x00(\d+)\x00", lambda m: coffre[int(m.group(1))], texte)


def esbuild(chemin, fichier):
    """Minify a .css or .js file in place. Return True if esbuild succeeded."""
    args = [chemin, fichier, "--minify", "--outfile=" + fichier, "--allow-overwrite"]
    if fichier.endswith(".js"):
        # Modules keep their import/export: installer.js imports the flash.js bundle.
        args.append("--format=esm")
    r = subprocess.run(args, capture_output=True, text=True)
    if r.returncode != 0:
        print("::warning::esbuild failed on %s: %s" % (fichier, r.stderr.strip()[:200]))
        return False
    return True


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("dossier")
    ap.add_argument("--esbuild", default="", help="path to the esbuild executable (css and js)")
    args = ap.parse_args()

    total_avant = total_apres = 0
    for fichier in sorted(glob.glob(os.path.join(args.dossier, "**", "*"), recursive=True)):
        ext = os.path.splitext(fichier)[1].lower()
        if not os.path.isfile(fichier) or ext not in (".html", ".css", ".js"):
            continue
        # The flash.js bundle is already minified by its own build.
        if os.path.basename(os.path.dirname(fichier)) == "vendor":
            continue

        avant = os.path.getsize(fichier)
        if ext == ".html":
            with open(fichier, encoding="utf-8") as f:
                texte = f.read()
            with open(fichier, "w", encoding="utf-8") as f:
                f.write(minify_html(texte))
        elif args.esbuild:
            if not esbuild(args.esbuild, fichier):
                continue
        else:
            continue
        apres = os.path.getsize(fichier)
        total_avant += avant
        total_apres += apres
        print("  %-34s %7d -> %7d B  (-%.0f%%)"
              % (os.path.relpath(fichier, args.dossier), avant, apres,
                 100 * (1 - apres / avant) if avant else 0))

    if total_avant:
        print("\n  total %d -> %d B  (-%.1f%%)"
              % (total_avant, total_apres, 100 * (1 - total_apres / total_avant)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
