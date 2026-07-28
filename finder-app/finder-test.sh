#!/bin/sh
# Tester script for assignment 1 and assignment 2
# Author: Siddhant Jajoo

set -e
set -u

NUMFILES=10
WRITESTR=AELD_IS_FUN
WRITEDIR=/tmp/aeld-data


SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
CONF_DIR=${FINDER_CONF_DIR:-/etc/finder-app/conf}


RESULT_FILE=/tmp/assignment4-result.txt


if [ ! -r "${CONF_DIR}/username.txt" ] || [ ! -r "${CONF_DIR}/assignment.txt" ]
then
	CONF_DIR="${SCRIPT_DIR}/../conf"
fi

username=$(cat "${CONF_DIR}/username.txt") || exit 1

if [ $# -ge 1 ]
then
	NUMFILES=$1
else
	echo "Using default value ${NUMFILES} for number of files to write"
fi

if [ $# -ge 2 ]
then
	WRITESTR=$2
else
	echo "Using default value ${WRITESTR} for string to write"
fi

if [ $# -ge 3 ]
then
	WRITEDIR=/tmp/aeld-data/$3
fi

MATCHSTR="The number of files are ${NUMFILES} and the number of matching lines are ${NUMFILES}"

echo "Writing ${NUMFILES} files containing string ${WRITESTR} to ${WRITEDIR}"

rm -rf "${WRITEDIR}"

assignment=$(cat "${CONF_DIR}/assignment.txt") || exit 1

if [ "$assignment" != 'assignment1' ]
then
	mkdir -p "$WRITEDIR"

	if [ -d "$WRITEDIR" ]
	then
		echo "$WRITEDIR created"
	else
		exit 1
	fi
fi

for i in $(seq 1 "$NUMFILES")
do
	writer "$WRITEDIR/${username}$i.txt" "$WRITESTR"
done

OUTPUTSTRING=$(finder.sh "$WRITEDIR" "$WRITESTR")

printf '%s\n' "$OUTPUTSTRING" > "$RESULT_FILE"

# remove temporary directories
rm -rf /tmp/aeld-data

if printf '%s\n' "$OUTPUTSTRING" | grep -F "$MATCHSTR"
then
	echo "success"
	exit 0
else
	echo "failed: expected  ${MATCHSTR} in ${OUTPUTSTRING} but instead found"
	exit 1
fi
