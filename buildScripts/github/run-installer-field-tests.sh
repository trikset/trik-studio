#!/usr/bin/env bash
set -u
shopt -s nullglob

mode=${1:-}
case "$mode" in
    diagram) projects=("$GITHUB_WORKSPACE"/testing_small/*.qrs) ;;
    javascript|python|embedded-js|embedded-py) projects=("$GITHUB_WORKSPACE"/tests/*.qrs) ;;
    *) printf 'Unknown installer test mode: %s\n' "$mode" >&2; exit 2 ;;
esac

if ((${#projects[@]} == 0)); then
    printf 'No QRS fixtures found for installer test mode: %s\n' "$mode" >&2
    exit 1
fi

failed=0
record_failure() {
    printf '%s (%s) failed for %s (exit %s)\n' "$1" "$mode" "$project" "$2" >&2
    failed=1
}

for project in "${projects[@]}"; do
    case "$mode" in
        diagram)
            "$TWOD_EXEC_NAME" --close -s 5 "$project" || record_failure 2D-model "$?"
            ;;
        javascript|python)
            extension=js
            if [[ $mode == python ]]; then extension=py; fi
            PATH="" "$TWOD_EXEC_NAME" --generate-path "$project.$extension" --generate-mode "$mode" \
                --close -s 5 --script-path "$project.$extension" -m script "$project" \
                || record_failure 2D-model "$?"
            ;;
        embedded-js|embedded-py)
            extension=${mode#embedded-}
            PATH="" "$PATCHER_NAME" -s "$project.$extension" "$project" || {
                record_failure patcher "$?"
                continue
            }
            PATH="" "$TWOD_EXEC_NAME" --close -s 5 -m script "$project" || record_failure 2D-model "$?"
            ;;
    esac
done
exit "$failed"
