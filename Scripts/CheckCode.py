#!/usr/bin/env python3
"""Unified code quality checker for MJQEngine (ADR-0002).

Runs:
  - clang-format check (or --fix)
  - Lexical ban scan on Source/** for exceptions / RTTI (E1 policy)
  - clang-tidy static analysis using a single-configuration filtered compile database

Exit codes:
  0 = All checks passed
  1 = One or more check violations found
  2 = Environment, tool version, or configuration error
"""

from __future__ import annotations

import argparse
import concurrent.futures
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Iterable

REPO_ROOT = Path(__file__).resolve().parent.parent
CHECK_ROOTS = ("Source", "Tests", "Examples", "Templates")
EXCLUDED_PARTS = {"ThirdParty", "out", ".vs", ".venv", ".git"}
CPP_EXTENSIONS = {".h", ".hpp", ".c", ".cpp", ".inl"}
SOURCE_EXTENSIONS = {".c", ".cpp"}

# Matches banned exception/RTTI tokens after comments & string literals are stripped.
BANNED_TOKEN_RE = re.compile(r"\b(throw|try|dynamic_cast|typeid)\b|\bcatch\s*\(")
ALLOW_MARKER = "MJQ_ALLOW_EXCEPTIONS_OR_RTTI"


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


def find_tool(name: str) -> Path | None:
    """Prefers the tool installed next to sys.executable (e.g. .venv/Scripts), then PATH."""
    exe_name = f"{name}.exe" if os.name == "nt" else name
    env_dir = Path(sys.executable).resolve().parent
    candidate = env_dir / exe_name
    if candidate.is_file():
        return candidate
    found = shutil.which(name)
    return Path(found) if found else None


def verify_tool_version(tool_path: Path, tool_name: str, expected: str | None) -> tuple[bool, str]:
    """Checks tool --version output against the pinned version in requirements.txt."""
    try:
        proc = subprocess.run(
            [str(tool_path), "--version"],
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            check=False,
        )
    except OSError as exc:
        return False, f"Failed to execute {tool_path}: {exc}"

    output = (proc.stdout + proc.stderr).strip()
    if proc.returncode != 0:
        return False, f"{tool_name} --version failed ({proc.returncode}): {output}"

    if expected:
        match = re.search(r"(\d+\.\d+\.\d+)", output)
        actual = match.group(1) if match else "unknown"
        if actual != expected:
            return False, (
                f"{tool_name} version mismatch at {tool_path}: expected {expected}, got {actual}.\n"
                "Install the pinned version via: pip install -r requirements.txt"
            )
    return True, output


def list_target_files(changed_only: bool) -> list[Path]:
    """Lists tracked and non-ignored untracked C/C++ files under CHECK_ROOTS using git ls-files."""
    cmd = (
        ["git", "diff", "--name-only", "--diff-filter=ACMR", "HEAD"]
        if changed_only
        else ["git", "ls-files", "--cached", "--others", "--exclude-standard"]
    )
    proc = subprocess.run(
        cmd,
        cwd=REPO_ROOT,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
        check=False,
    )
    if proc.returncode != 0:
        raise RuntimeError(f"git command failed ({' '.join(cmd)}): {proc.stderr.strip()}")

    files: list[Path] = []
    for rel in proc.stdout.splitlines():
        rel = rel.strip()
        if not rel:
            continue
        p = Path(rel)
        if not p.parts or p.parts[0] not in CHECK_ROOTS:
            continue
        if any(part in EXCLUDED_PARTS for part in p.parts):
            continue
        if p.suffix.lower() not in CPP_EXTENSIONS:
            continue
        full = REPO_ROOT / p
        if full.is_file():
            files.append(full)
    return sorted(set(files))


def strip_comments_and_strings(text: str) -> str:
    """Replaces C/C++ comments and string/char literals with spaces while preserving newlines."""
    result: list[str] = []
    i = 0
    n = len(text)
    while i < n:
        ch = text[i]
        nxt = text[i + 1] if i + 1 < n else ""
        # Line comment
        if ch == "/" and nxt == "/":
            end = text.find("\n", i + 2)
            if end == -1:
                break
            result.append("\n")
            i = end + 1
            continue
        # Block comment
        if ch == "/" and nxt == "*":
            end = text.find("*/", i + 2)
            if end == -1:
                result.append("\n" * text[i:].count("\n"))
                break
            result.append("\n" * text[i : end + 2].count("\n"))
            i = end + 2
            continue
        # Raw string literal R"delim(...)delim"
        if ch == "R" and nxt == '"':
            paren = text.find("(", i + 2)
            if paren != -1:
                delim = text[i + 2 : paren]
                closing = ")" + delim + '"'
                end = text.find(closing, paren + 1)
                if end != -1:
                    result.append(" ")
                    result.append("\n" * text[i : end + len(closing)].count("\n"))
                    i = end + len(closing)
                    continue
        # Normal string or char literal
        if ch in ('"', "'"):
            quote = ch
            result.append(" ")
            i += 1
            while i < n:
                c = text[i]
                if c == "\\":
                    if i + 1 < n and text[i + 1] == "\n":
                        result.append("\n")
                    i += 2
                    continue
                if c == "\n":
                    result.append("\n")
                    i += 1
                    break
                if c == quote:
                    i += 1
                    break
                i += 1
            continue
        result.append(ch)
        i += 1
    return "".join(result)


