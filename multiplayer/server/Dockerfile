# The Park server for Fly.io (decision 0147). Build from the top of the repo:
#   docker build -f multiplayer/server/Dockerfile -t park-server .
# The GitHub button (.github/workflows/park-server.yml) does this for you.
FROM debian:bookworm-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends gcc libc6-dev make python3 python3-pil ffmpeg libxmp-dev && rm -rf /var/lib/apt/lists/*
WORKDIR /w
COPY gba gba
COPY multiplayer/park multiplayer/park
COPY multiplayer/server multiplayer/server
# the art, font and game sizes the games use, made from the same files as the Miyoos'
RUN cd multiplayer/park && rm -rf build assets && python3 make_assets.py >/dev/null
RUN cd multiplayer/server && rm -rf build && make build/park-server CC=gcc

FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends curl ca-certificates && rm -rf /var/lib/apt/lists/*
COPY --from=build /w/multiplayer/server/build/park-server /usr/local/bin/park-server
COPY multiplayer/server/run.sh /usr/local/bin/run.sh
USER nobody
EXPOSE 55446/udp
CMD ["/usr/local/bin/run.sh"]
