#!/bin/bash
set -euo pipefail

symbols="$RUNNER_TEMP/installer-symbols"
diagnostics="$RUNNER_TEMP/installer-crashes"
cores="$RUNNER_TEMP/installer-cores"

build_id() {
	readelf -n "$1" | awk '/Build ID:/ {print $3}'
}

backtrace() {
	gdb -nx --batch -iex 'set debuginfod enabled off' -iex "set debug-file-directory $symbols" -ex 'set width 0' \
		-ex 'thread apply all bt' -ex 'info sharedlibrary' "$TWOD_EXEC_NAME" "$1"
}

case "$1" in
verify)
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
		[[ $(build_id "$sym") == "$id" ]]
		readelf -SW "$sym" | grep '\.debug_info' >/dev/null
		if readelf -SW "$elf" | grep '\.debug_' >/dev/null; then
			echo "Unexpected debug sections in $elf" >&2
			exit 1
		fi
	done

	# Read a snapshot back through GDB to prove symbol lookup in the installed shared library.
	probe="$cores/symbol-probe.core"
	trap 'rm -f -- "$probe"' EXIT
	gdb -nx --batch -ex 'set debuginfod enabled off' -ex "set debug-file-directory $symbols" \
		-ex 'set disable-randomization off' -ex 'set breakpoint pending on' \
		-ex 'break twoDModel::model::Model::Model' -ex run -ex "generate-core-file $probe" \
		--args "$TWOD_EXEC_NAME" --close -s 5 \
		"$GITHUB_WORKSPACE/qrtest/trikStudioSimulatorTests/solutions/gripperDelivery.qrs" \
		> "$diagnostics/symbol-probe.log" 2>&1
	backtrace "$probe" > "$diagnostics/symbol-probe.txt" 2>&1
	grep -F 'Model::Model' "$diagnostics/symbol-probe.txt" >/dev/null
	grep -E 'model\.cpp:[0-9]+' "$diagnostics/symbol-probe.txt"
	;;
enable)
	# This experiment runs installer tests on a dedicated Ubuntu-hosted VM, outside a container.
	sysctl -n kernel.core_pattern > "$cores/previous-pattern"
	# %E identifies the executable even if a crashing worker has a different thread name.
	sudo sysctl -w "kernel.core_pattern=$cores/core.%E.%p"
	ulimit -c 1048576
	# Check the kernel path independently from the GDB-generated symbol probe.
	if bash -c 'kill -ABRT "$$"'; then
		exit 1
	fi
	compgen -G "$cores/core.*!bash.*" >/dev/null
	rm -f -- "$cores"/core.*\!bash.*
	printf 'ulimit -c 1048576\n' > "$cores/bash-env"
	printf 'BASH_ENV=%s\n' "$cores/bash-env" >> "$GITHUB_ENV"
	;;
report)
	shopt -s nullglob
	dumps=("$cores"/core.*\!2D-model.*)
	for core in "${dumps[@]}"; do
		name="core.2D-model.${core##*.}"
		backtrace "$core" > "$diagnostics/$name.txt" 2>&1 || true
		mv "$core" "$diagnostics/$name"
	done
	# A later scenario can overwrite the exit status in an installer test loop.
	[[ ${#dumps[@]} -eq 0 ]]
	;;
restore)
	if [[ -f "$cores/previous-pattern" ]]; then
		sudo sysctl -w "kernel.core_pattern=$(<"$cores/previous-pattern")"
	fi
	;;
esac