def scan_banned_tokens(files: Iterable[Path], repo_root: Path = REPO_ROOT) -> list[str]:
    """Scans Source/** for banned exception/RTTI keywords (E1 policy)."""
    violations: list[str] = []
    for path in files:
        try:
            rel = path.resolve().relative_to(repo_root.resolve())
        except ValueError:
            continue
        if not rel.parts or rel.parts[0] != "Source":
            continue
        if "ThirdPartyAdapters" in rel.parts:
            continue

        raw_text = path.read_text(encoding="utf-8", errors="replace")
        raw_lines = raw_text.splitlines()
        cleaned_lines = strip_comments_and_strings(raw_text).splitlines()
        for lineno, cleaned in enumerate(cleaned_lines, start=1):
            raw_line = raw_lines[lineno - 1] if lineno - 1 < len(raw_lines) else ""
            if ALLOW_MARKER in raw_line:
                continue
            for match in BANNED_TOKEN_RE.finditer(cleaned):
                token = match.group(0).strip()
                violations.append(f"{rel.as_posix()}:{lineno}: banned token '{token}' in Source/ (ADR-0002 E1)")
    return violations


def run_format(tool: Path, files: list[Path], fix: bool) -> tuple[bool, list[str]]:
    """Runs clang-format check (or in-place fix) on files."""
    if not files:
        return True, []
    cmd = [str(tool), "--style=file"]
    if fix:
        cmd.append("-i")
    else:
        cmd.extend(["--dry-run", "--Werror"])
    cmd.extend(str(f) for f in files)

    proc = subprocess.run(
        cmd,
        cwd=REPO_ROOT,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
        check=False,
    )
    if proc.returncode != 0:
        messages = [line for line in (proc.stdout + "\n" + proc.stderr).splitlines() if line.strip()]
        return False, messages
    return True, []


def filter_compile_database(build_dir: Path, config: str, out_dir: Path) -> tuple[Path, set[Path]]:
    """Filters Ninja Multi-Config compile_commands.json to a single configuration without ThirdParty."""
    src_db = build_dir / "compile_commands.json"
    if not src_db.is_file():
        raise FileNotFoundError(
            f"compile_commands.json not found at {src_db}. Run CMake configure first (e.g. cmake --preset windows-msvc)."
        )

    entries = json.loads(src_db.read_text(encoding="utf-8"))
    config_re = re.compile(rf"[/\\]{re.escape(config)}[/\\]", re.IGNORECASE)
    fo_re = re.compile(r"/Fo(\S+|\"[^\"]+\")", re.IGNORECASE)

    filtered: list[dict] = []
    covered_files: set[Path] = set()
    build_resolved = build_dir.resolve()

    for entry in entries:
        file_path = Path(entry["file"])
        if not file_path.is_absolute():
            file_path = Path(entry["directory"]) / file_path
        resolved_file = file_path.resolve()

        # Exclude ThirdParty and generated build files
        if "ThirdParty" in resolved_file.parts:
            continue
        try:
            resolved_file.relative_to(build_resolved)
            continue
        except ValueError:
            pass

        # Match configuration via 'output' field or /Fo flag
        marker = entry.get("output", "")
        if not marker:
            cmd_str = entry.get("command", "") or " ".join(entry.get("arguments", []))
            fo_match = fo_re.search(cmd_str)
            marker = fo_match.group(1) if fo_match else ""

        # If entries contain config segments, filter to the requested config.
        if marker and not config_re.search(marker):
            continue

        filtered.append(entry)
        covered_files.add(resolved_file)

    if not filtered:
        raise RuntimeError(
            f"Filtered compile database is empty for build_dir={build_dir}, config={config}. "
            "Check that the configuration name matches Ninja Multi-Config outputs."
        )

    out_dir.mkdir(parents=True, exist_ok=True)
    out_db = out_dir / "compile_commands.json"
    out_db.write_text(json.dumps(filtered, indent=2), encoding="utf-8", newline="\n")
    return out_db, covered_files


