"""The tools read the game's addresses from the decomp's maps."""

from __future__ import annotations

import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest import mock

from tools import game_symbols


class GameSymbolTests(unittest.TestCase):
    def setUp(self) -> None:
        game_symbols._image.cache_clear()
        self.addCleanup(game_symbols._image.cache_clear)

    def test_a_name_belongs_to_its_image(self) -> None:
        with TemporaryDirectory() as directory:
            maps = Path(directory)
            (maps / "title.txt").write_text("// $20\nstart = 0x00003330; // type:func\n")
            (maps / "ram.txt").write_text("level = 0x00000020; // type:data word\n")
            with mock.patch.object(game_symbols, "SYMBOLS", maps):
                self.assertEqual(game_symbols.address("title", "start"), 0x3330)
                self.assertEqual(game_symbols.address("ram", "level"), 0x20)
                with self.assertRaises(KeyError):
                    game_symbols.address("title", "level")


if __name__ == "__main__":
    unittest.main()
