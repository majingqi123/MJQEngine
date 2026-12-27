#!/usr/bin/env python3
"""Documentation metadata, ID reference, naming, and relative link checker (ADR-0003).

Uses only the Python 3.11+ standard library.

Exit codes:
  0 = All checks passed
  1 = One or more violations found
  2 = Environment, argument, or runtime error
"""

from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
import tempfile
import urllib.parse
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent

EXCLUDED_DIRS = {".git", ".venv", "out", "ThirdParty", ".github", ".vs", ".vscode"}
NAMING_ROOTS = ("Docs", "AI", "Work", "Source", "Tests", "Examples", "Templates", "Scripts", "CMake")
ALLOWED_FILENAMES = {
    "README.md",
    "AGENTS.md",
    "CLAUDE.md",
    "copilot-instructions.md",
    "Upstream.md",
    "FailureReport.md",
}
FAILURE_REPORT_RE = re.compile(r"^FailureReport-\d{2}\.md$")
NUMBERED_DOC_RE = re.compile(r"^(ADR|REQ|PROP)-\d{4}-([A-Za-z0-9]+(?:-[A-Za-z0-9]+)*)\.md$")
THIRDPARTY_EVAL_RE = re.compile(r"^PROP-\d{4}-ThirdParty-[A-Za-z0-9]+\.md$")
ID_REF_RE = re.compile(r"^(REQ|PROP|ADR)-\d{4}$")
DATE_RE = re.compile(r"^\d{4}-\d{2}-\d{2}$")
VALID_LEVELS = {"S", "M", "L"}

BASE_REQUIRED_FIELDS = ("Title", "Summary", "ReadWhen", "Status", "Owner", "Created", "Updated")

# Inline markdown links and images: [text](target) or ![alt](target)
INLINE_LINK_RE = re.compile(r"!?\[[^\]]*\]\(([^)]+)\)")
# Backtick inline code spans
INLINE_CODE_RE = re.compile(r"(`+)([^`]|(?<!`)\1(?!`))*?\1")
# Fenced code block opener/closer (3+ backticks or tildes)
FENCE_RE = re.compile(r"^\s*(`{3,}|~{3,})")


def parse_front_matter(text: str) -> dict[str, str] | None:
    """Parses flat Key: Value YAML-like front matter at the very start of a Markdown file.

    Returns None if the file does not start with a valid '---' front matter block.
    Only flat single-line entries are supported by project convention (DocumentationRules.md).
    """
    normalized = text.lstrip("\ufeff")
    lines = normalized.splitlines()
    if not lines or lines[0].strip() != "---":
        return None
    end_idx = None
    for idx in range(1, len(lines)):
        if lines[idx].strip() == "---":
            end_idx = idx
            break
    if end_idx is None:
        return None
    data: dict[str, str] = {}
    for raw in lines[1:end_idx]:
        stripped = raw.strip()
        if not stripped or stripped.startswith("#"):
            continue
        if ":" not in raw:
            continue
        key, val = raw.split(":", 1)
        data[key.strip()] = val.strip()
    return data


def list_repo_files(repo_root: Path) -> list[Path]:
    """Lists tracked and non-ignored untracked files via git ls-files, falling back to os.walk."""
    try:
        proc = subprocess.run(
            ["git", "ls-files", "--cached", "--others", "--exclude-standard"],
            cwd=repo_root,
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            check=False,
        )
        if proc.returncode == 0:
            files = []
            for line in proc.stdout.splitlines():
                rel = line.strip()
                if not rel:
                    continue
                p = Path(rel)
                if any(part in EXCLUDED_DIRS for part in p.parts):
                    continue
                full = repo_root / p
                if full.is_file():
                    files.append(full)
            return sorted(set(files))
    except OSError:
        pass

    result: list[Path] = []
    for root, dirs, filenames in os.walk(repo_root):
        dirs[:] = [d for d in dirs if d not in EXCLUDED_DIRS]
        for fname in filenames:
            result.append(Path(root) / fname)
    return sorted(result)


