#!/bin/sh
# Put a test firmware on the bluebox SD card (TESTPLAN.md).
#
#   tools/flash.sh 21            step 21 from ~/bluebox/steg/21-*/BLUEBOX.BIN
#   tools/flash.sh build         the working tree, patched now
#   tools/flash.sh original      the official ~/bluebox/BLUEBOX.BIN (going back)
#   tools/flash.sh <file.BIN>    any file
#   ... [mount point]            the card, when it cannot be found by itself
#
# The card is the one mounted removable FAT/exFAT volume (or the one with a
# BLUEBOX.BIN on it). The BLUEBOX.BIN already on the card is kept in
# ~/bluebox/kort-backup/ first. The copy is checked, synced and the card
# unmounted; put it in the bluebox and switch it on.
set -eu
STEG="$HOME/bluebox/steg"
ORIG="$HOME/bluebox/BLUEBOX.BIN"
HERE=$(cd "$(dirname "$0")/.." && pwd)
what=${1:-}
[ -n "$what" ] || { sed -n '2,13p' "$0"; exit 2; }

case $what in
  original) src=$ORIG ;;
  build)
    src=$(mktemp --suffix=.BIN)
    python3 "$HERE/patch_bluebox.py" "$ORIG" --output "$src" >/dev/null ;;
  *[!0-9]*) src=$what ;;
  *) src=$(ls -d "$STEG/$what"-*/BLUEBOX.BIN 2>/dev/null | head -1) ;;
esac
[ -n "$src" ] && [ -f "$src" ] || { echo "Ingen firmware för '$what'"; exit 1; }

card=${2:-}
if [ -z "$card" ]; then
  # removable FAT/exFAT volumes that are mounted
  cands=$(lsblk -nrpo RM,FSTYPE,MOUNTPOINT | awk '$1==1 && ($2=="vfat"||$2=="exfat") && $3!="" {print $3}')
  with=$(for m in $cands; do [ -f "$m/BLUEBOX.BIN" ] && echo "$m"; done)
  [ -n "$with" ] && cands=$with
  n=$(printf '%s\n' $cands | grep -c . || true)
  if [ "$n" != 1 ]; then
    echo "Hittar $n kort. Ange kortet: tools/flash.sh $what /run/media/$USER/<kort>"
    printf '  %s\n' $cands
    exit 1
  fi
  card=$cands
fi
[ -d "$card" ] || { echo "Inget kort på $card"; exit 1; }
dev=$(findmnt -nro SOURCE --target "$card")

if [ -f "$card/BLUEBOX.BIN" ]; then
  mkdir -p "$HOME/bluebox/kort-backup"
  cp "$card/BLUEBOX.BIN" "$HOME/bluebox/kort-backup/BLUEBOX-$(date +%Y%m%d-%H%M%S).BIN"
fi
cp "$src" "$card/BLUEBOX.BIN.new"
sync
cmp -s "$src" "$card/BLUEBOX.BIN.new" || { echo "Kopian stämmer inte, kortet är oförändrat"; rm -f "$card/BLUEBOX.BIN.new"; exit 1; }
mv "$card/BLUEBOX.BIN.new" "$card/BLUEBOX.BIN"
sync
echo "$(basename "$(dirname "$src")") -> $card/BLUEBOX.BIN ($(sha256sum "$src" | cut -c1-12))"
if command -v udisksctl >/dev/null && [ -b "$dev" ]; then
  udisksctl unmount -b "$dev" >/dev/null && echo "Kortet är utmatat. Sätt i det i bluebox och starta."
else
  echo "Mata ut kortet innan du tar ut det."
fi
