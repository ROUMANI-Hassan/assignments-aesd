#!/bin/sh

if [ "$#" -lt 2 ]; then
    echo "Error: filesdir and searchstr are not specified. expected: ./finder.sh <filesdir> <searchstr>" >&2
    exit 1
fi

filesdir=$1
searchstr=$2

if [ ! -d "$filesdir" ]; then
    exit 1
fi

num_files=$(find "$filesdir" -type f | wc -l)
num_matching_lines=$(grep -r "$searchstr" "$filesdir" 2>/dev/null | wc -l)

echo "Found $num_files files and $num_matching_lines matching lines"
