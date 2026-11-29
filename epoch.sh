#!/bin/sh
# Prints the epoch to embed in the version.

cd "$(dirname "$0")" || exit 1
if [ -f .epoch ]; then                       # inside a release tarball
    cat .epoch
elif [ -n "$SOURCE_DATE_EPOCH" ]; then       # reproducible-build convention
    echo "$SOURCE_DATE_EPOCH"
elif t=$(git log -1 --format=%ct 2>/dev/null) && [ -n "$t" ]; then
    echo "$t"                                # last commit time
else
    date +%s
fi
