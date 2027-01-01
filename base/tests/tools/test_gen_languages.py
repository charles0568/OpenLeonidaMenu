import os
import subprocess
import tempfile
import unittest
from pathlib import Path

TOOL = Path(__file__).resolve().parents[3] / os.environ.get("GEN_LANGUAGES", "build/tools/gen_languages")


@unittest.skipUnless(TOOL.exists(), "make test-base builds the tool")
class GenLanguages(unittest.TestCase):
    def run_tool(self, **languages):
        with tempfile.TemporaryDirectory() as folder:
            for name, text in languages.items():
                (Path(folder) / f"{name}.toml").write_text(text, encoding="utf-8")
            out = Path(folder) / "out.hpp"
            done = subprocess.run([TOOL, folder, out], capture_output=True, text=True, check=False)
            return done, out.read_text(encoding="utf-8") if out.exists() else ""

    def test_a_text_that_is_as_in_the_code_takes_no_room(self):
        done, out = self.run_tool(english='name = "English"\n[texts]\n"Yes" = "Yes"\n')
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertIn('.file = "english", .name = "English"', out)
        self.assertIn(".isAsInCode = 1}, .table = {}}", out)
        self.assertNotIn("uint64_t table", out)

    def test_makes_a_table_for_the_others(self):
        done, out = self.run_tool(chinese='name = "简体中文"\n[texts]\n"Yes" = "是"\n')
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertIn('.name = "简体中文", .letters = Letters{1}, .isAsInCode = 0}, .table = table0}', out)
        self.assertIn("inline constexpr uint64_t table0[] = {0x", out)

    def test_a_wrong_line_stops_the_build(self):
        done, _ = self.run_tool(spanish='name = "Español"\n[texts]\n"Yes" = "Sí\n')
        self.assertEqual(done.returncode, 1)
        self.assertIn("spanish.toml, line 3: ", done.stderr)

    def test_a_language_needs_a_name(self):
        done, _ = self.run_tool(spanish='[texts]\n"Yes" = "Sí"\n')
        self.assertIn('has no name = "..."', done.stderr)

    def test_a_menu_may_have_none(self):
        done, out = self.run_tool()
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertIn("std::array<BuiltInLanguage, 0>", out)


if __name__ == "__main__":
    unittest.main()
