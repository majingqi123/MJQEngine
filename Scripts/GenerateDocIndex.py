#!/usr/bin/env python3
"""Generates and verifies the document index table in AGENTS.md (ADR-0003).

Reuses parse_front_matter() from CheckDocs.py (pure Python 3.11+ standard library).

Exit codes:
  0 = Index updated or verified up-to-date
  1 = Drift detected under --check (or self-test failure)
  2 = Missing, duplicate, or out-of-order DOC_INDEX markers, or runtime error
"""

from __future__ import annotations

import argparse
import difflib
import sys
import tempfile
from pathlib import Path

SCRIPT_DIR = Path(__file__).resolve().parent
REPO_ROOT = SCRIPT_DIR.parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))

from CheckDocs import parse_front_matter  # noqa: E402

START_MARKER = "<!-- DOC_INDEX:START -->"
END_MARKER = "<!-- DOC_INDEX:END -->"
INDEX_ROOTS = ("Docs", "AI")


def collect_entries(repo_root: Path) -> list[tuple[str, str, str]]:
    """Collects (rel_path, Summary, ReadWhen) from Docs/**/*.md and AI/**/*.md."""
    entries: list[tuple[str, str, str]] = []
    for root_name in INDEX_ROOTS:
        root_dir = repo_root / root_name
        if not root_dir.is_dir():
            continue
        for md_path in root_dir.rglob("*.md"):
            if md_path.name.startswith("."):
                continue
            meta = parse_front_matter(md_path.read_text(encoding="utf-8", errors="replace"))
            if not meta:
                continue
            summary = meta.get("Summary", "").strip()
            read_when = meta.get("ReadWhen", "").strip()
            if not summary or not read_when:
                continue
            rel = md_path.relative_to(repo_root).as_posix()
            entries.append((rel, summary.replace("|", "\\|"), read_when.replace("|", "\\|")))
    entries.sort(key=lambda item: item[0])
    return entries


def render_table(entries: list[tuple[str, str, str]]) -> str:
    lines = [
        "| 文档 | 内容 | 什么时候读 |",
        "|---|---|---|",
    ]
    for rel, summary, read_when in entries:
        lines.append(f"| `{rel}` | {summary} | {read_when} |")
    return "\n".join(lines)


def locate_markers(content: str) -> tuple[int, int] | str:
    """Validates START and END marker uniqueness and order.

    Returns (start_end_idx, end_start_idx) or an error message string.
    """
    start_count = content.count(START_MARKER)
    end_count = content.count(END_MARKER)
    if start_count != 1 or end_count != 1:
        return (
            f"Expected exactly 1 '{START_MARKER}' and 1 '{END_MARKER}', "
            f"found {start_count} and {end_count}."
        )
    start_idx = content.index(START_MARKER)
    end_idx = content.index(END_MARKER)
    if start_idx >= end_idx:
        return f"'{START_MARKER}' must appear before '{END_MARKER}'."
    return start_idx + len(START_MARKER), end_idx


def update_or_check(agents_path: Path, repo_root: Path, check_only: bool) -> int:
    if not agents_path.is_file():
        print(f"ERROR: Target file not found: {agents_path}", file=sys.stderr)
        return 2

    raw_bytes = agents_path.read_bytes()
    content = raw_bytes.decode("utf-8")
    located = locate_markers(content)
    if isinstance(located, str):
        print(f"ERROR: {located}", file=sys.stderr)
        return 2

    inner_start, inner_end = located
    entries = collect_entries(repo_root)
    new_block = "\n" + render_table(entries) + "\n"
    old_block = content[inner_start:inner_end]
    normalized_old_block = old_block.replace("\r\n", "\n")

    if normalized_old_block == new_block:
        print(f"GenerateDocIndex: OK ({len(entries)} entries up-to-date).")
        return 0

    if check_only:
        diff = difflib.unified_diff(
            normalized_old_block.splitlines(),
            new_block.splitlines(),
            fromfile="AGENTS.md (current DOC_INDEX)",
            tofile="AGENTS.md (generated DOC_INDEX)",
            lineterm="",
        )
        print("GenerateDocIndex FAILED: AGENTS.md document index is out of date:")
        for line in diff:
            print(line)
        print("\nRun: .venv\\Scripts\\python.exe Scripts/GenerateDocIndex.py")
        return 1

    updated = content[:inner_start] + new_block + content[inner_end:]
    agents_path.write_text(updated, encoding="utf-8", newline="\n")
    print(f"GenerateDocIndex: updated {agents_path} ({len(entries)} entries).")
    return 0


