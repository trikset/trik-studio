#!/bin/bash
set -euo pipefail

export QT_QPA_PLATFORM=${QT_QPA_PLATFORM:-minimal}

if [ "$(uname)" = "Linux" ] && [ -e /proc/sys/vm/mmap_rnd_bits ]; then
	# ASan in older toolchains is incompatible with high-entropy ASLR on newer
	# kernels and may crash randomly. Lower the entropy to the supported value.
	if command -v sudo >/dev/null 2>&1; then
		sudo sysctl vm.mmap_rnd_bits=28 || true
	elif [ "$(id -u)" -eq 0 ]; then
		sysctl vm.mmap_rnd_bits=28 || true
	fi
fi

repo_root="$(realpath "$(dirname "${BASH_SOURCE[0]}")/../..")"
cat "${repo_root}/qrgui/mainWindow/lsan.supp" \
	"${repo_root}/plugins/robots/thirdparty/trikRuntime/trikRuntime/resources/lsan.supp" \
	> "$PWD/bin/lsan.supp"

export ASAN_OPTIONS=$(if [[ $RUNNER_OS == Linux ]]; then echo 'detect_leaks=1:'; else echo -n ''; fi)detect_stack_use_after_return=1:fast_unwind_on_malloc=0
export LSAN_OPTIONS=suppressions=$PWD/bin/lsan.supp:print_suppressions=0
export DISPLAY=:0
export TRIK_PYTHONPATH=${TRIK_PYTHONPATH:-$(python3.${TRIK_PYTHON3_VERSION_MINOR} -c 'import sys; import os; print(os.pathsep.join(sys.path))')}
export PYTHONMALLOC=${PYTHONMALLOC:-malloc}
export PYTHONIOENCODING=utf-8
env


first_error=0

record_error() {
	if [ "$1" -ne 0 ] && [ "$first_error" -eq 0 ]; then
		first_error="$1"
	fi
}

if [[ ${COLLECT_COVERAGE:-false} == true ]]; then
	# Exclude counters from build-time tools such as qrxc.
	find "$PWD" -name '*.gcda' -type f -delete
fi
if PYTHONQT_RUN_ONLY_MEMORY_TESTS=true make check -k -s; then
	if [[ ${COLLECT_COVERAGE:-false} == true ]]; then
		build_dir="$PWD"
		mkdir -p "$build_dir/coverage/html"
		(cd "$repo_root" && gcovr --root . -j 4 \
			--filter '^(plugins|qrgraph|qrgui|qrkernel|qrmc|qrrepo|qrtext|qrutils|qrxc)/' \
			--exclude '(.*/)?(thirdparty|generated)/' --exclude '(.*/)?(moc_|qrc_|ui_)' \
			--gcov-exclude-directories '(.*/)?thirdparty$' \
			--exclude-throw-branches --exclude-unreachable-branches \
			--json "$build_dir/coverage/coverage.json" --json-summary "$build_dir/coverage/summary.json" \
			--html-details "$build_dir/coverage/html/index.html" \
			--markdown-summary "$build_dir/coverage/summary.md" "$build_dir") || record_error $?
	fi
else
	record_error $?
fi
(cd bin && eval "$TESTS") || record_error $?

diagram_archive=testing_small_with_nxt.7z
archive_ok=0
if [ -r "$diagram_archive" ] || bash "$repo_root/buildScripts/github/download-diagram-tests.sh" "$diagram_archive"; then
	if which 7z &> /dev/null; then
		if 7z -y x "$diagram_archive"; then
			archive_ok=1
		else
			record_error $?
		fi
	else
		if 7za -y x "$diagram_archive"; then
			archive_ok=1
		else
			record_error $?
		fi
	fi
else
	record_error $?
fi

if [ "$archive_ok" -eq 1 ]; then
	python3.${TRIK_PYTHON3_VERSION_MINOR} "$(dirname $(realpath ${BASH_SOURCE[0]}))"/../tests/fieldstest.py bin/2D-model testing_small || record_error $?
fi

XML_PREPOCESSOR_TEST_DIR="$(dirname $(realpath ${BASH_SOURCE[0]}))"/../tests/xml-preprocessor-tests/
XML_PREPOCESSOR_OUTPUT_FILE="$PWD/system_library.xml"
XML_PREPOCESSOR_TEST_FILE="$XML_PREPOCESSOR_TEST_DIR/system_library.qrs"
XML_PREPOCESSOR_EXPECTED_FILE="$XML_PREPOCESSOR_TEST_DIR/system_library_expected.xml"
rm -f "$XML_PREPOCESSOR_OUTPUT_FILE"
TRIK_PREPROCESSOR_XML_OUTPUT="$XML_PREPOCESSOR_OUTPUT_FILE" bin/2D-model --close "$XML_PREPOCESSOR_TEST_FILE" || true
diff "$XML_PREPOCESSOR_OUTPUT_FILE" "$XML_PREPOCESSOR_EXPECTED_FILE" || record_error $?

exit "$first_error"
