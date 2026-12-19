#!/bin/sh
# Load test on a throwaway copy of the backend and database (project "vload"), which is
# removed afterwards. PLAYERS=50 MINUTES=1440 for the 24 h run.
set -eu
cd "$(dirname "$0")/.."
set -a; . infra/.env; set +a
compose="docker compose -p vload -f infra/docker-compose.yml"
trap '$compose down -v >/dev/null 2>&1; kill "${sampler:-}" 2>/dev/null || true' EXIT
SEED_TEST_USER=false $compose up -d --build postgres backend
for _ in $(seq 60); do $compose logs backend | grep -q 'successfully started' && break; sleep 1; done
(cd backend && [ -d node_modules ] || npm ci) && (cd backend && npm run build >/dev/null)

# Memory of the backend and the database, every 15 s.
csv=infra/load-memory.csv
echo "time,container,memory" > "$csv"
while true; do
  docker stats --no-stream --format '{{.Name}},{{.MemUsage}}' vload-backend-1 vload-postgres-1 |
    sed "s/^/$(date -u +%H:%M:%S),/; s| / .*||" >> "$csv"
  sleep 15
done &
sampler=$!

docker run --rm --network vload_default --security-opt label=disable \
  -e GRPC_SHARED_SECRET -e BACKEND_ADDRESS=backend:50051 \
  -e DATABASE_URL="postgresql://rp_user:$POSTGRES_PASSWORD@postgres:5432/rp_db" \
  -e PLAYERS="${PLAYERS:-50}" -e MINUTES="${MINUTES:-1}" -e PAUSE_MS="${PAUSE_MS:-1000}" \
  -v "$PWD:/repo:ro" -w /repo/backend node:24-bookworm-slim node load/load.js
echo "memoria (primera y última muestra):"; sed -n '2,3p' "$csv"; tail -n 2 "$csv"
