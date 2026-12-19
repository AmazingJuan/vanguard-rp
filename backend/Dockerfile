# Build from the repo root: the backend reads ../../proto at runtime.
FROM docker.io/library/node:24-bookworm-slim AS build
WORKDIR /app/backend
COPY backend/package.json backend/package-lock.json ./
RUN --mount=type=cache,target=/root/.npm npm ci --prefer-offline --no-audit --no-fund
COPY backend ./
RUN npm run build && npm prune --omit=dev

FROM docker.io/library/node:24-bookworm-slim
WORKDIR /app/backend
COPY --from=build /app/backend/node_modules ./node_modules
COPY --from=build /app/backend/dist ./dist
COPY backend/migrations ./migrations
COPY proto /app/proto
COPY maps /app/maps
USER node
CMD ["node", "dist/main"]
