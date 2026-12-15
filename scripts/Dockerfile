# Pathogen Move build environment: Debian bookworm aarch64 cross toolchain
# (same base as Schwung's own builder, so glibc/libstdc++ match its modules).
FROM debian:bookworm
RUN apt-get update && apt-get install -y --no-install-recommends \
        g++-aarch64-linux-gnu binutils-aarch64-linux-gnu file \
    && rm -rf /var/lib/apt/lists/*
ENV CROSS_PREFIX=aarch64-linux-gnu-
WORKDIR /build
