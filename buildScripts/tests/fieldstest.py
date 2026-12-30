import subprocess
import sys
import os
from typing import Iterable
import datetime

def get_files(dir_path: str) -> Iterable[str]:
	return sorted(os.path.join(d, file) for d, ns, f in os.walk(os.path.expanduser(dir_path)) for file in f)

if __name__=='__main__':
	sys.stdout.reconfigure(encoding='utf-8')
	bin_path = sys.argv[1]
	fields = [f for f in get_files(sys.argv[2]) if f.lower().endswith('.qrs')]
	if not fields:
		print(f"No QRS fixtures found in {sys.argv[2]}", file=sys.stderr)
		sys.exit(1)
	num_failed_tests = 0
	print("Start test")
	for f in fields:
		begin_time = datetime.datetime.now()
		print(f"Test {f}", flush=True)
		output = subprocess.run([bin_path, '-b', '-s', '5', f], capture_output=True,
			encoding='utf-8', errors='replace')
		elapsed = datetime.datetime.now() - begin_time
		if output.returncode == 0:
			print(f"PASS ({elapsed})", flush=True)
		else:
			print(f"FAIL: exit code {output.returncode} ({elapsed})")
			if output.stdout:
				print(output.stdout.rstrip())
			if output.stderr:
				print(output.stderr.rstrip())
			num_failed_tests += 1
			sys.stdout.flush()
	if num_failed_tests == 0:
		sys.exit(0)
	else:
		sys.exit(1)
