#!/bin/bash
set -euo pipefail

symbols="$RUNNER_TEMP/installer-symbols"
diagnostics="$RUNNER_TEMP/installer-crashes"
cores="$RUNNER_TEMP/installer-cores"
export DEBUGINFOD_URLS=

build_id() {
	readelf -n "$1" | awk '/Build ID:/ {print $3}'
}

case "$1" in
setup)
	mkdir -p "$diagnostics" "$cores"
	tar -xzf "$symbols/linux-installer-symbols.tar.gz" -C "$symbols"
	if [[ -n $(find "$APP_DIR" -name '*.debug' -print -quit) ]]; then
		echo 'Unexpected .debug file in the installed release.' >&2
		exit 1
	fi
	for elf in "$TWOD_EXEC_NAME" "$LIB_DIR/librobots-2d-model.so.1"; do
		id=$(build_id "$elf")
		[[ $id =~ ^[0-9a-f]{3,}$ ]]
		sym="$symbols/.build-id/${id:0:2}/${id:2}.debug"
		# A debug sidecar has no interpreter string; readelf still reports its Build ID.
		[[ $(build_id "$sym" 2>/dev/null) == "$id" ]]
		readelf -SW "$sym" | grep '\.debug_info' >/dev/null
		if readelf -SW "$elf" | grep '\.debug_' >/dev/null; then
			echo "Unexpected debug sections in $elf" >&2
			exit 1
		fi
	done

	printf 'INSTALLER_TEST_SHELL_FLAGS=-ec\n' >> "$GITHUB_ENV"
	# This setting is shared with the host, including in privileged job containers.
	sysctl -n kernel.core_pattern > "$cores/previous-pattern"
	# %f is the executable basename, unlike %e which can be the crashing thread's name.
	sudo sysctl -w "kernel.core_pattern=$cores/core.%f.%p"
	ulimit -c 1048576
	printf 'ulimit -c 1048576\n' > "$cores/bash-env"
	printf 'BASH_ENV=%s\n' "$cores/bash-env" >> "$GITHUB_ENV"
	;;
report)
	shopt -s nullglob
	dumps=("$cores"/core.2D-model.*)
	for core in "${dumps[@]}"; do
		name=${core##*/}
		gdb -nx --batch -iex 'set auto-load off' \
			-iex "set debug-file-directory $symbols" -ex 'set width 0' \
			-ex 'thread apply all bt' -ex 'info sharedlibrary' "$TWOD_EXEC_NAME" "$core" \
			> "$diagnostics/$name.txt" 2>&1 || true
		mv "$core" "$diagnostics/$name"
	done
	[[ ${#dumps[@]} -eq 0 ]]
	;;
restore)
	if [[ -f "$cores/previous-pattern" ]]; then
		sudo sysctl -w "kernel.core_pattern=$(<"$cores/previous-pattern")"
	fi
	;;
esac
