#!/usr/bin/env bash
set -u
shopt -s nullglob

mode=${1:-}
case "$mode" in
    diagram) projects=("$GITHUB_WORKSPACE"/testing_small/*.qrs) ;;
    javascript|python|embedded-js|embedded-py) projects=("$GITHUB_WORKSPACE"/tests/*.qrs) ;;
    nxt) projects=("$GITHUB_WORKSPACE"/nxt/*.qrs) ;;
    ev3)
        fixture="$GITHUB_WORKSPACE/buildScripts/tests/ev3_mega.qrs"
        if [[ ! -f "$fixture" ]]; then
            printf 'Missing EV3 fixture: %s\n' "$fixture" >&2
            exit 1
        fi
        projects=("$fixture")
        lmsasm=$(find "$APP_DIR" -name lmsasm -type f -print -quit) || exit 1
        if [[ -z "$lmsasm" ]]; then
            printf 'lmsasm not found in %s\n' "$APP_DIR" >&2
            exit 1
        fi
        ;;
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

check_output() {
    if [[ ! -s "$1" ]]; then
        printf '%s did not produce a nonempty file: %s\n' "$mode" "$1" >&2
        failed=1
        return 1
    fi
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
        nxt|ev3)
            if [[ $mode == nxt ]]; then
                output="$project.c"
                outputs=("$output")
            else
                output="$project.lms"
                rbf="$project.rbf"
                outputs=("$output" "$rbf")
            fi
            rm -f "${outputs[@]}" || { record_failure rm "$?"; continue; }
            "$TWOD_EXEC_NAME" --generate-mode "$mode" --generate-path "$output" \
                --only-generate "$project" || { record_failure 2D-model "$?"; continue; }
            check_output "$output" || continue
            if [[ $mode == ev3 ]]; then
                "$lmsasm" -output "$rbf" "$output" || { record_failure lmsasm "$?"; continue; }
                check_output "$rbf" || continue
                rm -f "${outputs[@]}" || record_failure rm "$?"
            fi
            ;;
    esac
done
exit "$failed"
