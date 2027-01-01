#!/usr/bin/env bash
# Holt eine neue OrcaSlicer-Version in BlueWhaleSlicer.
# Aufruf: bluewhale/update.sh            zeigt die neuesten Orca-Versionen
#         bluewhale/update.sh v2.5.6     fuehrt diese Version in den aktuellen Zweig zusammen
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
git remote get-url orca >/dev/null 2>&1 || git remote add orca https://github.com/OrcaSlicer/OrcaSlicer.git
if [[ $# -eq 0 ]]; then
  echo "Eingebaut: $(sed -n 's/^set(SoftFever_VERSION "\(.*\)")/\1/p' version.inc). Verfuegbar:"
  git ls-remote --tags --refs orca 'v*' | sed 's|.*refs/tags/||' | grep -E '^v[0-9.]+$' | sort -V | tail -5
  exit
fi
[[ -z "$(git status --porcelain --untracked-files=no)" ]] || { echo "Bitte zuerst offene Aenderungen festschreiben." >&2; exit 1; }
git fetch orca "refs/tags/$1:refs/tags/$1"
# Die Farbe steht an rund 100 Stellen in Orcas Quelltext. Waehrend des Zusammenfuehrens gilt Orcas Originalfarbe,
# damit dort keine Konflikte entstehen.
farbe() { python3 bluewhale/branding/marke.py quelltext "$1"; git diff --quiet || git commit -qam "$2"; }
farbe orca "BlueWhale: Orcas Farben fuer die Zusammenfuehrung"
if ! git merge --no-edit -m "OrcaSlicer $1 uebernommen" "$1"; then
  echo; echo "Diese Dateien brauchen Handarbeit (eigene Stellen sind mit 'BlueWhale' markiert):"; git diff --name-only --diff-filter=U
  echo "Danach: git add -A && git commit --no-edit && python3 bluewhale/branding/marke.py quelltext blau && git commit -am 'BlueWhale: eigene Farben'"
  exit 1
fi
farbe blau "BlueWhale: eigene Farben"
echo "Fertig. Jetzt bauen und pruefen: bluewhale/docker/bws.sh configure && bluewhale/docker/bws.sh build && bluewhale/docker/bws.sh test -R StressBalance"
