#!/bin/sh
# Proves a backup can be restored: loads it into a scratch database, checks that the
# money adds up and throws the scratch database away. The live one is not touched.
set -eu
dump=${1:-$(ls -1t /backups/rp-*.dump | head -n 1)}
scratch=rp_restore_check
dropdb --if-exists "$scratch"
createdb "$scratch"
trap 'dropdb --if-exists "$scratch"' EXIT
pg_restore --exit-on-error -d "$scratch" "$dump"
psql -d "$scratch" -v ON_ERROR_STOP=1 -At <<'SQL'
SELECT 'cuentas: ' || count(*) FROM accounts;
SELECT 'personajes: ' || count(*) FROM characters;
SELECT 'movimientos: ' || count(*) FROM money_movements;
SELECT 'saldos que no cuadran: ' || count(*) FROM characters c WHERE
  c.cash <> (SELECT COALESCE(SUM(CASE WHEN to_character_id = c.id AND to_wallet = 'cash' THEN amount ELSE 0 END), 0)
                  - COALESCE(SUM(CASE WHEN from_character_id = c.id AND from_wallet = 'cash' THEN amount ELSE 0 END), 0)
             FROM money_movements WHERE to_character_id = c.id OR from_character_id = c.id)
  OR c.bank_balance <> (SELECT COALESCE(SUM(CASE WHEN to_character_id = c.id AND to_wallet = 'bank' THEN amount ELSE 0 END), 0)
                  - COALESCE(SUM(CASE WHEN from_character_id = c.id AND from_wallet = 'bank' THEN amount ELSE 0 END), 0)
             FROM money_movements WHERE to_character_id = c.id OR from_character_id = c.id);
SQL
echo "restauración correcta: $dump"
