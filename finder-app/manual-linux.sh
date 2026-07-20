#!/bin/bash
# Build an ARM64 Linux kernel and a minimal BusyBox initramfs for QEMU.
# The script is intentionally non-interactive except for sudo authentication.

set -e
set -u

# Use the course default output directory when no argument is supplied.
OUTDIR=${1:-/tmp/aeld}
KERNEL_REPO=https://git.kernel.org/pub/scm/linux/kernel/git/stable/linux.git
KERNEL_VERSION=v5.15.163
BUSYBOX_REPO=https://git.busybox.net/busybox
BUSYBOX_VERSION=1_33_1
FINDER_APP_DIR=$(realpath "$(dirname "$0")")
ARCH=arm64
# Allow an explicit CROSS_COMPILE value while retaining the course default.
CROSS_COMPILE=${CROSS_COMPILE:-aarch64-none-linux-gnu-}

# realpath -m makes the path absolute even before the directory exists.
OUTDIR=$(realpath -m "$OUTDIR")
LINUX_DIR="${OUTDIR}/linux-stable"
BUSYBOX_DIR="${OUTDIR}/busybox"
ROOTFS="${OUTDIR}/rootfs"
KERNEL_IMAGE="${LINUX_DIR}/arch/${ARCH}/boot/Image"

echo "Using output directory ${OUTDIR}"

# Fail early with a useful message when a required host tool is unavailable.
require_command()
{
    if ! command -v "$1" >/dev/null 2>&1; then
        echo "ERROR: required command '$1' was not found" >&2
        exit 1
    fi
}

require_command git
require_command make
require_command cpio
require_command gzip
require_command "${CROSS_COMPILE}gcc"
require_command "${CROSS_COMPILE}readelf"

# Create the requested output location and confirm it is usable.
if ! mkdir -p "$OUTDIR" || [ ! -d "$OUTDIR" ]; then
    echo "ERROR: could not create output directory ${OUTDIR}" >&2
    exit 1
fi

# Download only the required kernel tag when it is not already available.
if [ ! -d "${LINUX_DIR}/.git" ]; then
    echo "Cloning Linux ${KERNEL_VERSION} into ${LINUX_DIR}"
    git clone --depth 1 --single-branch --branch "$KERNEL_VERSION" \
        "$KERNEL_REPO" "$LINUX_DIR"
fi

echo "Building the ARM64 Linux kernel"
git -C "$LINUX_DIR" checkout "$KERNEL_VERSION"
make -C "$LINUX_DIR" ARCH="$ARCH" CROSS_COMPILE="$CROSS_COMPILE" defconfig
make -C "$LINUX_DIR" -j"$(nproc)" ARCH="$ARCH" \
    CROSS_COMPILE="$CROSS_COMPILE" Image

# QEMU helper scripts expect the kernel image directly under OUTDIR.
cp "$KERNEL_IMAGE" "${OUTDIR}/Image"

echo "Creating a fresh root filesystem staging directory"
if [ -d "$ROOTFS" ]; then
    # A previous run makes this tree root-owned before creating the archive.
    sudo rm -rf "$ROOTFS"
fi

# These directories form the minimum conventional Linux filesystem layout.
mkdir -p "$ROOTFS"/{bin,dev,etc,home,lib,lib64,mnt,proc,root,sbin,sys,tmp,usr/bin,usr/lib,usr/sbin,var/log}
chmod 1777 "$ROOTFS/tmp"

# Clone BusyBox once and reuse the checkout for later incremental builds.
if [ ! -d "${BUSYBOX_DIR}/.git" ]; then
    echo "Cloning BusyBox ${BUSYBOX_VERSION} into ${BUSYBOX_DIR}"
    git clone "$BUSYBOX_REPO" "$BUSYBOX_DIR"
fi

git -C "$BUSYBOX_DIR" checkout "$BUSYBOX_VERSION"

echo "Building and installing BusyBox into the root filesystem"
make -C "$BUSYBOX_DIR" ARCH="$ARCH" CROSS_COMPILE="$CROSS_COMPILE" distclean
make -C "$BUSYBOX_DIR" ARCH="$ARCH" CROSS_COMPILE="$CROSS_COMPILE" defconfig
make -C "$BUSYBOX_DIR" -j"$(nproc)" ARCH="$ARCH" \
    CROSS_COMPILE="$CROSS_COMPILE"
