# Aegis Engine - Developer Environment
#
# Based on the official BlocksDS image
# Adds build dependencies

# ==========================================
# Base stage - only for GitHub ACTIONS
# GitHub Actions targets this stage
# ==========================================
FROM skylyrac/blocksds:dev-v1.23.0 AS base

LABEL maintainer="The P3D Project"
LABEL description="Full build environment for Aegis Engine (NDS homebrew)"

ENV DEBIAN_FRONTEND=noninteractive

# System packages
# python3 / pip – asset pipeline scripts
# zip / gzip    – packaging release artifacts
# git-lfs       – large file storage (LFS pointers resolved during CI checkout)
# ccache        – compiler cache for faster rebuilds (CI manages cache via actions/cache)
# ninja-build   – fast multi-core build generator
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    ca-certificates \
    cmake \
    ninja-build \
    pkg-config \
    libgl-dev \
    libx11-dev \
    libxext-dev \
    libxrandr-dev \
    libxcursor-dev \
    libxi-dev \
    libxfixes-dev \
    libxss-dev \
    libwayland-dev \
    libxkbcommon-dev \
    libasound2-dev \
    libpulse-dev \
    libdbus-1-dev \
    libudev-dev \
    python3 \
    python3-pip \
    python3-venv \
    zip \
    gzip \
    git-lfs \
    ccache \
    && git lfs install --system \
    && rm -rf /var/lib/apt/lists/*

# Python virtual environment for CI (/root/.venv)
# COPY file/path/to/requirements.txt /tmp/requirements.txt
# RUN python3 -m venv /root/.venv \
#     && /root/.venv/bin/pip install --no-cache-dir --upgrade pip \
#     && /root/.venv/bin/pip install --no-cache-dir -r /tmp/requirements.txt

# ==========================================
# Dev Container stage - local developers
# ==========================================
FROM base AS devcontainer

# Developer-specific packages
RUN apt-get update && apt-get install -y --no-install-recommends \
    sudo \
    gdb-multiarch \
    && rm -rf /var/lib/apt/lists/*

# Add non-root 'igor' user with access to /opt/wonderful
RUN userdel -r ubuntu \
    && useradd -m igor \
    && chown -R igor:igor /opt/wonderful

RUN echo "igor ALL=(ALL) NOPASSWD:ALL" > /etc/sudoers.d/igor \
    && chmod 0440 /etc/sudoers.d/igor \
    && visudo -c -f /etc/sudoers.d/igor

USER igor

# venv environment for 'igor' (/home/igor/.venv)
RUN python3 -m venv "$HOME/.venv" \
    && "$HOME/.venv/bin/pip" install --no-cache-dir --upgrade pip
    # && "$HOME/.venv/bin/pip" install --no-cache-dir -r /tmp/requirements.txt

CMD ["/bin/bash"]