def classify_doc(rel: Path) -> dict | None:
    """Classifies a Markdown file according to ADR-0003 metadata and Status matrix."""
    parts = rel.parts
    if not parts:
        return None
    top = parts[0]

    if top == "Docs":
        return {"group": "docs", "statuses": {"Draft", "Approved", "Superseded", "Deprecated"}, "require_id": False, "is_template": False}
    if top == "AI":
        is_template = len(parts) > 1 and parts[1] == "Templates"
        return {"group": "ai", "statuses": {"Draft", "Approved", "Superseded", "Deprecated"}, "require_id": False, "is_template": is_template}
    if top == "Work" and len(parts) > 1:
        sub = parts[1]
        if sub == "Requests":
            return {"group": "request", "statuses": {"Draft", "Confirmed", "Rejected"}, "require_id": True, "is_template": False}
        if sub == "Proposals":
            if THIRDPARTY_EVAL_RE.match(rel.name):
                return {"group": "thirdparty_eval", "statuses": {"Draft", "Final"}, "require_id": False, "is_template": False}
            return {"group": "proposal", "statuses": {"Draft", "Approved", "Rejected"}, "require_id": True, "is_template": False}
        if sub == "Tasks":
            return {"group": "task", "statuses": {"Draft", "Active", "Completed"}, "require_id": False, "is_template": False}
        if sub == "Deliveries":
            if rel.name == "DevelopmentReport.md":
                return {"group": "dev_report", "statuses": {"Draft", "Accepted", "Rejected"}, "require_id": False, "is_template": False}
            return {"group": "delivery_other", "statuses": {"Draft", "Final"}, "require_id": False, "is_template": False}
    return None


def is_pascal_name(name: str) -> bool:
    """Checks PascalCase with acronym flexibility (e.g., AI, RHI, GPUInstancing, OpenGL)."""
    if not name:
        return False
    if not name[0].isupper():
        return False
    return bool(re.match(r"^[A-Z][A-Za-z0-9]*$", name))


def check_naming(md_files: list[Path], repo_root: Path) -> list[str]:
    violations: list[str] = []
    checked_dirs: set[Path] = set()
    for path in md_files:
        rel = path.relative_to(repo_root)
        if not rel.parts or rel.parts[0] not in NAMING_ROOTS:
            continue
        if rel.name.startswith("."):
            continue
        # Check directories along path
        cur = Path()
        for d in rel.parts[:-1]:
            cur = cur / d
            if cur in checked_dirs:
                continue
            checked_dirs.add(cur)
            if not is_pascal_name(d):
                violations.append(f"{cur.as_posix()}: directory name '{d}' is not PascalCase")
        # Check markdown file name
        fname = rel.name
        if fname in ALLOWED_FILENAMES or FAILURE_REPORT_RE.match(fname):
            continue
        if NUMBERED_DOC_RE.match(fname):
            continue
        stem = rel.stem
        if not is_pascal_name(stem):
            violations.append(f"{rel.as_posix()}: markdown file name '{fname}' is not PascalCase")
    return violations


def strip_optional_title(raw_target: str) -> str:
    """Strips optional link title from markdown inline link destination."""
    s = raw_target.strip()
    if s.startswith("<") and ">" in s:
        return s[1 : s.index(">")].strip()
    match = re.match(r'^(\S+)\s+(?:"[^"]*"|\'[^\']*\'|\([^)]*\))$', s)
    if match:
        return match.group(1)
    return s


