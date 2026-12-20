#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 xkain <https://github.com/xkain>
# Additional terms under AGPL-3.0 section 7(b): see LICENSE.ADDITIONAL-TERMS
#
# Vérifie le site après une modification de content/ : build strict, qui échoue
# sur un lien, une ancre ou une image morts.
#
# Si le serveur de prévisualisation tourne, il se recharge tout seul : ce script
# sert à contrôler, pas à rafraîchir.
#
#   ./verifier.sh            vérifier les deux sites, français et anglais
#   ./verifier.sh --serve    vérifier, puis servir le site français sur 127.0.0.1:8767
#   STRICT=1 ./verifier.sh   échouer aussi sur une traduction en retard (avant une sortie)

set -uo pipefail
cd "$(dirname "$(readlink -f "$0")")"

ZENSICAL=.venv/bin/zensical
if [ ! -x "$ZENSICAL" ]; then
  echo "Environnement absent. Le créer :"
  echo "  python3 -m venv .venv && .venv/bin/pip install -r requirements.txt && .venv/bin/pip install -e tools/rts_images"
  exit 1
fi

# Les partials de overrides/ sont des copies de ceux du thème : s'il change les siens, le build
# passe quand même. Après avoir reporté le changement, régénérer overrides/upstream.sha256.
TEMPLATES=$(.venv/bin/python -c 'import os, zensical; print(os.path.dirname(zensical.__file__))')/templates
(cd "$TEMPLATES" && sha256sum --quiet -c "$OLDPWD/overrides/upstream.sha256") 2>/dev/null \
  || echo "Attention : un partial copié dans overrides/ a changé dans le thème (voir upstream.sha256)."

# Le contrôle construit dans un dossier à part : un build dans site/ écraserait
# ce que sert le serveur de prévisualisation, qui cesserait alors de se recharger.
CHECK_CONFIG=.check-mkdocs.yml
CHECK_SITE=.check-site
trap 'rm -rf "$CHECK_CONFIG" "$CHECK_SITE"' EXIT

check() {  # $1 = configuration, $2 = nom du site
  sed "s#^site_dir: .*#site_dir: $CHECK_SITE#" "$1" > "$CHECK_CONFIG"
  out=$("$ZENSICAL" build --strict -f "$CHECK_CONFIG" 2>&1); status=$?
  if [ $status -eq 0 ] && ! grep -q "image introuvable" <<<"$out"; then
    echo "OK ($2) : aucun lien ni aucune ancre morte."
  else
    # Les lignes utiles : l'avertissement et le fichier:ligne qui le suit.
    echo "$out" | sed 's/\x1b\[[0-9;]*m//g' | grep -E "Warning|Error|╭─\[|image introuvable" | head -40
    echo
    echo "Des problèmes sont à corriger dans le site $2 (voir ci-dessus)."
    exit 1
  fi
}

python3 tools/tile_codes.py --check || exit 1
check mkdocs.yml français
python3 tools/assemble_en.py --check || exit 1
python3 tools/check_doc_sync.py ${STRICT:+--strict} || exit 1
check mkdocs.en.yml anglais

if [ "${1:-}" = "--serve" ]; then
  echo
  echo "Site sur http://127.0.0.1:8767/ESPSomfy-RTS/guide/  (Ctrl+C pour arrêter)"
  exec "$ZENSICAL" serve -f mkdocs.yml -a 127.0.0.1:8767
fi
