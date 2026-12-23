from __future__ import annotations

import hashlib
import tempfile
import unittest
from pathlib import Path

from tools.release import check_sums, draft_command, relink, sign_command

ENTRY = """release: {
  label: "v0.6.4",
  platforms: "Linux",
  url: "https://github.com/SomeoneIsWorking/%s/releases/tag/v0.6.4",
},
"""


class ReleaseTests(unittest.TestCase):
    def test_only_this_projects_link_moves(self) -> None:
        text, changed = relink(ENTRY % "other" + ENTRY % "benefactor", "0.6.5")
        self.assertEqual(1, changed)
        self.assertEqual(ENTRY % "other" + (ENTRY % "benefactor").replace("0.6.4", "0.6.5"), text)

    def test_the_release_starts_as_a_draft(self) -> None:
        command = draft_command("0.6.5", Path("notes.md"))
        self.assertIn("--draft", command)
        self.assertEqual("v0.6.5", command[3])

    def test_only_what_the_tags_run_built_is_signed(self) -> None:
        command = sign_command("0.9.0", "a" * 40, Path("packages"))
        self.assertEqual("a" * 40, command[command.index("--commit") + 1])
        self.assertIn(".github/workflows/release.yml", command)
        self.assertIn("linux-x86_64=Benefactor-x86_64.AppImage", command)

    def test_sums_must_match_and_cover_every_package(self) -> None:
        with tempfile.TemporaryDirectory() as name:
            folder = Path(name)
            (folder / "a.zip").write_bytes(b"a")
            sums = folder / "SHA256SUMS"
            sums.write_text(f"{hashlib.sha256(b'a').hexdigest()}  a.zip\n")
            check_sums(folder)
            (folder / "self-update.json").write_text("{}")  # from an earlier try
            check_sums(folder)
            (folder / "b.zip").write_bytes(b"b")
            with self.assertRaises(SystemExit):
                check_sums(folder)
            (folder / "b.zip").unlink()
            (folder / "a.zip").write_bytes(b"changed")
            with self.assertRaises(SystemExit):
                check_sums(folder)


if __name__ == "__main__":
    unittest.main()
