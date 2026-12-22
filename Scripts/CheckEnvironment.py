#!/usr/bin/env python3
"""Environment preflight checker for MJQEngine (ADR-0003, EnvironmentRequirements.md).

Verifies local developer machines or Windows CI runners without modifying system state.

Exit codes:
  0 = All required checks passed (WARN allowed unless --strict)
  1 = One or more required checks failed (or WARN under --strict)
  2 = Invalid arguments or unexpected runtime error
"""

from __future__ import annotations

import argparse
import os
import platform
import re
import shutil
import subprocess
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
MIN_CMAKE_VERSION = (3, 27, 0)
MIN_GIT_VERSION = (2, 40, 0)
MIN_PYTHON_VERSION = (3, 11, 0)
BASELINE_MSVC_PREFIX = "14.44"
PASS = "PASS"
WARN = "WARN"
FAIL = "FAIL"
INFO = "INFO"


@dataclass
class CheckResult:
    code: str
    name: str
    status: str
    detail: str
    hint: str = ""


def parse_version_tuple(text: str) -> tuple[int, int, int] | None:
    """Extracts the first X.Y[.Z] semantic version tuple from text."""
    match = re.search(r"(\d+)\.(\d+)(?:\.(\d+))?", text)
    if not match:
        return None
    return (int(match.group(1)), int(match.group(2)), int(match.group(3) or 0))


def strip_trailing_slash(value: str) -> str:
    """Strips trailing backslashes or forward slashes (e.g., WindowsSDKVersion from vcvars)."""
    return value.strip().rstrip("\\/")


def read_pinned_versions(req_path: Path) -> dict[str, str]:
    """Reads exact == pinned versions for clang-format and clang-tidy from requirements.txt."""
    versions: dict[str, str] = {}
    if not req_path.is_file():
        return versions
    for raw_line in req_path.read_text(encoding="utf-8").splitlines():
        line = raw_line.split("#", 1)[0].strip()
        if not line:
            continue
        match = re.match(r"^(clang-format|clang-tidy)==([0-9]+\.[0-9]+\.[0-9]+)$", line)
        if match:
            versions[match.group(1)] = match.group(2)
    return versions


def run_cmd(args: list[str]) -> tuple[int, str] | None:
    """Runs a command and returns (returncode, combined_output), or None if not executable."""
    try:
        proc = subprocess.run(
            args,
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            check=False,
        )
    except OSError:
        return None
    output = (proc.stdout + "\n" + proc.stderr).strip()
    return proc.returncode, output


def find_vs_install_dir() -> Path | None:
    """Locates the newest VS 2022+ installation directory via env vars or vswhere."""
    vs_env = os.environ.get("VSINSTALLDIR")
    if vs_env:
        candidate = Path(strip_trailing_slash(vs_env))
        if candidate.is_dir():
            return candidate

    prog_x86 = os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")
    vswhere = Path(prog_x86) / "Microsoft Visual Studio" / "Installer" / "vswhere.exe"
    if vswhere.is_file():
        res = run_cmd(
            [
                str(vswhere),
                "-latest",
                "-products",
                "*",
                "-requires",
                "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                "-property",
                "installationPath",
            ]
        )
        if res and res[0] == 0 and res[1]:
            candidate = Path(res[1].splitlines()[0].strip())
            if candidate.is_dir():
                return candidate
    return None


def find_env_tool(name: str) -> Path | None:
    """Prefers tool installed next to sys.executable (e.g. .venv/Scripts), then PATH."""
    exe_name = f"{name}.exe" if os.name == "nt" else name
    candidate = Path(sys.executable).resolve().parent / exe_name
    if candidate.is_file():
        return candidate
    found = shutil.which(name)
    return Path(found) if found else None


def find_ninja() -> tuple[Path | None, str]:
    """Finds ninja on PATH or inside Visual Studio's bundled CMake Tools."""
    found = shutil.which("ninja")
    if found:
        return Path(found), "PATH"
    vs_dir = find_vs_install_dir()
    if vs_dir:
        vs_ninja = vs_dir / "Common7" / "IDE" / "CommonExtensions" / "Microsoft" / "CMake" / "Ninja" / "ninja.exe"
        if vs_ninja.is_file():
            return vs_ninja, "Visual Studio bundled"
    return None, ""


def check_os() -> CheckResult:
    if os.name == "nt":
        arch = platform.machine()
        detail = f"{platform.system()} {platform.release()} ({platform.version()}, {arch})"
        if arch.lower() not in {"amd64", "x86_64"}:
            return CheckResult("E01", "OS", FAIL, detail, "Requires Windows 10 22H2 / Windows 11 x64.")
        return CheckResult("E01", "OS", PASS, detail)
    return CheckResult("E01", "OS", FAIL, f"{platform.system()} {platform.release()}", "Primary target is Windows x64.")