def run_self_test() -> int:
    failures: list[str] = []
    with tempfile.TemporaryDirectory(prefix="mjq_docidx_selftest_") as tmp:
        root = Path(tmp)
        (root / "Docs" / "Project").mkdir(parents=True)
        (root / "AI").mkdir(parents=True)
        (root / "Docs" / "Project" / "Overview.md").write_text(
            "---\nTitle: Overview\nSummary: Sum A\nReadWhen: When A\nStatus: Approved\n---\n",
            encoding="utf-8",
            newline="\n",
        )
        (root / "AI" / "Rules.md").write_text(
            "---\nTitle: Rules\nSummary: Sum B\nReadWhen: When B\nStatus: Approved\n---\n",
            encoding="utf-8",
            newline="\n",
        )
        agents = root / "AGENTS.md"
        # 1. Missing markers -> exit 2, file unchanged
        original_missing = "# Header\nno markers\n"
        agents.write_text(original_missing, encoding="utf-8", newline="\n")
        if update_or_check(agents, root, check_only=False) != 2:
            failures.append("Expected exit 2 for missing markers")
        if agents.read_text(encoding="utf-8") != original_missing:
            failures.append("File modified when markers were missing")

        # 2. Reversed markers -> exit 2
        agents.write_text(f"{END_MARKER}\n{START_MARKER}\n", encoding="utf-8", newline="\n")
        if update_or_check(agents, root, check_only=False) != 2:
            failures.append("Expected exit 2 for reversed markers")

        # 3. Duplicate markers -> exit 2
        agents.write_text(f"{START_MARKER}\n{START_MARKER}\n{END_MARKER}\n", encoding="utf-8", newline="\n")
        if update_or_check(agents, root, check_only=False) != 2:
            failures.append("Expected exit 2 for duplicate markers")

        # 4. Valid markers -> --check detects drift (1), write fixes (0), repeat write idempotent, --check passes (0)
        agents.write_text(f"# Top\n{START_MARKER}\nstale\n{END_MARKER}\n# Bottom\n", encoding="utf-8", newline="\n")
        if update_or_check(agents, root, check_only=True) != 1:
            failures.append("Expected exit 1 on stale index under --check")
        if update_or_check(agents, root, check_only=False) != 0:
            failures.append("Expected exit 0 when generating index")
        after_first = agents.read_text(encoding="utf-8")
        if "# Top\n" not in after_first or "# Bottom\n" not in after_first:
            failures.append("Outer content outside markers was altered")
        if update_or_check(agents, root, check_only=False) != 0:
            failures.append("Expected exit 0 on second idempotent run")
        if agents.read_text(encoding="utf-8") != after_first:
            failures.append("Index generation is not idempotent")
        if update_or_check(agents, root, check_only=True) != 0:
            failures.append("Expected exit 0 under --check after generation")

        # 5. CRLF normalization under --check must still pass when content matches
        crlf_text = after_first.replace("\n", "\r\n")
        agents.write_bytes(crlf_text.encode("utf-8"))
        if update_or_check(agents, root, check_only=True) != 0:
            failures.append("Expected exit 0 under --check when AGENTS.md uses CRLF line endings")

    if failures:
        print("SELF-TEST FAILED:")
        for item in failures:
            print(f"  - {item}")
        return 1
    print("SELF-TEST PASSED: marker guards, drift detection, generation, and idempotency verified.")
    return 0


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Generate or verify AGENTS.md document index.")
    parser.add_argument("--check", action="store_true", help="Check for drift without writing.")
    parser.add_argument("--self-test", action="store_true", help="Run self-tests in a temporary directory.")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    if args.self_test:
        return run_self_test()
    return update_or_check(REPO_ROOT / "AGENTS.md", REPO_ROOT, check_only=args.check)


if __name__ == "__main__":
    sys.exit(main())
