#!/bin/sh
# Waits for the database, then backs up every BACKUP_HOURS.
until pg_isready -q; do sleep 2; done
while true; do
  sh /scripts/backup.sh || echo "backup: FAILED"
  sleep "$(( ${BACKUP_HOURS:-6} * 3600 ))"
done
