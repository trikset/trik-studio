import json
import sys
from pathlib import Path


def check_report(path):
    try:
        with path.open(encoding="utf-8") as stream:
            entries = json.load(stream)
        if not isinstance(entries, list) or not all(isinstance(entry, dict) for entry in entries):
            raise ValueError("expected an array of objects")
    except (OSError, ValueError) as error:
        print(f"{path}: invalid or missing field report: {error}", file=sys.stderr)
        return False

    passed = True
    for entry in entries:
        if entry.get("level") == "error":
            print(f"{path}: {entry.get('message', 'field failed')}", file=sys.stderr)
            passed = False
    return passed


def main(solution):
    # Match check-solution.sh: the first existing fields root wins.
    roots = (solution.parent / "fields", Path("fields"), Path("../fields"))
    fields_root = next((root for root in roots if root.is_dir()), roots[-1])
    fields = fields_root / solution.stem
    names = [field.stem for field in sorted(fields.glob("*.xml")) if not field.name.startswith(".")]
    if not (fields / "no-check-self").is_file():
        names.insert(0, f"_{solution.stem}")
    if not names:
        print(f"{solution}: no fields to check", file=sys.stderr)
        return 1

    reports = Path("reports") / solution.stem
    # Evaluate all reports so the log identifies every failing field.
    results = [check_report(reports / name) for name in names]
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main(Path(sys.argv[1])))
