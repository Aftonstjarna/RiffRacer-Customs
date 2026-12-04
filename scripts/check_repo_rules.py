#!/usr/bin/env python3
"""Mechanical enforcement checks for RiffRacer-Customs repository invariants."""
from __future__ import annotations

import argparse
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]

SKIP_DIRS = {
    ".git",
    "build",
    "dist",
    "vendor",
    "third_party",
    "node_modules",
    "__pycache__",
}

ALLOWED_MARKDOWN_FILES = {
    "AGENTS.md",
    "README.md",
    "RELEASE-NOTES.md",
    "LiveryMaker/README.md",
}

PERSONAL_PATH_RE = re.compile(
    "(/" + "home/[a-zA-Z0-9._-]+|/var/" + "home/[a-zA-Z0-9._-]+|/tmp/" + "opencode|C:\\\\\\\\Users\\\\\\\\|C:\\\\Users\\\\)"
)
VERSION_RE = re.compile(r"^\d+\.\d+\.\d+(?:-beta\.[1-9]\d*)?$")
LINK_RE = re.compile(r"\[[^\]]+\]\(([^)#?\s]+)(?:#[^)\s]*)?\)")


def _iter_repo_files(root: Path, suffixes: set[str]) -> list[Path]:
    files: list[Path] = []
    for path in sorted(root.rglob("*")):
        rel = path.relative_to(root)
        if any(part in SKIP_DIRS for part in rel.parts):
            continue
        if path.is_file() and path.suffix in suffixes:
            files.append(path)
    return files


def check_version_format(root: Path) -> list[str]:
    vpath = root / "VERSION"
    if not vpath.is_file():
        return ["VERSION file is missing"]
    version = vpath.read_text(encoding="utf-8").strip()
    if not VERSION_RE.match(version):
        return [f"VERSION '{version}' must match X.Y.Z or X.Y.Z-beta.N"]
    return []


def check_release_notes_summary(root: Path) -> list[str]:
    vpath = root / "VERSION"
    npath = root / "RELEASE-NOTES.md"
    if not vpath.is_file() or not npath.is_file():
        return ["VERSION or RELEASE-NOTES.md is missing"]
    version = vpath.read_text(encoding="utf-8").strip()
    source = npath.read_text(encoding="utf-8")
    headings = list(re.finditer(r"^# RiffRacer Customs (\d+\.\d+\.\d+(?:-(?:beta\.)?[1-9]\d*)?)\b[^\n]*$", source, re.MULTILINE))
    matches = [i for i, h in enumerate(headings) if h.group(1) == version]
    if len(matches) != 1:
        return [f"RELEASE-NOTES.md: expected exactly one heading '# RiffRacer Customs {version}'"]
    idx = matches[0]
    start = headings[idx].start()
    end = headings[idx + 1].start() if idx + 1 < len(headings) else len(source)
    section = source[start:end]

    errors: list[str] = []
    if "## In-game summary" not in section:
        errors.append(f"RELEASE-NOTES.md ({version}): missing '## In-game summary'")
        return errors
    after_summary = section.split("## In-game summary", 1)[1]
    if "## Full release notes" not in after_summary:
        errors.append(f"RELEASE-NOTES.md ({version}): '## In-game summary' must be followed by '## Full release notes'")
    summary = after_summary.split("## ", 1)[0]
    bullets = [line[2:].strip() for line in summary.splitlines() if line.startswith("- ")]
    if not (1 <= len(bullets) <= 3):
        errors.append(f"RELEASE-NOTES.md ({version}): expected 1..3 summary bullets, got {len(bullets)}")
    for b in bullets:
        if any(ord(ch) > 127 for ch in b):
            errors.append(f"RELEASE-NOTES.md ({version}): non-ASCII character in bullet '{b}'")
        if len(b) > 72:
            errors.append(f"RELEASE-NOTES.md ({version}): bullet exceeds 72 chars ({len(b)}): '{b}'")
    return errors


def check_no_personal_paths(root: Path) -> list[str]:
    errors: list[str] = []
    exts = {".c", ".h", ".cpp", ".hpp", ".py", ".sh", ".yml", ".yaml", ".json", ".md"}
    for path in _iter_repo_files(root, exts):
        rel = path.relative_to(root).as_posix()
        text = path.read_text(encoding="utf-8", errors="ignore")
        for lineno, line in enumerate(text.splitlines(), 1):
            if PERSONAL_PATH_RE.search(line):
                errors.append(f"{rel}:{lineno}: personal local path detected")
    return errors


def check_no_stray_markdown(root: Path) -> list[str]:
    errors: list[str] = []
    for path in _iter_repo_files(root, {".md"}):
        rel = path.relative_to(root).as_posix()
        if rel not in ALLOWED_MARKDOWN_FILES:
            errors.append(f"{rel}: stray Markdown file outside ALLOWED_MARKDOWN_FILES; document in wiki instead")
    return errors


def check_markdown_links(root: Path) -> list[str]:
    errors: list[str] = []
    for path in _iter_repo_files(root, {".md"}):
        rel = path.relative_to(root).as_posix()
        text = path.read_text(encoding="utf-8", errors="ignore")
        for match in LINK_RE.finditer(text):
            target = match.group(1)
            if "://" in target or target.startswith("mailto:"):
                continue
            resolved = (path.parent / target).resolve()
            if not resolved.exists():
                errors.append(f"{rel}: broken relative markdown link '{target}'")
    return errors


def run_all_checks(root: Path) -> list[str]:
    errors: list[str] = []
    errors.extend(check_version_format(root))
    errors.extend(check_release_notes_summary(root))
    errors.extend(check_no_personal_paths(root))
    errors.extend(check_no_stray_markdown(root))
    errors.extend(check_markdown_links(root))
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    errors = run_all_checks(args.root.resolve())
    if errors:
        for err in errors:
            print(f"ERROR: {err}", file=sys.stderr)
        return 1
    print("All repo rule checks passed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
