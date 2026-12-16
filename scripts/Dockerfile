# Pathogen Move build environment: Debian bookworm aarch64 cross toolchain
# (same base as Schwung's own builder, so glibc/libstdc++ match its modules).
# Official Debian image via AWS's public mirror of Docker's library: Docker Hub rate-limits
# the shared IPs of CI runners.
FROM public.ecr.aws/docker/library/debian:bookworm
RUN apt-get update && apt-get install -y --no-install-recommends \
        g++-aarch64-linux-gnu binutils-aarch64-linux-gnu file \
    && rm -rf /var/lib/apt/lists/*
ENV CROSS_PREFIX=aarch64-linux-gnu-
WORKDIR /build