def resolve_case_sensitive(base_dir: Path, raw_rel_path: str) -> tuple[bool, str]:
    """Resolves a forward-slash relative path from base_dir with strict per-segment case sensitivity."""
    if "\\" in raw_rel_path:
        return False, "contains backslash '\\' (use forward slash '/' in Markdown links)"

    decoded = urllib.parse.unquote(raw_rel_path)
    if decoded.startswith("/"):
        return False, "root-absolute path is not allowed (use relative path)"

    cur = base_dir.resolve()
    parts = decoded.split("/")
    for seg in parts:
        if seg in ("", "."):
            continue
        if seg == "..":
            cur = cur.parent
            continue
        if not cur.is_dir():
            return False, f"parent directory does not exist: {cur}"
        try:
            entries = os.listdir(cur)
        except OSError as exc:
            return False, f"cannot list directory {cur}: {exc}"
        if seg not in entries:
            lower_map = {e.lower(): e for e in entries}
            if seg.lower() in lower_map:
                return False, f"case mismatch for '{seg}' (actual on disk: '{lower_map[seg.lower()]}')"
            return False, f"target not found: '{decoded}'"
        cur = cur / seg
    return True, ""


def extract_body_links(text: str) -> list[tuple[int, str]]:
    """Extracts (lineno, raw_target) for inline links outside fenced code blocks and inline code."""
    results: list[tuple[int, str]] = []
    in_fence = False
    fence_char = ""
    fence_len = 0

    for lineno, line in enumerate(text.splitlines(), start=1):
        fence_match = FENCE_RE.match(line)
        if fence_match:
            marker = fence_match.group(1)
            if not in_fence:
                in_fence = True
                fence_char = marker[0]
                fence_len = len(marker)
            elif marker[0] == fence_char and len(marker) >= fence_len and line.strip() == marker:
                in_fence = False
            continue
        if in_fence:
            continue

        # Strip inline code spans before scanning for links
        cleaned = INLINE_CODE_RE.sub(lambda m: " " * len(m.group(0)), line)
        for match in INLINE_LINK_RE.finditer(cleaned):
            results.append((lineno, match.group(1)))
    return results


def check_links(md_files: list[Path], repo_root: Path) -> list[str]:
    """Checks relative links in Markdown bodies. Note: #anchor fragments are stripped, not validated."""
    violations: list[str] = []
    for path in md_files:
        rel = path.relative_to(repo_root)
        text = path.read_text(encoding="utf-8", errors="replace")
        for lineno, raw_target in extract_body_links(text):
            target = strip_optional_title(raw_target)
            if not target:
                continue
            lower = target.lower()
            if lower.startswith(("http://", "https://", "mailto:", "file://", "#")):
                continue
            path_part = target.split("#", 1)[0].split("?", 1)[0]
            if not path_part:
                continue
            ok, reason = resolve_case_sensitive(path.parent, path_part)
            if not ok:
                violations.append(f"{rel.as_posix()}:{lineno}: broken link '{target}' ({reason})")
    return violations


