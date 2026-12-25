FROM ubuntu:20.04

# Prepare build tools before running the offline compilation.
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      ca-certificates g++ ninja-build python3-pip \
 && python3 -m pip install --no-cache-dir --only-binary=:all: cmake==3.31.6 \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /tmp
