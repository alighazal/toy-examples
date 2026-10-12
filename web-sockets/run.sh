#!/usr/bin/env bash
# Usage: ./run.sh <example-name>     e.g. ./run.sh 01-echo
#        ./run.sh                    lists available examples
#
# Example convention (examples/<name>/):
#   - uses the shared Node Dockerfile, OR ships its own Dockerfile
#   - the image must accept "server" or "client" as its single argument
#   - server listens on port 8080; client reads SERVER_HOST / SERVER_PORT / SERVER_URL
set -euo pipefail
cd "$(dirname "$0")"

NETWORK=websockets-net

if [[ $# -lt 1 || ! -d "examples/$1" ]]; then
  echo "Available examples:"; ls examples; exit 1
fi
EXAMPLE=$1
IMAGE="websockets-$EXAMPLE"

if [[ -f "examples/$EXAMPLE/Dockerfile" ]]; then
  docker build -q -t "$IMAGE" -f "examples/$EXAMPLE/Dockerfile" . >/dev/null
else
  docker build -q -t "$IMAGE" --build-arg "EXAMPLE=$EXAMPLE" . >/dev/null
fi
docker network inspect "$NETWORK" >/dev/null 2>&1 || docker network create "$NETWORK" >/dev/null

cleanup() { docker rm -f ws-server >/dev/null 2>&1 || true; }
trap cleanup EXIT
cleanup

docker run -d --rm --name ws-server --network "$NETWORK" "$IMAGE" server >/dev/null
sleep 1

docker run --rm --network "$NETWORK" \
  -e SERVER_URL=ws://ws-server:8080 -e SERVER_HOST=ws-server -e SERVER_PORT=8080 \
  "$IMAGE" client

echo "---- server log ----"
docker logs ws-server