make -C "$BUSYBOX_DIR" ARCH="$ARCH" CROSS_COMPILE="$CROSS_COMPILE" \
    CONFIG_PREFIX="$ROOTFS" install

echo "Copying BusyBox runtime libraries"
SYSROOT=$("${CROSS_COMPILE}gcc" -print-sysroot)
if [ -z "$SYSROOT" ] || [ ! -d "$SYSROOT" ]; then
    echo "ERROR: cross-compiler returned an invalid sysroot: ${SYSROOT}" >&2
    exit 1
fi

# Copy the ELF interpreter to the same absolute path expected by BusyBox.
INTERPRETER=$("${CROSS_COMPILE}readelf" -l "${BUSYBOX_DIR}/busybox" | \
    sed -n 's@.*interpreter: \(.*\)]@\1@p')
if [ -z "$INTERPRETER" ]; then
    echo "ERROR: could not determine the BusyBox ELF interpreter" >&2
    exit 1
fi

INTERPRETER_SOURCE=$("${CROSS_COMPILE}gcc" \
    -print-file-name="$(basename "$INTERPRETER")")
if [ ! -f "$INTERPRETER_SOURCE" ]; then
    echo "ERROR: could not find ${INTERPRETER} using the cross-compiler" >&2
    exit 1
fi
mkdir -p "${ROOTFS}$(dirname "$INTERPRETER")"
cp -L "$INTERPRETER_SOURCE" "${ROOTFS}${INTERPRETER}"

# Copy each shared library listed in BusyBox's dynamic section.
while read -r library; do
    library_source=$("${CROSS_COMPILE}gcc" -print-file-name="$library")
    if [ ! -f "$library_source" ]; then
        echo "ERROR: could not find BusyBox dependency ${library}" >&2
        exit 1
    fi

    # AArch64 toolchains use either /lib or /lib64 as their default location.
    # Installing the small runtime set in both keeps the initramfs portable.
    cp -L "$library_source" "${ROOTFS}/lib/${library}"
    cp -L "$library_source" "${ROOTFS}/lib64/${library}"
done < <("${CROSS_COMPILE}readelf" -d "${BUSYBOX_DIR}/busybox" | \
    sed -n 's/.*Shared library: \[\(.*\)\]/\1/p')

echo "Creating required device nodes"
sudo mknod -m 666 "${ROOTFS}/dev/null" c 1 3
sudo mknod -m 600 "${ROOTFS}/dev/console" c 5 1

echo "Cross-compiling the writer utility"
make -C "$FINDER_APP_DIR" clean
make -C "$FINDER_APP_DIR" CROSS_COMPILE="$CROSS_COMPILE"

# Install the Assignment 2 application and scripts in the target home folder.
cp "${FINDER_APP_DIR}/writer" "$ROOTFS/home/"
cp "${FINDER_APP_DIR}/finder.sh" "$ROOTFS/home/"
cp "${FINDER_APP_DIR}/finder-test.sh" "$ROOTFS/home/"
cp "${FINDER_APP_DIR}/autorun-qemu.sh" "$ROOTFS/home/"
mkdir -p "$ROOTFS/home/conf"
cp "${FINDER_APP_DIR}/../conf/username.txt" "$ROOTFS/home/conf/"
cp "${FINDER_APP_DIR}/../conf/assignment.txt" "$ROOTFS/home/conf/"
chmod +x "$ROOTFS/home/"*.sh "$ROOTFS/home/writer"

# The archive must contain root-owned files even when built by a normal user.
sudo chown -R root:root "$ROOTFS"

echo "Creating ${OUTDIR}/initramfs.cpio.gz"
(
    cd "$ROOTFS"
    find . -print0 | cpio --null -ov --format=newc | gzip -9
) > "${OUTDIR}/initramfs.cpio.gz"

echo "Build complete"
echo "Kernel:    ${OUTDIR}/Image"
echo "Initramfs: ${OUTDIR}/initramfs.cpio.gz"