def run_checks(repo_root: Path) -> list[str]:
    """Runs all documentation checks against repo_root and returns a list of violation strings."""
    all_files = list_repo_files(repo_root)
    md_files = [
        f
        for f in all_files
        if f.suffix.lower() == ".md" and not f.relative_to(repo_root).name.startswith(".")
    ]

    violations: list[str] = []
    id_to_file: dict[str, Path] = {}
    parsed_meta: list[tuple[Path, Path, dict, dict[str, str]]] = []

    # 1. Front matter metadata & Status validation + ID collection
    for path in md_files:
        rel = path.relative_to(repo_root)
        rule = classify_doc(rel)
        if rule is None:
            continue

        text = path.read_text(encoding="utf-8", errors="replace")
        meta = parse_front_matter(text)
        if meta is None:
            violations.append(f"{rel.as_posix()}: missing or malformed starting front matter block")
            continue

        for field in BASE_REQUIRED_FIELDS:
            if not meta.get(field):
                violations.append(f"{rel.as_posix()}: missing required metadata field '{field}'")

        status = meta.get("Status", "")
        if status and status not in rule["statuses"]:
            allowed = ", ".join(sorted(rule["statuses"]))
            violations.append(f"{rel.as_posix()}: invalid Status '{status}' (allowed: {allowed})")

        if status == "Superseded" and not meta.get("SupersededBy"):
            violations.append(f"{rel.as_posix()}: Status is Superseded but 'SupersededBy' is empty")

        if rule["require_id"]:
            for extra in ("ID", "Version", "Level"):
                if not meta.get(extra):
                    violations.append(f"{rel.as_posix()}: missing required field '{extra}'")

        if not rule["is_template"]:
            for date_field in ("Created", "Updated"):
                dval = meta.get(date_field, "")
                if dval and not DATE_RE.match(dval):
                    violations.append(f"{rel.as_posix()}: invalid {date_field} date '{dval}' (expected YYYY-MM-DD)")
            level = meta.get("Level", "")
            if level and level not in VALID_LEVELS:
                violations.append(f"{rel.as_posix()}: invalid Level '{level}' (expected S, M, or L)")

        doc_id = meta.get("ID", "")
        if doc_id and not (rule["is_template"] and "xxxx" in doc_id):
            if doc_id in id_to_file:
                prev_rel = id_to_file[doc_id].relative_to(repo_root).as_posix()
                violations.append(f"{rel.as_posix()}: duplicate ID '{doc_id}' (already defined in {prev_rel})")
            else:
                id_to_file[doc_id] = path

        parsed_meta.append((path, rel, rule, meta))

    # 2. Related field (mixed ID + relative path syntax)
    for path, rel, rule, meta in parsed_meta:
        related = meta.get("Related", "")
        if not related:
            continue
        for token in [t.strip() for t in related.split(",")]:
            if not token:
                continue
            if rule["is_template"] and "xxxx" in token:
                continue
            if ID_REF_RE.match(token):
                if token not in id_to_file:
                    violations.append(f"{rel.as_posix()}: Related ID '{token}' does not exist")
            elif re.match(r"^(REQ|PROP|ADR)-", token) and "xxxx" not in token and "/" not in token and not token.endswith(".md"):
                violations.append(f"{rel.as_posix()}: Related ID '{token}' does not exist or has invalid format")
            else:
                ok, reason = resolve_case_sensitive(path.parent, token.split("#", 1)[0])
                if not ok:
                    violations.append(f"{rel.as_posix()}: Related path '{token}' is invalid ({reason})")

    # 3. Naming check
    violations.extend(check_naming(md_files, repo_root))

    # 4. Relative link check
    violations.extend(check_links(md_files, repo_root))

    return violations


