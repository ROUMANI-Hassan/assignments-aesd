#!/bin/bash
# Boot QEMU and automatically run /home/autorun-qemu.sh inside the guest.

set -e

OUTDIR=${1:-/tmp/aeld}
OUTDIR=$(realpath -m "$OUTDIR")
KERNEL_IMAGE="${OUTDIR}/Image"
INITRD_IMAGE="${OUTDIR}/initramfs.cpio.gz"

if [ ! -f "$KERNEL_IMAGE" ]; then
    echo "Missing kernel image at ${KERNEL_IMAGE}" >&2
    exit 1
fi

if [ ! -f "$INITRD_IMAGE" ]; then
    echo "Missing initrd image at ${INITRD_IMAGE}" >&2
    exit 1
fi

echo "Booting the kernel and automated finder application"
# The multiplexed serial device writes output both to this terminal and serial.log.
qemu-system-aarch64 \
    -m 256M \
    -M virt \
    -cpu cortex-a53 \
    -nographic \
    -smp 1 \
    -kernel "$KERNEL_IMAGE" \
    -chardev "stdio,id=char0,mux=on,logfile=${OUTDIR}/serial.log,signal=off" \
    -serial chardev:char0 \
    -mon chardev=char0 \
    -append "rdinit=/home/autorun-qemu.sh console=ttyAMA0" \
    -initrd "$INITRD_IMAGE"
