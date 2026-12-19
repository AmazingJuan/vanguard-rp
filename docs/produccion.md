# Producción

## Requisitos
Un servidor Linux con Docker y el puerto **7777/udp** abierto. Nada más debe quedar expuesto: la
base y el backend viven en la red interna de compose (gRPC va sin TLS, así que juego y backend
tienen que estar en la misma máquina).

## Primera vez
```bash
git clone --recurse-submodules <repo> && cd vanguard-rp/infra
cp .env.example .env    # dos claves nuevas (openssl rand -hex 24) y el webhook
./deploy.sh
```
Regístrate en el juego y date rango 3 (solo esta vez se toca la base):
```bash
docker compose -p vanguard exec postgres psql -U rp_user -d rp_db \
  -c "UPDATE accounts SET staff_level = 3 WHERE username = 'TuNick'"
```
A partir de ahí los rangos se dan con `/rango`. Para abrir el servidor en la lista pública, pon
`"announce": true` en `infra/prod/config.json`.

Durante la beta también existen `Prueba` (staff) y `Prueba2`, con la contraseña `prueba123`: quien la adivine tiene
rango de staff. Pon otra en `TEST_USER_PASSWORD` de `infra/.env` y repite `./deploy.sh`. Antes de abrir el servidor,
pon `SEED_TEST_USER: "false"` en `docker-compose.prod.yml`: quedan suspendidos al arrancar. No cambies la contraseña
en ese mismo paso, porque solo se suspenden si conservan la configurada. Si alguien ya usaba esos nombres, no se crean.

## Actualizar
`git pull && ./deploy.sh`: copia la base, reconstruye y comprueba que el backend quede sano. Las
personas conectadas se desconectan; su posición se guarda cada 30 s.

Cada cambio que llega a `main` se despliega solo (trabajo `deploy` de `.github/workflows/ci.yml`), salvo si solo
toca documentación.

## Modo aeropuerto
`AIRPORT_TEST: "true"` en `docker-compose.prod.yml` junta todos los sitios frente al aeropuerto y crea allí sus
doce puertas. Para volver a la ciudad real, pon `"false"` en `backend` y en `game`. Las
doce puertas se quedan en la base (alguien puede haberlas comprado): hay que borrarlas a mano.

## Copias de seguridad
Cada `BACKUP_HOURS` (6) en `infra/backups/`, las últimas `BACKUP_KEEP` (28).

```bash
dc="docker compose -p vanguard -f docker-compose.yml -f docker-compose.prod.yml"
$dc exec backup sh /scripts/backup.sh          # copiar ahora
$dc exec backup sh /scripts/restore-check.sh   # probar que la última se restaura
$dc stop game backend                          # restaurar de verdad
$dc exec backup sh /scripts/restore.sh /backups/rp-FECHA.dump --borrar-la-actual
$dc start backend game
```
Las copias quedan en el mismo disco que la base: **copia `infra/backups/` a otra máquina** (con
cron y rsync, por ejemplo), o un fallo del disco se lleva las dos.

## Vigilancia
Con `ALERT_WEBHOOK_URL` (webhook de un canal de Discord) llega un aviso cuando algo se rompe y
otro cuando se arregla: base caída, juego sin señales más de 90 s, un ciclo del juego de más de
200 ms, más del 5 % de peticiones fallando o la última copia con más de 26 h.

Si el backend entero o la máquina caen, no hay quien avise: usa además un monitor externo.

Las métricas en formato Prometheus están dentro del contenedor:
```bash
$dc exec backend node -e "fetch('http://127.0.0.1:3000/metrics').then(r=>r.text()).then(console.log)"
```
