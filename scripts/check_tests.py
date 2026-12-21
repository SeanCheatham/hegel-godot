#!/usr/bin/env python3
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def resolve_godot(godot: str) -> str:
    path = Path(godot)
    if path.exists():
        return str(path.resolve())
    executable = shutil.which(godot)
    return str(Path(executable).resolve()) if executable else godot


def has_load_errors(output: str) -> bool:
    return any(line.startswith("ERROR:") or "Parse Error:" in line for line in output.splitlines())


def run(godot: str, name: str, script: str, expected: int, arguments: list[str],
        expected_output: str = "") -> bool:
    command = [godot, "--headless", "--path", str(ROOT), "--quit-after", "10000", "--script", script]
    if arguments:
        command.append("--")
        command.extend(arguments)
    environment = os.environ.copy()
    environment["HEGEL_DATABASE"] = "disabled"
    result = subprocess.run(command, cwd=ROOT, env=environment, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True, timeout=180)
    if result.returncode != expected:
        print(f"FAIL {name}: expected exit code {expected}, got {result.returncode}")
        print(result.stdout)
        return False
    if expected == 0 and has_load_errors(result.stdout):
        print(f"FAIL {name}: unexpected Godot errors")
        print(result.stdout)
        return False
    if expected_output and expected_output not in result.stdout:
        print(f"FAIL {name}: output does not contain {expected_output!r}")
        print(result.stdout)
        return False
    print(f"PASS {name}")
    return True


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--godot", default="godot")
    args = parser.parse_args()
    godot = resolve_godot(args.godot)
    cache = ROOT / ".godot"
    cache.mkdir(exist_ok=True)
    (cache / "extension_list.cfg").write_text("res://addons/hegel/hegel.gdextension\n")
    scan = subprocess.run([godot, "--headless", "--path", str(ROOT), "--editor", "--quit"],
                          cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=180)
    if scan.returncode != 0:
        print(f"FAIL Godot resource scan: exit code {scan.returncode}")
        print(scan.stdout)
        return 1
    if has_load_errors(scan.stdout):
        print("FAIL Godot resource scan: unexpected Godot errors")
        print(scan.stdout)
        return 1
    print("PASS Godot resource scan")
    checks = [
        ("examples", "res://examples/run.gd", 0, ["--database=disabled", "--test-cases=10"]),
        ("regression properties", "res://tests/run.gd", 0, ["--database=disabled"]),
        ("runtime suite load", "res://addons/hegel/hegel_runner.gd", 0,
         ["res://examples/properties.gd", "--database=disabled", "--test-cases=2"]),
        ("multiple suites", "res://addons/hegel/hegel_runner.gd", 0,
         ["res://examples/properties.gd", "res://tests/properties.gd", "--database=disabled",
          "--test-cases=2", "--filter=res://examples/properties.gd::test_array_reversal"]),
        ("suite load error", "res://addons/hegel/hegel_runner.gd", 2,
         ["res://tests/fixtures/syntax_error.gd"]),
        ("partial suite load error", "res://addons/hegel/hegel_runner.gd", 2,
         ["res://tests/fixtures/syntax_error.gd", "res://examples/properties.gd",
          "--database=disabled", "--test-cases=1", "--filter=test_array_reversal"]),
        ("filter without matches", "res://addons/hegel/hegel_runner.gd", 2,
         ["res://examples/properties.gd", "--filter=no_such_property"]),
        ("list properties", "res://addons/hegel/hegel_runner.gd", 0,
         ["res://examples/properties.gd", "--list"],
         "res://examples/properties.gd::test_array_reversal"),
        ("replay without filter", "res://addons/hegel/hegel_runner.gd", 2,
         ["res://examples/properties.gd", "--replay=BLOB"]),
        ("time limit", "res://addons/hegel/hegel_runner.gd", 2,
         ["res://tests/slow.gd", "--database=disabled", "--time-limit=0.05"],
         "exceeded the time limit"),
        ("failure exit code", "res://addons/hegel/hegel_runner.gd", 1,
         ["res://tests/failing.gd", "--database=disabled", "--test-cases=1"],
         "Reproduce with --filter=res://tests/failing.gd::test_expected_failure --replay="),
        ("invalid option exit code", "res://tests/invalid_options.gd", 2, ["--invalid-option"]),
    ]
    junit_path = ROOT / "build" / "hegel-junit.xml"
    checks.append(("junit report", "res://addons/hegel/hegel_runner.gd", 0,
                   ["res://examples/properties.gd", "--database=disabled", "--test-cases=1",
                    "--filter=test_array_reversal", f"--junit={junit_path}"]))
    for check in checks:
        if not run(godot, *check):
            return 1
    if not junit_path.is_file() or "test_array_reversal" not in junit_path.read_text():
        print("FAIL junit report: missing testcase")
        return 1
    print("PASS junit report file")
    return 0


if __name__ == "__main__":
    sys.exit(main())
