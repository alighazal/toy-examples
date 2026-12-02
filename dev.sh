#!/usr/bin/env bash
# Run the development container and execute commands inside it.
# Usage:
#   ./dev.sh                    # Start interactive shell
#   ./dev.sh --build            # Rebuild image then start shell
#   ./dev.sh <command> [args]   # Run command in container (e.g. ./dev.sh make test)
#   ./dev.sh -c "cmd && other"  # Run shell command string

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
IMAGE_NAME="${DEV_IMAGE_NAME:-toy-examples-dev}"
CONTAINER_NAME="${DEV_CONTAINER_NAME:-toy-examples-dev}"

# Host UID/GID so container user matches (avoids permission issues on mounted volume)
USER_ID="${DEV_UID:-$(id -u)}"
GROUP_ID="${DEV_GID:-$(id -g)}"

build_image() {
  echo "Building image ${IMAGE_NAME}..."
  docker build \
    --build-arg UID="${USER_ID}" \
    --build-arg GID="${GROUP_ID}" \
    -t "${IMAGE_NAME}" \
    -f "${SCRIPT_DIR}/Dockerfile" \
    "${SCRIPT_DIR}"
}

run_container() {
  exec docker run --rm -it \
    -v "${SCRIPT_DIR}:/workspace" \
    -w /workspace \
    -e "USER_ID=${USER_ID}" \
    -e "GROUP_ID=${GROUP_ID}" \
    --name "${CONTAINER_NAME}" \
    "${IMAGE_NAME}" \
    "$@"
}

# Rebuild if requested
if [[ "${1:-}" == "--build" ]]; then
  shift
  build_image
fi

# Build image if it doesn't exist
if ! docker image inspect "${IMAGE_NAME}" &>/dev/null; then
  build_image
fi

# No args: interactive shell
if [[ $# -eq 0 ]]; then
  run_container -c "exec bash"
fi

# Run the given command (all args as single command string)
run_container -c "$*"
