import os
import re
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
TOOL = ROOT / os.environ.get("GEN_THEMES", "build/tools/gen_themes")
NAME = re.search(r"^DEFAULT_THEME *:= *(.+)$", (ROOT / "menu" / "config.mk").read_text(), re.M)[1]
DEFAULT = ROOT / "menu" / "themes" / NAME


@unittest.skipUnless(TOOL.exists(), "make test-base builds the tool")
class GenThemes(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.add("Whole", (DEFAULT / "theme.toml").read_text(), (DEFAULT / "header.png").read_bytes())

    def add(self, name, text, picture=None):
        theme = self.root / "themes" / name
        theme.mkdir(parents=True)
        (theme / "theme.toml").write_text(text)
        if picture:
            (theme / "header.png").write_bytes(picture)

    def run_tool(self, default="Whole"):
        out = [self.root / name for name in ("themes.cpp", "headers", "default_theme.hpp")]
        arguments = [TOOL, self.root / "themes", default, *out]
        return subprocess.run(arguments, capture_output=True, text=True)

    def test_puts_the_default_theme_first_and_the_others_by_name(self):
        self.add("Beach", '[menu]\nbackground = "#123456"\n')
        self.add("alley", "[menu]\ncorner_radius = 7\n")
        self.assertEqual(self.run_tool().returncode, 0)
        source = (self.root / "themes.cpp").read_text()
        places = [source.index(f'.name = "{name}"') for name in ("Whole", "alley", "Beach")]
        self.assertEqual(places, sorted(places))
        self.assertIn("0x123456", source)
        text = (self.root / "default_theme.hpp").read_text().replace(')theme"\n    R"theme(', "")
        self.assertIn((DEFAULT / "theme.toml").read_text(), text)
        self.assertEqual([path.name for path in (self.root / "headers").iterdir()], ["Whole.ppm"])

    def test_tells_the_line_that_is_wrong(self):
        self.add("Beach", "[menu]\nbackground = red\n")
        result = self.run_tool()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Beach/theme.toml, line 2:", result.stderr)

    def test_needs_everything_from_the_default_theme(self):
        self.add("Beach", '[menu]\nbackground = "#123456"\n')
        self.assertIn("there is no opacity in [menu]", self.run_tool("Beach").stderr)
        self.assertIn("DEFAULT_THEME", self.run_tool("Gone").stderr)


if __name__ == "__main__":
    unittest.main()