def check_msvc() -> CheckResult:
    cl = shutil.which("cl")
    vc_tools = strip_trailing_slash(os.environ.get("VCToolsVersion", ""))
    if not cl:
        vs_dir = find_vs_install_dir()
        if vs_dir:
            return CheckResult(
                "E02",
                "MSVC / VS 2022+",
                FAIL,
                f"cl.exe not on PATH (VS found at {vs_dir})",
                "Run inside Developer PowerShell for VS 2022 or after vcvars64.bat / vcvarsall.bat x64.",
            )
        return CheckResult(
            "E02",
            "MSVC / VS 2022+",
            FAIL,
            "cl.exe and VS 2022+ C++ tools not found",
            "Install Visual Studio 2022 17.14 with 'Desktop development with C++'.",
        )

    res = run_cmd([cl])
    first_line = res[1].splitlines()[0] if res and res[1] else "unknown"
    version_str = vc_tools
    if not version_str:
        match = re.search(r"Version\s+(\d+\.\d+\.\d+)", first_line)
        version_str = match.group(1) if match else "unknown"

    if version_str.startswith(BASELINE_MSVC_PREFIX):
        return CheckResult("E02", "MSVC / VS 2022+", PASS, f"VCTools={version_str} ({cl})")
    ver_tuple = parse_version_tuple(version_str)
    if ver_tuple and ver_tuple >= (19, 44, 0):
        # cl.exe reports compiler version 19.44.x for MSVC toolset 14.44.x
        return CheckResult("E02", "MSVC / VS 2022+", PASS, f"cl={version_str} ({cl})")
    if ver_tuple and (ver_tuple >= (14, 44, 0) and ver_tuple < (19, 0, 0)):
        return CheckResult("E02", "MSVC / VS 2022+", WARN, f"VCTools={version_str} (baseline {BASELINE_MSVC_PREFIX}.x)")
    return CheckResult(
        "E02",
        "MSVC / VS 2022+",
        WARN,
        f"Detected {version_str}; baseline is VS 2022 17.14 (MSVC {BASELINE_MSVC_PREFIX})",
        "Verify compatibility if using a newer/older toolset.",
    )


def check_cmake() -> CheckResult:
    cmake = shutil.which("cmake")
    if not cmake:
        return CheckResult("E03", "CMake", FAIL, "cmake not found on PATH", "Install CMake >= 3.27 or enable VS CMake Tools.")
    res = run_cmd([cmake, "--version"])
    if not res or res[0] != 0:
        return CheckResult("E03", "CMake", FAIL, "cmake --version failed")
    first_line = res[1].splitlines()[0]
    ver = parse_version_tuple(first_line)
    if not ver or ver < MIN_CMAKE_VERSION:
        return CheckResult("E03", "CMake", FAIL, first_line, "Requires CMake >= 3.27.")
    return CheckResult("E03", "CMake", PASS, f"{first_line} ({cmake})")


def check_ninja() -> CheckResult:
    ninja_path, source = find_ninja()
    if not ninja_path:
        return CheckResult(
            "E03b",
            "Ninja",
            FAIL,
            "ninja.exe not found on PATH or in VS CMake Tools",
            "Install 'C++ CMake tools for Windows' in VS Installer.",
        )
    res = run_cmd([str(ninja_path), "--version"])
    ver = res[1].splitlines()[0] if res and res[0] == 0 and res[1] else "unknown"
    return CheckResult("E03b", "Ninja", PASS, f"Ninja {ver} ({source}: {ninja_path})")


def check_windows_sdk() -> CheckResult:
    raw = os.environ.get("WindowsSDKVersion", "")
    cleaned = strip_trailing_slash(raw)
    if cleaned:
        return CheckResult("E04", "Windows SDK", PASS, f"WindowsSDKVersion={cleaned} (not pinned in ADR-0001 yet)")
    return CheckResult(
        "E04",
        "Windows SDK",
        WARN,
        "WindowsSDKVersion env var is empty",
        "Initialize MSVC developer environment (vcvars64.bat) to populate WindowsSDKVersion.",
    )


def check_git() -> CheckResult:
    git = shutil.which("git")
    if not git:
        return CheckResult("E05", "Git", FAIL, "git not found on PATH", "Install Git >= 2.40.")
    res = run_cmd([git, "--version"])
    if not res or res[0] != 0:
        return CheckResult("E05", "Git", FAIL, "git --version failed")
    first_line = res[1].splitlines()[0]
    ver = parse_version_tuple(first_line)
    if not ver or ver < MIN_GIT_VERSION:
        return CheckResult("E05", "Git", FAIL, first_line, "Requires Git >= 2.40.")
    return CheckResult("E05", "Git", PASS, first_line)


def check_gh(ci_mode: bool) -> CheckResult:
    gh = shutil.which("gh")
    if gh:
        res = run_cmd([gh, "--version"])
        first_line = res[1].splitlines()[0] if res and res[0] == 0 and res[1] else "installed"
        return CheckResult("E06", "GitHub CLI (gh)", PASS, first_line)
    status = INFO if ci_mode else WARN
    hint = "" if ci_mode else "Install GitHub CLI (gh) for PR/remote workflows (L3-gated)."
    return CheckResult("E06", "GitHub CLI (gh)", status, "gh not found on PATH", hint)


