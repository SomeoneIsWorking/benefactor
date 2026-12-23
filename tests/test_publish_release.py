from __future__ import annotations

import sys
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest import mock

from tools import pinned_revisions, publish_release


def fill(package: Path, content: dict[str, bytes]) -> None:
    with zipfile.ZipFile(package, "w") as archive:
        for name, data in content.items():
            archive.writestr(name, data)


class ReleasePublicationTests(unittest.TestCase):
    def test_publication_stages_only_asset_free_packages(self) -> None:
        with tempfile.TemporaryDirectory() as name:
            activity = Path(name)
            macos = activity / publish_release.MACOS_PACKAGE
            android = activity / publish_release.ANDROID_PACKAGE
            app = {
                "Benefactor.app/": b"",
                "Benefactor.app/Contents/MacOS/Benefactor": b"synthetic",
                "recomplauncher.json": b"{}",
            }
            with self.assertRaisesRegex(SystemExit, "makes the macOS package or"):
                publish_release.stage_assets(activity)
            fill(macos, app)
            assets = publish_release.stage_assets(activity)
            self.assertEqual((macos,), assets)
            command = publish_release.upload_command("v1.0.0", assets)
            self.assertEqual(["gh", "release", "upload", "v1.0.0"], command[:4])
            self.assertLessEqual({str(path) for path in assets}, set(command))
            fill(android, {"lib/arm64-v8a/libmain.so": b"synthetic", "resources.arsc": b"s"})
            with self.assertRaisesRegex(SystemExit, "makes the macOS package or"):
                publish_release.stage_assets(activity)
            macos.unlink()
            self.assertEqual((android,), publish_release.stage_assets(activity))

    def test_a_package_with_the_wrong_content_is_refused(self) -> None:
        with tempfile.TemporaryDirectory() as name:
            windows = Path(name) / "Benefactor-windows-x86_64.zip"
            program = {"benefactor-pc.exe": b"synthetic"}
            profile = {"recomplauncher.json": b"{}"}
            fill(windows, program | profile)
            publish_release.inspect_package(windows)
            for content, refusal in (
                (program, "lacks recomplauncher.json"),
                (program | profile | {"lib/liblucent.a": b"synthetic"}, "developer files"),
                (program | profile | {"nested/Disk.1": b"player data"}, "player-owned entry"),
            ):
                fill(windows, content)
                with self.assertRaisesRegex(SystemExit, refusal):
                    publish_release.inspect_package(windows)
            appimage = Path(name) / "Benefactor-x86_64.AppImage"
            appimage.write_bytes(b"\x7fELFsynthetic AppImage")
            publish_release.inspect_package(appimage)
            appimage.write_bytes(b"not a program")
            with self.assertRaisesRegex(SystemExit, "not an ELF"):
                publish_release.inspect_package(appimage)

    def test_tag_must_match_the_version_file(self) -> None:
        version = (publish_release.ROOT / "version.txt").read_text(encoding="utf-8").strip()
        with (
            mock.patch.object(
                sys,
                "argv",
                ["publish_release.py", "--tag", "v9.9.9", "--artifacts", "build/release"],
            ),
            mock.patch.dict("os.environ", {"GITHUB_REF": "refs/tags/v9.9.9", "GH_TOKEN": "test"}),
            self.assertRaisesRegex(SystemExit, "does not match version.txt"),
        ):
            publish_release.main()
        self.assertRegex(version, r"^\d+\.\d+\.\d+$")

    def test_only_a_waiting_draft_takes_the_packages(self) -> None:
        for draft, refusal in ((None, "has no draft"), (False, "already public")):
            with (
                mock.patch.object(publish_release, "is_draft_release", return_value=draft),
                self.assertRaisesRegex(SystemExit, refusal),
            ):
                publish_release.require_draft("v1.0.0")
        with mock.patch.object(publish_release, "is_draft_release", return_value=True):
            publish_release.require_draft("v1.0.0")

    def test_every_pin_is_read_from_the_workflow(self) -> None:
        # The workflow is the one list of pins; a second hand-kept list drifts.
        pins = pinned_revisions.pinned_revisions(publish_release.ROOT / pinned_revisions.WORKFLOW)
        self.assertGreaterEqual(len(pins), 5)
        for pin in pins:
            self.assertRegex(pin.revision, r"^[0-9a-f]{40}$")
            self.assertIn("/", pin.repository)

    def test_an_unpushed_pin_refuses_publication(self) -> None:
        # The failure this gate exists for: a revision that only exists locally.
        unpushed = pinned_revisions.Pin("SomeoneIsWorking/lucent", "0" * 40)
        with mock.patch.object(pinned_revisions, "revision_exists", return_value=False) as exists:
            missing = pinned_revisions.missing_revisions((unpushed,))
        exists.assert_called_once()
        self.assertEqual(missing, (unpushed,))
        with (
            mock.patch.object(pinned_revisions, "revision_exists", return_value=False),
            mock.patch.object(
                sys,
                "argv",
                ["pinned_revisions.py"],
            ),
            self.assertRaisesRegex(SystemExit, "not on the remote"),
        ):
            pinned_revisions.main()

    def test_branch_run_cannot_publish(self) -> None:
        version = (publish_release.ROOT / "version.txt").read_text(encoding="utf-8").strip()
        with (
            mock.patch.object(
                sys,
                "argv",
                ["publish_release.py", "--tag", f"v{version}", "--artifacts", "build/release"],
            ),
            mock.patch.dict("os.environ", {"GITHUB_REF": "refs/heads/main", "GH_TOKEN": "test"}),
            self.assertRaisesRegex(SystemExit, "matching pushed tag"),
        ):
            publish_release.main()


if __name__ == "__main__":
    unittest.main()
