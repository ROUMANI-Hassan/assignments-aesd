#!/bin/sh
# QEMU starts this script as PID 1 for automated application validation.

# Work from /home so relative paths in finder-test.sh resolve correctly.
cd "$(dirname "$0")" || exit 1

./finder-test.sh
rc=$?

if [ "$rc" -eq 0 ]; then
    # The host-side validation waits for this exact success message.
    echo "Completed with success!!"
else
    echo "Completed with failure, failed with rc=${rc}"
fi

exec /bin/sh
