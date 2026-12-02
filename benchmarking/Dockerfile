FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive
ENV TZ=Etc/UTC

RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates \
    wget \
    gnupg \
    lsb-release \
    software-properties-common \
    build-essential \
    cmake \
    ninja-build \
    git \
    gdb \
    pkg-config \
    python3 \
    python3-pip \
    linux-tools-common \
    linux-tools-generic \
    && rm -rf /var/lib/apt/lists/*

# On Docker Desktop, the running kernel is linuxkit and Ubuntu's /usr/bin/perf
# wrapper exits if it cannot find an exact kernel-matched package.
# Point perf to an installed real binary so benchmarking still works in-container.
RUN PERF_BIN="$(ls -1 /usr/lib/linux-tools/*/perf /usr/lib/linux-tools-*/perf 2>/dev/null | head -n 1)" && \
    test -n "${PERF_BIN}" && \
    ln -sf "${PERF_BIN}" /usr/local/bin/perf

# Install LLVM/Clang 20 from apt.llvm.org.
RUN wget -qO /tmp/llvm.sh https://apt.llvm.org/llvm.sh && \
    chmod +x /tmp/llvm.sh && \
    /tmp/llvm.sh 20 all && \
    rm -f /tmp/llvm.sh

RUN apt-get update && apt-get install -y --no-install-recommends \
    clang-20 \
    lldb-20 \
    lld-20 \
    llvm-20 \
    llvm-20-dev \
    llvm-20-tools \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /workspace

ENV CC=clang-20
ENV CXX=clang++-20

CMD ["/bin/bash"]
