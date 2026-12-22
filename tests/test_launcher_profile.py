"""The file RecompLauncher sets the game up from must match the game it ships with."""

from __future__ import annotations

import json
import unittest

from tools.release_common import LAUNCHER_PROFILE, ROOT


class LauncherProfileTests(unittest.TestCase):
    def setUp(self) -> None:
        self.profile = json.loads(LAUNCHER_PROFILE.read_text(encoding="utf-8"))

    def test_every_setting_is_one_the_game_reads(self) -> None:
        source = "".join(
            path.read_text(encoding="utf-8", errors="replace")
            for path in (ROOT / "src").rglob("*.c")
        )
        for setting in self.profile["settings"]:
            keys = set(setting["defaults"])
            for choice in setting["choices"]:
                keys |= set(choice["set"])
            for key in keys:
                self.assertIn(f'"{key}"', source, setting["id"])

    def test_the_first_choice_matching_the_defaults_is_a_real_one(self) -> None:
        for setting in self.profile["settings"]:
            defaults = setting["defaults"].items()
            matching = [
                choice for choice in setting["choices"] if choice["set"].items() <= defaults
            ]
            self.assertEqual(len(matching), 1, setting["id"])

    def test_everything_is_kept_in_the_launcher_folder(self) -> None:
        places = list(self.profile["saves"])
        for files in (
            *self.profile["folders"].values(),
            *(entry["file"] for entry in self.profile["config"]),
        ):
            places += [entry["path"] for entry in files]
        for place in places:
            self.assertTrue(place.startswith("{data}/benefactor"), place)

    def test_each_disk_is_passed_to_the_game(self) -> None:
        arguments = self.profile["start"]["args"]
        for disk in self.profile["inputs"]:
            self.assertIn(f"--{disk['id']}={{input:{disk['id']}}}", arguments)


if __name__ == "__main__":
    unittest.main()