def check_python() -> CheckResult:
    ver = sys.version_info[:3]
    detail = f"Python {ver[0]}.{ver[1]}.{ver[2]} ({sys.executable})"
    if ver < MIN_PYTHON_VERSION:
        return CheckResult("E07", "Python", FAIL, detail, "Requires Python >= 3.11.")
    return CheckResult("E07", "Python", PASS, detail)


def check_clang_tools(req_path: Path) -> list[CheckResult]:
    pinned = read_pinned_versions(req_path)
    results: list[CheckResult] = []
    for tool_name in ("clang-format", "clang-tidy"):
        expected = pinned.get(tool_name)
        tool_path = find_env_tool(tool_name)
        if not tool_path:
            results.append(
                CheckResult(
                    "E08",
                    tool_name,
                    FAIL,
                    f"{tool_name} not found next to {sys.executable} or on PATH",
                    "Install into .venv via: .venv\\Scripts\\python.exe -m pip install -r requirements.txt",
                )
            )
            continue
        res = run_cmd([str(tool_path), "--version"])
        if not res or res[0] != 0:
            results.append(CheckResult("E08", tool_name, FAIL, f"{tool_name} --version failed at {tool_path}"))
            continue
        ver = parse_version_tuple(res[1])
        actual = f"{ver[0]}.{ver[1]}.{ver[2]}" if ver else "unknown"
        if expected and actual != expected:
            results.append(
                CheckResult(
                    "E08",
                    tool_name,
                    FAIL,
                    f"Version mismatch at {tool_path}: expected {expected}, got {actual}",
                    "Run: .venv\\Scripts\\python.exe -m pip install -r requirements.txt",
                )
            )
        else:
            results.append(CheckResult("E08", tool_name, PASS, f"{actual} ({tool_path})"))
    return results


def check_graphics_notes(ci_mode: bool) -> list[CheckResult]:
    if ci_mode:
        return [
            CheckResult("E09", "GPU / Driver", INFO, "Skipped in --ci mode (hardware GPU validated locally)."),
            CheckResult("E10", "Mesa llvmpipe", INFO, "Deferred until Phase 2 RHI/OpenGL backend (per REQ-0003)."),
        ]
    return [
        CheckResult("E09", "GPU / Driver", INFO, "Manual verification required (OpenGL 4.3 Core minimum, optional 4.5+ DSA)."),
        CheckResult("E10", "Mesa llvmpipe", INFO, "CI-only; deferred until Phase 2 RHI/OpenGL backend."),
    ]


def run_self_test() -> int:
    failures: list[str] = []
    if parse_version_tuple("cmake version 3.27.9") != (3, 27, 9):
        failures.append("parse_version_tuple failed for CMake version string")
    if parse_version_tuple("git version 2.45.1.windows.1") != (2, 45, 1):
        failures.append("parse_version_tuple failed for Git version string")
    if parse_version_tuple("no version here") is not None:
        failures.append("parse_version_tuple should return None when missing")
    if strip_trailing_slash("10.0.22621.0\\") != "10.0.22621.0":
        failures.append("strip_trailing_slash failed to strip trailing backslash")
    with tempfile.TemporaryDirectory(prefix="mjq_env_selftest_") as tmp:
        req = Path(tmp) / "requirements.txt"
        req.write_text("# comment\nclang-format==23.1.4\nclang-tidy==23.1.4\n", encoding="utf-8", newline="\n")
        parsed = read_pinned_versions(req)
        if parsed != {"clang-format": "23.1.4", "clang-tidy": "23.1.4"}:
            failures.append(f"read_pinned_versions unexpected result: {parsed}")
    if failures:
        print("SELF-TEST FAILED:")
        for item in failures:
            print(f"  - {item}")
        return 1
    print("SELF-TEST PASSED: version parsing, trailing slash stripping, and requirements parsing verified.")
    return 0


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="MJQEngine environment preflight checker.")
    parser.add_argument("--ci", action="store_true", help="Windows CI mode (treats desktop-only checks E06/E09/E10 as INFO).")
    parser.add_argument("--strict", action="store_true", help="Treat WARN results as failures.")
    parser.add_argument("--self-test", action="store_true", help="Run unit self-tests in a temporary directory.")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    if args.self_test:
        return run_self_test()

    results: list[CheckResult] = [
        check_os(),
        check_msvc(),
        check_cmake(),
        check_ninja(),
        check_windows_sdk(),
        check_git(),
        check_gh(ci_mode=args.ci),
        check_python(),
    ]
    results.extend(check_clang_tools(REPO_ROOT / "requirements.txt"))
    results.extend(check_graphics_notes(ci_mode=args.ci))

    has_fail = False
    has_warn = False
    for r in results:
        print(f"[{r.status}] {r.code} {r.name}: {r.detail}")
        if r.hint and r.status in {FAIL, WARN}:
            print(f"       Hint: {r.hint}")
        if r.status == FAIL:
            has_fail = True
        elif r.status == WARN:
            has_warn = True

    if has_fail or (args.strict and has_warn):
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
