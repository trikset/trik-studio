import json
import subprocess
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path
from zipfile import ZipFile


def main():
    fixture = Path("solutions/gripperDelivery.qrs")
    with tempfile.TemporaryDirectory(prefix="simulator-exit-code-") as temp:
        solution = Path(temp) / fixture.name
        report = Path(temp) / "report.json"
        # Force a field timeout before the robot can reach the finish zone.
        with ZipFile(fixture) as source, ZipFile(solution, "w") as patched:
            for entry in source.infolist():
                contents = source.read(entry)
                if entry.filename == "worldModel.xml":
                    world = ET.fromstring(contents)
                    world.find("./constraints/timelimit").set("value", "1")
                    contents = ET.tostring(world, encoding="utf-8")
                patched.writestr(entry, contents)

        result = subprocess.run(
            ["./2D-model", "--platform", "minimal", "-b", "-s", "5", str(solution), "--report", str(report)],
            capture_output=True, text=True, errors="replace", timeout=30,
        )
        entries = json.loads(report.read_text(encoding="utf-8")) if report.is_file() else []
        errors = [i for i, entry in enumerate(entries) if entry.get("level") == "error"]
        if result.returncode == 1 and errors and any("variables" in entry for entry in entries[errors[0] + 1:]):
            return 0

        print(f"Expected exit code 1 and an error followed by variables; got exit code {result.returncode}.")
        print(json.dumps(entries, ensure_ascii=False))
        print(result.stdout + result.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
