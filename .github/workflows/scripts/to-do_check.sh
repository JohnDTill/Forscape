#!/usr/bin/env bash
set -uo pipefail

grep --exclude=to-do_check.sh \
     --exclude-dir=.git \
     --exclude-dir=external \
     -rnwE "${GITHUB_WORKSPACE:-.}" -i -e "TODO|DO THIS"
status=$?

if [ "$status" -eq 0 ]; then
    printf "\nPlease clean up unfinished \"TODO\" / \"DO THIS\" tasks before merging to main.\n"
    exit 1
elif [ "$status" -ge 2 ]; then
    printf "\ngrep failed with exit code %d.\n" "$status" >&2
    exit "$status"
fi
