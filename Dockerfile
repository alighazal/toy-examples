# Development container with common tools
FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    ca-certificates \
    curl \
    git \
    less \
    vim \
    # Add more apt packages here, e.g.:
    # python3 python3-pip \
    # nodejs npm \
    && rm -rf /var/lib/apt/lists/*

# Use a non-root user for development (reuse existing group if GID exists, e.g. macOS host GID 20)
ARG USERNAME=dev
ARG UID=1000
ARG GID=1000
RUN useradd --uid ${UID} --gid ${GID} --shell /bin/bash --create-home ${USERNAME};

WORKDIR /workspace

# Default to bash
ENTRYPOINT ["/bin/bash"]
CMD ["-c", "exec bash"]
