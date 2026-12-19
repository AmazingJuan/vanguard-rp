#!/bin/sh
# Updates production: backup first, then rebuild, then make sure it came up healthy.
set -eu
cd "$(dirname "$0")"
compose="docker compose -p vanguard -f docker-compose.yml -f docker-compose.prod.yml"
if [ -n "${BACKEND_IMAGE:-}" ] && [ -n "${GAME_IMAGE:-}" ]; then
  compose="$compose -f docker-compose.images.yml"
fi

[ -f .env ] || { echo "falta infra/.env (copiar de .env.example)"; exit 1; }
for key in POSTGRES_PASSWORD GRPC_SHARED_SECRET; do
  value=$(sed -n "s/^$key=//p" .env)
  [ "${#value}" -ge 24 ] || { echo "$key debe tener al menos 24 caracteres (openssl rand -hex 24)"; exit 1; }
done
mkdir -p backups

# The server password of the closed beta lives in .env, not in the repository.
password=$(sed -n 's/^BETA_PASSWORD=//p' .env)
case $password in *[!A-Za-z0-9_-]*) echo "BETA_PASSWORD: solo letras, números, - y _"; exit 1 ;; esac
sed "s/\"password\": \"\"/\"password\": \"$password\"/" prod/config.json > prod/config.local.json

if [ -n "$($compose ps -q backup 2>/dev/null)" ]; then
  $compose exec -T backup sh /scripts/backup.sh
fi
if [ -n "${BACKEND_IMAGE:-}" ] && [ -n "${GAME_IMAGE:-}" ]; then
  $compose pull backend game
  $compose up -d --no-build
else
  $compose up -d --build
fi

for _ in $(seq 40); do
  if $compose ps backend | grep -q '(healthy)'; then
    $compose ps
    docker image prune -f >/dev/null 2>&1 || true
    echo "desplegado"
    exit 0
  fi
  sleep 3
done
echo "el backend no llegó a estar sano:"; $compose logs --tail 40 backend
exit 1
