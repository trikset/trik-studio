#!/bin/bash
# Copyright 2015 CyberTech Labs Ltd.
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

cd "$(dirname "$0")"

rm -f failed-tests

if ! [ -f ./check-solution.sh ]; then
	echo "No 'check-solution.sh' script in current directory, tests can not run. Check your build configuration."
	exit 1
fi

if ! [ -d solutions ]; then
	echo "No 'solutions' directory found, no tests to run. Check your build configuration."
	exit 1
fi

status=0
python=python3${TRIK_PYTHON3_VERSION_MINOR:+.${TRIK_PYTHON3_VERSION_MINOR}}

echo "Checking simulator exit code after a field error..."
if ! "$python" ./check-runner-exit-code.py; then
	status=1
fi

# Script-mode runs leave lastCode.js/lastCode.py next to the QRS fixtures.
shopt -s nullglob
solutions=(solutions/*.qrs)
if [ "${#solutions[@]}" -eq 0 ]; then
	echo "No QRS fixtures in solutions. Check your build configuration."
	exit 1
fi

for solution in "${solutions[@]}"; do
	name=${solution##*/}
	echo "Running tests on: $name..."
	if (. ./check-solution.sh "$solution"); then
		if failure=$("$python" ./check-field-reports.py "$solution" 2>&1); then
			continue
		fi
	else
		failure=$(cat report 2>/dev/null || echo "Checker failed without a report.")
	fi
	{
		echo "Test $name failed, failed log is:"
		printf '%s\n' "$failure"
		echo "=================="
	} | tee -a failed-tests
	status=1
done

if [ -f failed-tests ]; then
	cat failed-tests
fi

exit $status
