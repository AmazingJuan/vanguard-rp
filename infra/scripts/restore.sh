#!/bin/sh
# Replaces the live database with a backup. Stop backend and game first.
set -eu
[ $# -eq 2 ] && [ "$2" = "--borrar-la-actual" ] || {
  echo "uso: restore.sh /backups/rp-FECHA.dump --borrar-la-actual"; exit 2; }
[ -f "$1" ] || { echo "no existe $1"; exit 1; }
sh /scripts/backup.sh   # what is there now, just in case
dropdb --force "$PGDATABASE"
createdb "$PGDATABASE"
pg_restore --exit-on-error -d "$PGDATABASE" "$1"
echo "restaurado: $1"
