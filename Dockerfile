FROM ubuntu:22.04

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y \
    criu \
    python3 \
    python3-pip \
    curl \
    netcat-openbsd \
    iproute2 \
    build-essential \
    libbsd-dev \
    iptables \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app

# Run the interceptor so it listens on port 9000
CMD ["./interceptor"]
