import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[2] / "tools"
sys.path.insert(0, str(TOOLS))

import texts  # noqa: E402


class Keys(unittest.TestCase):
    def test_a_number_that_stands_alone_is_a_part(self):
        self.assertEqual(texts.key_of("Door 3"), "Door {1}")
        self.assertEqual(texts.key_of("1,000 of 2.5 m"), "{1} of {2} m")

    def test_other_numbers_stay(self):
        self.assertEqual(texts.key_of("Press R2 for 3D"), "Press R2 for 3D")
        self.assertEqual(texts.key_of("Level {1} of 5"), "Level {1} of 5")

    def test_what_has_no_words_is_no_text(self):
        for text in ("%", "{1} / {2}", "R3", "x3", "exp_grd_barrel"):
            self.assertFalse(texts.is_text(text), text)
        for text in (" km", "R3: search", "Yes"):
            self.assertTrue(texts.is_text(text), text)

    def test_the_section_of_a_page_is_its_title_as_an_id(self):
        self.assertEqual(texts.id_of("Doors, lights & seats"), "doors_lights_seats")


class Sources(unittest.TestCase):
    def check(self, source, *found):
        self.assertEqual(texts.texts_in(source), list(found))

    def test_finds_rows_and_messages(self):
        self.check('Toggle("god mode", on).about("No harm").id("god")', "god mode", "No harm")
        self.check('showHelp({"{1} is gone", name});', "{1} is gone")
        self.check('Message text("it is " "gone");', "it is gone")
        self.check('ask("Remove it?", "It is lost.", [] { remove("this"); });', "Remove it?", "It is lost.")
        self.check('constexpr Page page = {.title = "looks", .items = items};', "looks")
        self.check('return {.number = speed, .unit = isMph ? " mph" : " km/h"};', " mph", " km/h")

    def test_finds_what_reads_like_a_text(self):
        self.check('return isDone ? "It is there." : "Try again.";', "It is there.", "Try again.")
        self.check('constexpr const char *const sizes[] = {"Small", "Large"};', "Small", "Large")
        self.check('return "vehicles/list";')
        self.check('const char *id = "god_mode";')

    def test_leaves_out_what_no_player_sees(self):
        self.check('static_assert(size == 4, "The size is wrong");')
        self.check('log("The list has ", count, " rows");')
        self.check('// showHelp("Old")\n/* "Older" */\n#include "Some.hpp"')
        self.check('Action(Name{"Comet"}, use)')

    def test_names_can_be_marked(self):
        source = '/* The names here are the same in every language. */\nconstexpr Entry cars[] = {{"Comet"}};'
        self.check(source)
        self.check(source + 'void f() { showHelp("Gone"); }', "Gone")


class Files(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        (self.root / "menu").mkdir()
        self.write(
            "listing.txt",
            "Main Menu\tPlayer\nMain Menu > Player\tBack\nMain Menu > Player\tDoor 3\n"
            "Main Menu\tPlayer (12)\n",
        )
        self.write("menu/one.cpp", 'void f() { showHelp("Say \\"yes\\""); }')

    def write(self, name, text):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")

    def english(self):
        return (self.root / "menu/languages/english.toml").read_text(encoding="utf-8")

    def run_tool(self, *arguments):
        tool = [sys.executable, str(TOOLS / "texts.py"), "listing.txt", *arguments]
        return subprocess.run(tool, cwd=self.root, capture_output=True, text=True, check=False)

    def test_writes_every_text_once(self):
        self.assertEqual(self.run_tool().returncode, 0)
        self.assertIn('name = "English"\n\n[texts]\n\n# Main Menu\n"Player" = "Player"\n', self.english())
        self.assertIn('"Door {1}" = "Door {1}"\n', self.english())
        self.assertIn('# In menu/one.cpp\n"Say \\"yes\\"" = "Say \\"yes\\""\n', self.english())

    def test_keeps_what_was_reworded(self):
        self.run_tool()
        self.write(
            "menu/languages/english.toml",
            self.english().replace('"Player" = "Player"', '"Player" = "You"')
            + '\n[texts.player]\n"Back" = "Spine"\n"Lost" = "x"\n',
        )
        self.run_tool()
        self.assertIn('"Player" = "You"\n', self.english())
        self.assertTrue(self.english().endswith('\n[texts.player]\n"Back" = "Spine"\n'))

    def test_the_check_fails_only_for_the_english_file(self):
        self.assertIn("make texts", self.run_tool("--check").stderr)
        self.run_tool()
        self.write("menu/languages/spanish.toml", '[texts]\n"Player" = "Jugador"\n')
        self.assertEqual(self.run_tool("--check").returncode, 0)
        self.write("menu/one.cpp", 'void f() { showHelp("New"); }')
        self.assertEqual(self.run_tool("--check").returncode, 1)

    def test_tells_what_a_language_lacks(self):
        self.write(
            "menu/languages/spanish.toml",
            'name = "Español"\n[texts]\n"Player" = "Jugador"\n"Back" = ""\n"Old" = "Viejo"\n'
            '[texts.nowhere]\n"Back" = "x"\n',
        )
        out = self.run_tool().stdout
        self.assertIn("spanish.toml: 3 of 4 texts are missing, 2 are not used", out)
        self.assertIn('not used: "Old"', out)
        self.assertIn('not used: "Back" in [texts.nowhere]', out)
        missing = self.run_tool("--missing", "spanish").stdout
        self.assertIn('# Main Menu > Player\n"Back" = ""\n"Door {1}" = ""\n', missing)
        self.assertNotIn("Jugador", missing)


if __name__ == "__main__":
    unittest.main()