def run_tidy_file(tool: Path, db_dir: Path, config_file: Path, source_file: Path) -> tuple[Path, int, str]:
    """Runs clang-tidy on a single translation unit."""
    cmd = [
        str(tool),
        "-p",
        str(db_dir),
        f"--config-file={config_file}",
        "--quiet",
    ]
    if os.name == "nt":
        cmd.append("--extra-arg-before=--driver-mode=cl")
        cmd.append("--extra-arg=/WX-")
    cmd.append(str(source_file))

    proc = subprocess.run(
        cmd,
        cwd=REPO_ROOT,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
        check=False,
    )
    output = (proc.stdout + proc.stderr).strip()
    return source_file, proc.returncode, output


def run_tidy(
    tool: Path,
    files: list[Path],
    build_dir: Path,
    config: str,
    jobs: int,
) -> tuple[bool, list[str], list[str]]:
    """Runs clang-tidy in parallel on translation units covered by the filtered compile DB."""
    if os.name == "nt" and not (os.environ.get("INCLUDE") or os.environ.get("VCToolsInstallDir")):
        raise EnvironmentError(
            "MSVC environment is not initialized (INCLUDE / VCToolsInstallDir is empty). "
            "Run inside Developer PowerShell for VS 2022 or after vcvars64.bat."
        )

    preset_name = build_dir.name
    filtered_dir = REPO_ROOT / "out" / "tidy" / f"{preset_name}-{config}"
    _, covered = filter_compile_database(build_dir, config, filtered_dir)

    tu_files = [f for f in files if f.suffix.lower() in SOURCE_EXTENSIONS]
    to_check: list[Path] = []
    skipped: list[str] = []
    for tu in tu_files:
        if tu.resolve() in covered:
            to_check.append(tu)
        else:
            skipped.append(tu.relative_to(REPO_ROOT).as_posix())

    config_file = REPO_ROOT / ".clang-tidy"
    errors: list[str] = []
    max_workers = max(1, jobs)

    with concurrent.futures.ThreadPoolExecutor(max_workers=max_workers) as executor:
        futures = [executor.submit(run_tidy_file, tool, filtered_dir, config_file, tu) for tu in to_check]
        for fut in concurrent.futures.as_completed(futures):
            tu_path, rc, output = fut.result()
            if rc != 0:
                rel = tu_path.relative_to(REPO_ROOT).as_posix()
                errors.append(f"[clang-tidy FAILED] {rel} (exit {rc})\n{output}")

    return len(errors) == 0, errors, skipped


