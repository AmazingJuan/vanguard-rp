#!/bin/sh
# One dump of the database into /backups, keeping the newest BACKUP_KEEP.
set -eu
keep=${BACKUP_KEEP:-28}
name=/backups/rp-$(date -u +%Y%m%d-%H%M%S).dump
pg_dump -Fc -f "$name.partial"
mv "$name.partial" "$name"   # a half-written file never looks like a backup
chmod 644 "$name"
ls -1t /backups/rp-*.dump | tail -n +"$((keep + 1))" | xargs -r rm --
echo "backup: $name"
