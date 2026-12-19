# open.mp is a 32-bit server, so everything here is i386. Build from the repo root.
FROM docker.io/i386/debian:bookworm-slim AS toolchain
RUN apt-get update -qq && apt-get install -y -qq --no-install-recommends \
    g++ cmake ninja-build ccache libgrpc++-dev protobuf-compiler-grpc protobuf-compiler libprotobuf-dev \
    libgtest-dev >/dev/null

# CI builds the component outside (with its own ccache) and replaces this stage: see .github/workflows/ci.yml.
FROM toolchain AS build
COPY proto /src/proto
COPY game-server /src/game-server
RUN --mount=type=cache,id=rp-ccache,target=/ccache sh /src/game-server/docker/build.sh

FROM docker.io/i386/debian:bookworm-slim
RUN apt-get update -qq && apt-get install -y -qq --no-install-recommends \
    libgrpc++1.51 libprotobuf32 libatomic1 ca-certificates >/dev/null
ADD --checksum=sha256:0f7bfe70bb68ea780fe24a910b69412046e53d10feb65a9d4a9de8ff1f7f1329 \
    https://github.com/openmultiplayer/open.mp/releases/download/v1.6.7.3218/open.mp-linux-x86.tar.gz /tmp/omp.tar.gz
RUN tar xzf /tmp/omp.tar.gz -C /opt && rm -rf /tmp/omp.tar.gz /opt/Server/gamemodes/* /opt/Server/filterscripts/* \
 && useradd --system omp && chown -R omp /opt/Server
COPY --from=build /build/omp_rp_component.so /opt/Server/components/
COPY --chown=omp game-server/docker/config.json /opt/Server/config.json
USER omp
WORKDIR /opt/Server
CMD ["./omp-server"]