def run_self_test(format_tool: Path | None) -> int:
    """Runs temporary negative-case self-tests without modifying repository files."""
    failures: list[str] = []
    with tempfile.TemporaryDirectory(prefix="mjq_check_selftest_") as tmp:
        tmp_root = Path(tmp)
        src_dir = tmp_root / "Source" / "Core" / "Src"
        src_dir.mkdir(parents=True)

        # 1. Negative test: banned exception/RTTI tokens must be caught
        bad_exc = src_dir / "BadException.cpp"
        bad_exc.write_text(
            "void Foo() { throw 1; }\n"
            "int Bar(void* p) { return dynamic_cast<int*>(p) != nullptr ? 1 : 0; }\n",
            encoding="utf-8",
            newline="\n",
        )
        violations = scan_banned_tokens([bad_exc], repo_root=tmp_root)
        if len(violations) < 2:
            failures.append(f"Expected >= 2 banned token violations, got {len(violations)}: {violations}")

        # 2. Positive test: comments and strings containing banned words must NOT trigger
        ok_file = src_dir / "OkComments.cpp"
        ok_file.write_text(
            "// Do not throw or try catch here; dynamic_cast is banned\n"
            'const char* msg = "throw try catch(x) dynamic_cast typeid";\n'
            "/* typeid(int) */\n",
            encoding="utf-8",
            newline="\n",
        )
        ok_violations = scan_banned_tokens([ok_file], repo_root=tmp_root)
        if ok_violations:
            failures.append(f"False positive in comment/string test: {ok_violations}")

        # 3. Negative test: clang-format violation must return non-zero
        if format_tool is not None:
            bad_fmt = tmp_root / "BadFormat.cpp"
            bad_fmt.write_text("int Foo(){return 1;}\n", encoding="utf-8", newline="\n")
            shutil.copy2(REPO_ROOT / ".clang-format", tmp_root / ".clang-format")
            proc = subprocess.run(
                [str(format_tool), "--style=file", "--dry-run", "--Werror", str(bad_fmt)],
                cwd=tmp_root,
                capture_output=True,
                text=True,
                encoding="utf-8",
                errors="replace",
                check=False,
            )
            if proc.returncode == 0:
                failures.append("Expected clang-format to reject unformatted file, but it exited 0.")
        else:
            failures.append("clang-format not found for self-test.")

    if failures:
        print("SELF-TEST FAILED:")
        for item in failures:
            print(f"  - {item}")
        return 1

    print("SELF-TEST PASSED: banned-token detection, comment/string exclusion, and clang-format rejection verified.")
    return 0


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="MJQEngine code format, lexical policy, and clang-tidy checker.")
    parser.add_argument("--format", action="store_true", help="Run clang-format check.")
    parser.add_argument("--fix", action="store_true", help="Apply clang-format fixes in place.")
    parser.add_argument("--tidy", action="store_true", help="Run clang-tidy static analysis.")
    parser.add_argument("--all", action="store_true", help="Run format + lexical ban scan + tidy (default).")
    parser.add_argument("--changed", action="store_true", help="Check only files changed relative to HEAD.")
    parser.add_argument(
        "--build-dir",
        type=Path,
        default=REPO_ROOT / "out" / "b" / "windows-msvc",
        help="CMake build directory containing compile_commands.json.",
    )
    parser.add_argument("--config", default="Debug", help="Configuration to filter for clang-tidy (default: Debug).")
    parser.add_argument("--jobs", type=int, default=os.cpu_count() or 1, help="Parallel clang-tidy jobs.")
    parser.add_argument("--self-test", action="store_true", help="Run negative-case self-tests in a temp directory.")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    pinned = read_pinned_versions(REPO_ROOT / "requirements.txt")

    if args.self_test:
        fmt_tool = find_tool("clang-format")
        if fmt_tool is not None:
            ok, msg = verify_tool_version(fmt_tool, "clang-format", pinned.get("clang-format"))
            if not ok:
                print(f"ERROR: {msg}", file=sys.stderr)
                return 2
        return run_self_test(fmt_tool)

    do_format = args.format or args.fix
    do_tidy = args.tidy
    if args.all or (not do_format and not do_tidy):
        do_format = True
        do_tidy = True

    try:
        files = list_target_files(changed_only=args.changed)
    except RuntimeError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2

    print(f"Target files ({len(files)}):")
    for f in files:
        print(f"  - {f.relative_to(REPO_ROOT).as_posix()}")

    has_violation = False

    # 1. clang-format
    if do_format:
        fmt_tool = find_tool("clang-format")
        if fmt_tool is None:
            print("ERROR: clang-format not found. Install via: pip install -r requirements.txt", file=sys.stderr)
            return 2
        ok, msg = verify_tool_version(fmt_tool, "clang-format", pinned.get("clang-format"))
        if not ok:
            print(f"ERROR: {msg}", file=sys.stderr)
            return 2
        print(f"\n[1/3] clang-format ({msg})")
        fmt_ok, fmt_msgs = run_format(fmt_tool, files, fix=args.fix)
        if not fmt_ok:
            has_violation = True
            for line in fmt_msgs:
                print(f"  {line}")
        else:
            action = "formatted" if args.fix else "OK"
            print(f"  clang-format: {action}")

    # 2. Lexical ban scan (E1 exceptions/RTTI policy)
    if do_format or do_tidy:
        print("\n[2/3] Lexical scan for banned exception/RTTI tokens in Source/ (ADR-0002 E1)")
        violations = scan_banned_tokens(files)
        if violations:
            has_violation = True
            for v in violations:
                print(f"  {v}")
        else:
            print("  Lexical scan: OK")

    # 3. clang-tidy
    if do_tidy:
        tidy_tool = find_tool("clang-tidy")
        if tidy_tool is None:
            print("ERROR: clang-tidy not found. Install via: pip install -r requirements.txt", file=sys.stderr)
            return 2
        ok, msg = verify_tool_version(tidy_tool, "clang-tidy", pinned.get("clang-tidy"))
        if not ok:
            print(f"ERROR: {msg}", file=sys.stderr)
            return 2
        print(f"\n[3/3] clang-tidy ({msg})")
        try:
            tidy_ok, tidy_errors, skipped = run_tidy(
                tidy_tool, files, args.build_dir.resolve(), args.config, args.jobs
            )
        except (EnvironmentError, FileNotFoundError, RuntimeError) as exc:
            print(f"ERROR: {exc}", file=sys.stderr)
            return 2

        if skipped:
            print("  Skipped (not present in filtered compile_commands.json):")
            for s in skipped:
                print(f"    - {s}")

        if not tidy_ok:
            has_violation = True
            for err in tidy_errors:
                print(err)
        else:
            print("  clang-tidy: OK")

    return 1 if has_violation else 0


if __name__ == "__main__":
    sys.exit(main())
