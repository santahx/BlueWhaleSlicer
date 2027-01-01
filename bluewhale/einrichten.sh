#!/usr/bin/env bash
# Richtet BlueWhaleSlicer neben OrcaSlicer ein und uebernimmt alle Einstellungen als Kopie. Orca wird nur gelesen.
# Aufruf: bash einrichten.sh [--nur-programm] [Pfad zum AppImage]   (sonst: neben diesem Skript oder in den Downloads)
#   --nur-programm  tauscht nur das Programm aus; die Einstellungen von BlueWhaleSlicer und Orca bleiben unberuehrt
set -euo pipefail
HIER="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DATEN="${XDG_DATA_HOME:-$HOME/.local/share}"; PROG="$HOME/.local/opt/BlueWhaleSlicer"
ZIEL="${XDG_CONFIG_HOME:-$HOME/.config}/BlueWhaleSlicer"; JETZT="$(date +%Y-%m-%d_%H-%M-%S)"
ende() { echo "Abgebrochen: $*" >&2; exit 1; }

NUR=0; if [ "${1:-}" = --nur-programm ]; then NUR=1; shift; fi
APP="${1:-$(find "$HIER" "$HOME/Downloads" -maxdepth 1 -name 'BlueWhaleSlicer*.AppImage' -printf '%T@ %p\n' 2>/dev/null | sort -rn | head -1 | cut -d' ' -f2- || true)}"
[ -f "$APP" ] || ende "BlueWhaleSlicer*.AppImage nicht gefunden. Bitte neben dieses Skript legen."
APP="$(readlink -f "$APP")"
GLIBC="$(getconf GNU_LIBC_VERSION | awk '{print $2}')"
[ "$(printf '%s\n' 2.38 "$GLIBC" | sort -V | head -1)" = 2.38 ] || ende "Dieses Linux ist zu alt (glibc $GLIBC, noetig 2.38, also Ubuntu 24.04 oder neuer)."
! pgrep -f "$PROG/" >/dev/null || ende "BlueWhaleSlicer laeuft noch. Bitte schliessen und noch einmal starten."
if [ $NUR = 0 ] && pgrep -fi 'orca-?slicer' | grep -vx "$$" >/dev/null; then echo "Hinweis: Orca laeuft. Nicht gespeicherte Aenderungen fehlen in der Kopie."; fi

if [ $NUR = 0 ]; then
  # Die zuletzt benutzten Einstellungen nehmen (Snap, Flatpak oder normal installiert)
  CONF="$(find "$HOME/snap/orcaslicer" "$HOME/snap/orca-slicer" "$HOME/.config/OrcaSlicer" "$HOME/.var/app" -name OrcaSlicer.conf -type f -printf '%T@ %p\n' 2>/dev/null | sort -rn | head -1 | cut -d' ' -f2- || true)"
  [ -n "$CONF" ] || ende "Keine Einstellungen von OrcaSlicer gefunden."
  QUELLE="$(dirname "$CONF")"
fi

echo "Programm entpacken ..."
TMP="$(mktemp -d "$HOME/.bluewhale-XXXXXX")"; trap 'rm -rf "$TMP"' EXIT
chmod +x "$APP" 2>/dev/null || { cp "$APP" "$TMP/app"; APP="$TMP/app"; chmod +x "$APP"; }
(cd "$TMP" && "$APP" --appimage-extract >/dev/null)
mkdir -p "$(dirname "$PROG")" "$(dirname "$ZIEL")" "$DATEN/applications"

if [ $NUR = 0 ]; then
  echo "Einstellungen kopieren aus $QUELLE ..."
  mkdir "$TMP/conf"; cp -a "$QUELLE/." "$TMP/conf/"
  rm -rf "$TMP/conf/log" "$TMP/conf/cache" "$TMP/conf"/*.lock
  mv "$TMP/conf/OrcaSlicer.conf" "$TMP/conf/BlueWhaleSlicer.conf"
  if [ -e "$ZIEL" ]; then mv "$ZIEL" "$ZIEL-alt-$JETZT"; echo "Bisherige BlueWhaleSlicer-Einstellungen liegen in $ZIEL-alt-$JETZT"; fi
  mv "$TMP/conf" "$ZIEL"
fi
rm -rf "$PROG"; mv "$TMP/squashfs-root" "$PROG"

cat > "$DATEN/applications/BlueWhaleSlicer.desktop" <<D
[Desktop Entry]
Type=Application
Name=BlueWhaleSlicer
Exec="$PROG/AppRun" %F
Icon=$PROG/BlueWhaleSlicer.png
Categories=Graphics;3DGraphics;
MimeType=model/stl;application/vnd.ms-3mfdocument;
D
echo "Fertig. BlueWhaleSlicer steht im Anwendungsmenue. $(find "$ZIEL/user" -name '*.json' 2>/dev/null | wc -l) eigene Profile vorhanden."
