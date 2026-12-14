#!/usr/bin/env python3
"""Unit tests for RiffRacer-Customs repository rule checks."""
from __future__ import annotations

from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_repo_rules as rules


def _write(base: Path, rel: str, content: str) -> Path:
    path = base / rel
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")
    return path


class CustomsRepoRulesTests(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)

    def tearDown(self) -> None:
        self.tmp.cleanup()

    def test_version_and_release_notes_summary(self) -> None:
        _write(self.root, "VERSION", "0.3.8-beta.1\n")
        _write(
            self.root,
            "RELEASE-NOTES.md",
            "# RiffRacer Customs 0.3.8-beta.1\n\n"
            "## In-game summary\n\n"
            "- Bullet one.\n"
            "- Bullet two.\n\n"
            "## Full release notes\n\n"
            "- Details.\n",
        )
        self.assertEqual(rules.check_version_format(self.root), [])
        self.assertEqual(rules.check_release_notes_summary(self.root), [])

        _write(self.root, "VERSION", "0.3.8-1\n")
        self.assertTrue(rules.check_version_format(self.root))

        _write(self.root, "VERSION", "0.3.8-beta.1\n")
        _write(
            self.root,
            "RELEASE-NOTES.md",
            "# RiffRacer Customs 0.3.8-beta.1\n\n"
            "## In-game summary\n\n"
            "- \u2014Bad.\n- 2.\n- 3.\n- 4.\n",
        )
        errs = rules.check_release_notes_summary(self.root)
        self.assertTrue(any("Full release notes" in e for e in errs))
        self.assertTrue(any("1..3" in e for e in errs))
        self.assertTrue(any("non-ASCII" in e for e in errs))

        _write(
            self.root,
            "RELEASE-NOTES.md",
            "# RiffRacer Customs 0.3.8-beta.1\n\n"
            "## In-game summary\n\n"
            f"- {'a' * 73}\n\n"
            "## Full release notes\n",
        )
        self.assertTrue(rules.check_release_notes_summary(self.root))

    def test_personal_paths_stray_markdown_and_links(self) -> None:
        _write(self.root, "README.md", "[License](LICENSE)\n")
        _write(self.root, "LICENSE", "MIT\n")
        _write(self.root, "LiveryMaker/main.cpp", "int main(){return 0;}\n")
        self.assertEqual(rules.check_no_personal_paths(self.root), [])
        self.assertEqual(rules.check_no_stray_markdown(self.root), [])
        self.assertEqual(rules.check_markdown_links(self.root), [])

        _write(self.root, "LiveryMaker/leak.cpp", '// ' + '/' + 'home/alice/mods\n')
        self.assertTrue(rules.check_no_personal_paths(self.root))
        _write(self.root, "HANDOFF.md", "# Stray\n")
        _write(self.root, "AGENTS.md", "# Customs\n")
        errs = rules.check_no_stray_markdown(self.root)
        self.assertTrue(any("HANDOFF.md" in e for e in errs))
        self.assertTrue(any("AGENTS.md" in e for e in errs))
        _write(self.root, "README.md", "[Missing](MISSING.md)\n")
        self.assertTrue(rules.check_markdown_links(self.root))


if __name__ == "__main__":
    unittest.main()
