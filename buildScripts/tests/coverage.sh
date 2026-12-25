#!/bin/bash
set -euo pipefail

if [[ $# -lt 1 || ! -f "$1/Makefile" ]]; then
	echo "Usage: bash $0 <instrumented shadow build directory> [test command ...]" >&2
	exit 2
fi

root=$(git -C "$(dirname -- "${BASH_SOURCE[0]}")" rev-parse --show-toplevel)
build=$(realpath -- "$1")
shift
if [[ "$build" == "$root" || -z $(find "$build" -name '*.gcno' -print -quit) ]]; then
	echo "Use a separate shadow build configured with CONFIG+=debug or CONFIG+=coverage." >&2
	exit 2
fi

if [[ $# -eq 0 ]]; then
	set -- make check -k -s
fi
objects=$(realpath -e -- "$build/${COVERAGE_OBJECT_DIR:-.}")
if [[ ! -d "$objects" || ( "$objects" != "$build" && "$objects" != "$build/"* ) ]]; then
	echo 'COVERAGE_OBJECT_DIR must be a directory relative to the shadow build.' >&2
	exit 2
fi
gcovr=${GCOVR:-gcovr}
command -v "$gcovr" >/dev/null || { echo "Install gcovr 8.6 before collecting coverage." >&2; exit 2; }
export QT_QPA_PLATFORM=${QT_QPA_PLATFORM:-minimal}
export PYTHONQT_RUN_ONLY_MEMORY_TESTS=${PYTHONQT_RUN_ONLY_MEMORY_TESTS:-true}

# qmake's build can run instrumented tools (e.g. qrxc). Count only the requested test command.
find "$build" -name '*.gcda' -type f -delete
(cd "$build" && "$@")
if [[ -z $(find "$build" -name '*.gcda' -print -quit) ]]; then
	echo "The test command did not produce coverage counters in $build." >&2
	exit 2
fi

report=$(mktemp -d "$build/.coverage.XXXXXX")
trap 'rm -rf -- "$report"' EXIT
mkdir "$report/html"
cd "$root"
source_filter=${COVERAGE_FILTER:-^(plugins|qrgraph|qrgui|qrkernel|qrmc|qrrepo|qrtext|qrutils|qrxc)/}
"$gcovr" --root "$root" -j "${COVERAGE_JOBS:-4}" \
	--filter "$source_filter" --exclude '^qrtest/' \
	--exclude '(^|.*/)(thirdparty|generated)/' \
	--exclude '(^|.*/)(moc_|qrc_|ui_)' \
	--gcov-exclude-directories '(.*/)?thirdparty$' \
	--exclude-throw-branches --exclude-unreachable-branches \
	--json "$report/coverage.json" --json-summary "$report/summary.json" \
	--html-details "$report/html/index.html" "$objects"

python3 - "$report" "$gcovr" "$source_filter" "$@" <<'PY'
import json
import os
import shlex
import subprocess
import sys
from collections import defaultdict
from pathlib import Path

report = Path(sys.argv[1])
summary = json.loads((report / 'summary.json').read_text())
if not summary['line_covered']:
    sys.exit('No executed lines matched the coverage filter.')


def output(*args):
    return subprocess.check_output(args, text=True).strip()


metadata = {
    'commit': output('git', 'rev-parse', 'HEAD'),
    'command': sys.argv[4:],
    'source_filter': sys.argv[3],
    'object_directory': os.environ.get('COVERAGE_OBJECT_DIR') or '.',
    'gcov': output(*shlex.split(os.environ.get('GCOV') or 'gcov'), '--version').splitlines()[0],
    'gcovr': output(sys.argv[2], '--version').splitlines()[0],
}
(report / 'metadata.json').write_text(json.dumps(metadata, indent=2) + '\n')

metrics = ('line_covered', 'line_total', 'branch_covered', 'branch_total')
modules = defaultdict(lambda: [0] * len(metrics))
for item in summary['files']:
    parts = Path(item['filename']).parts
    # Separate the large robotics areas instead of treating plugins as one module.
    module = parts[0]
    if parts[:2] == ('plugins', 'robots'):
        depth = 4 if parts[2] in ('checker', 'common', 'generators', 'interpreters') else 3
        module = '/'.join(parts[:-1][:depth])
    for index, metric in enumerate(metrics):
        modules[module][index] += item[metric]


def fraction(covered, total):
    return f'{covered}/{total} ({covered / total:.1%})' if total else '—'


lines = ['### Test coverage', '', '| Module | Lines | Branches |', '| --- | ---: | ---: |']
for module, counts in [('**Total**', [summary[key] for key in metrics]), *sorted(modules.items())]:
    lines.append(f'| {module} | {fraction(*counts[:2])} | {fraction(*counts[2:])} |')
(report / 'summary.md').write_text('\n'.join(lines) + '\n')
PY

rm -rf -- "$build/coverage"
mv -- "$report" "$build/coverage"
cat "$build/coverage/summary.md"
echo "Coverage report: $build/coverage/html/index.html"
