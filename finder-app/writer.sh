#!/bin/sh

if [ "$#" -lt 2 ]; then
    echo "Error: writefile and writestr are not specified. expected: ./writer.sh <writefile> <writestr>" >&2
    exit 1
fi

writefile=$1
writestr=$2
writedir=$(dirname "$writefile")

if ! mkdir -p "$writedir"; then
    exit 1
fi

if ! printf '%s\n' "$writestr" > "$writefile"; then
    exit 1
fi
