from __future__ import annotations

import hashlib
import subprocess
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest import mock

from tools import release, release_build
from tools.release import draft_command, relink, sign_command, take_back, write_sums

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

    def test_each_package_is_vouched_for_in_its_own_way(self) -> None:
        command = sign_command(
            "0.9.0", "a" * 40, Path("packages"), release.BUILT_HERE | release.MACOS, release.ANDROID
        )
        self.assertEqual("a" * 40, command[command.index("--commit") + 1])
        self.assertIn(".github/workflows/release.yml", command)
        here = [command[at + 1] for at, word in enumerate(command) if word == "--built-here"]
        self.assertEqual(
            [
                "linux-x86_64=Benefactor-x86_64.AppImage",
                "windows-x86_64=Benefactor-windows-x86_64.zip",
                "macos-arm64=Benefactor-macos-arm64.zip",
            ],
            here,
        )
        attested = [word for word in command if "=" in word and word not in here]
        self.assertEqual(["android-arm64=Benefactor-arm64-v8a-release.apk"], attested)

    def test_the_sums_name_every_package(self) -> None:
        with tempfile.TemporaryDirectory() as name:
            folder = Path(name)
            packages = (release.BUILT_HERE | release.MACOS | release.ANDROID).values()
            for package in packages:
                (folder / package).write_bytes(package.encode())
            write_sums(folder)
            lines = (folder / "SHA256SUMS").read_text().splitlines()
            self.assertEqual(
                sorted(f"{hashlib.sha256(each.encode()).hexdigest()}  {each}" for each in packages),
                sorted(lines),
            )

    def test_a_package_that_names_the_builders_folder_is_refused(self) -> None:
        with tempfile.TemporaryDirectory() as name:
            folder = Path(name)
            package = folder / "a.zip"
            for text, private in ((b"src/main.c", False), (bytes(Path.home()) + b"/a.c", True)):
                with zipfile.ZipFile(package, "w", zipfile.ZIP_DEFLATED) as archive:
                    archive.writestr("program", b"code\0" + text + b"\0more")
                if private:
                    with self.assertRaisesRegex(SystemExit, "program in a.zip names a folder"):
                        release_build.check_anonymous(folder)
                else:
                    release_build.check_anonymous(folder)

    def test_a_failed_cut_takes_back_only_its_own_commit(self) -> None:
        with tempfile.TemporaryDirectory() as name:
            folder = Path(name)

            def git(*words: str) -> str:
                who = ["-c", "user.name=t", "-c", "user.email=t@example.invalid"]
                command = ["git", *who, "-C", name, *words]
                return subprocess.run(command, check=True, capture_output=True, text=True).stdout

            def commit(text: str) -> str:
                (folder / "version.txt").write_text(text)
                git("add", "version.txt")
                git("commit", "--quiet", "-m", text)
                return git("rev-parse", "HEAD").strip()

            git("init", "--quiet")
            before = commit("1")
            cut = commit("2")
            later = commit("3")
            here = mock.patch.object(release, "output", lambda *words: git(*words[1:]))
            runs = mock.patch.object(release, "run", lambda _, words: git(*words[1:]))
            with here, runs:
                take_back(cut)
                self.assertEqual(later, git("rev-parse", "HEAD").strip())
                git("reset", "--quiet", "--hard", cut)
                take_back(cut)
            self.assertEqual(before, git("rev-parse", "HEAD").strip())
            self.assertEqual("1", (folder / "version.txt").read_text())


if __name__ == "__main__":
    unittest.main()
