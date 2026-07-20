#!/bin/bash
# Install host packages needed to build Linux/BusyBox and boot ARM64 QEMU.

set -e

sudo apt-get update
sudo apt-get install -y \
    bc \
    bison \
    build-essential \
    cpio \
    file \
    flex \
    git \
    libelf-dev \
    libssl-dev \
    qemu-system-arm \
    rsync \
    u-boot-tools

# The course aarch64-none-linux-gnu toolchain is installed separately.
echo "Host build dependencies installed"