def run_self_test() -> int:
    failures: list[str] = []
    with tempfile.TemporaryDirectory(prefix="mjq_docs_selftest_") as tmp:
        root = Path(tmp)
        (root / "Docs" / "Standards").mkdir(parents=True)
        (root / "Work" / "Requests").mkdir(parents=True)
        (root / "Work" / "Proposals").mkdir(parents=True)
        (root / "AI" / "Templates").mkdir(parents=True)

        # Valid target with Chinese filename outside NAMING_ROOTS to test URL-encoded link resolution
        (root / "Notes").mkdir(parents=True)
        cn_doc = root / "Notes" / "中文文档.md"
        cn_doc.write_text("# CN\n", encoding="utf-8", newline="\n")
        # Valid doc with fence code fake link, url-encoded Chinese link, and link title
        good_doc = root / "Docs" / "Standards" / "GoodDoc.md"
        good_doc.write_text(
            "---\nTitle: Good\nSummary: s\nReadWhen: r\nStatus: Approved\nOwner: MJQ\nCreated: 2026-12-16\nUpdated: 2026-12-16\n"
            "Related: REQ-0001, GoodDoc.md\n---\n\n"
            "~~~markdown\n[fake](DoesNotExist.md)\n~~~\n"
            "```markdown\nID: REQ-0001\n[fake2](AlsoMissing.md)\n```\n"
            "[cn](../../Notes/%E4%B8%AD%E6%96%87%E6%96%87%E6%A1%A3.md \"Title\")\n",
            encoding="utf-8",
            newline="\n",
        )
        # Template with xxxx placeholders (must NOT fail)
        tmpl = root / "AI" / "Templates" / "Proposal.md"
        tmpl.write_text(
            "---\nID: PROP-xxxx\nVersion: 1\nTitle: T\nSummary: s\nReadWhen: r\nStatus: Draft\nOwner: MJQ\n"
            "Created: YYYY-MM-DD\nUpdated: YYYY-MM-DD\nLevel: M | L\nRelated: REQ-xxxx\n---\n",
            encoding="utf-8",
            newline="\n",
        )
        # ThirdParty eval (Final, no ID/Version/Level required)
        tp = root / "Work" / "Proposals" / "PROP-0001-ThirdParty-Foo.md"
        tp.write_text(
            "---\nTitle: Foo\nSummary: s\nReadWhen: r\nStatus: Final\nOwner: MJQ\nCreated: 2026-12-16\nUpdated: 2026-12-16\n---\n",
            encoding="utf-8",
            newline="\n",
        )
        # Valid REQ-0001
        req1 = root / "Work" / "Requests" / "REQ-0001-First.md"
        req1.write_text(
            "---\nID: REQ-0001\nVersion: 1\nLevel: L\nTitle: R1\nSummary: s\nReadWhen: r\nStatus: Confirmed\nOwner: MJQ\n"
            "Created: 2026-12-16\nUpdated: 2026-12-16\n---\n",
            encoding="utf-8",
            newline="\n",
        )

        clean_issues = run_checks(root)
        if clean_issues:
            failures.append(f"Expected 0 issues in clean fixture, got: {clean_issues}")

        # Negative tests
        # 1) Duplicate ID + invalid Status + missing ID ref + missing path ref
        bad_req = root / "Work" / "Requests" / "REQ-0002-bad_name.md"
        bad_req.write_text(
            "---\nID: REQ-0001\nVersion: 1\nLevel: L\nTitle: R2\nSummary: s\nReadWhen: r\nStatus: Approved\nOwner: MJQ\n"
            "Created: 2026-12-16\nUpdated: 2026-12-16\nRelated: REQ-9999, Missing.md\n---\n\n"
            "[bs](..\\Standards\\GoodDoc.md)\n"
            "[case](../../Docs/Standards/gooddoc.md)\n",
            encoding="utf-8",
            newline="\n",
        )
        # 2) Missing metadata field
        bad_doc = root / "Docs" / "Standards" / "MissingMeta.md"
        bad_doc.write_text("---\nTitle: M\nStatus: Approved\n---\n", encoding="utf-8", newline="\n")

        issues = "\n".join(run_checks(root))
        expected_snippets = [
            "duplicate ID 'REQ-0001'",
            "invalid Status 'Approved'",
            "Related ID 'REQ-9999'",
            "Related path 'Missing.md'",
            "not PascalCase",
            "backslash",
            "case mismatch",
            "missing required metadata field 'Summary'",
        ]
        for snippet in expected_snippets:
            if snippet not in issues:
                failures.append(f"Missing expected violation '{snippet}' in:\n{issues}")

    if failures:
        print("SELF-TEST FAILED:")
        for f in failures:
            print(f"  - {f}")
        return 1

    print("SELF-TEST PASSED: metadata, status matrix, template placeholders, ID/Related, naming, and strict link checks verified.")
    return 0


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="MJQEngine documentation checker.")
    parser.add_argument("--self-test", action="store_true", help="Run temporary negative-case self-tests.")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    if args.self_test:
        return run_self_test()

    violations = run_checks(REPO_ROOT)
    if violations:
        print(f"CheckDocs FAILED ({len(violations)} issue(s)):")
        for v in violations:
            print(f"  - {v}")
        return 1
    print("CheckDocs PASSED: 0 issues found.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
