import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[2] / "tools"
sys.path.insert(0, str(TOOLS))

from gen_version import process_name  # noqa: E402


def generate(*more):
    """The exit code and the header."""
    with tempfile.TemporaryDirectory() as folder:
        version = Path(folder) / "VERSION"
        version.write_text("1.2.3\n")
        out = Path(folder) / "ol_version.hpp"
        files = ["--base", version, "--menu", version, "--out", out]
        command = [sys.executable, TOOLS / "gen_version.py", *files, "--name", "A", "--id", "a"]
        result = subprocess.run([*command, *more], capture_output=True, check=False)
        return result.returncode, out.read_text() if out.exists() else ""


class ProcessName(unittest.TestCase):
    def test_fits_exactly(self):
        self.assertEqual(process_name("OpenLeonida"), "OpenLeonidaMenu.elf")
        self.assertEqual(len(process_name("OpenLeonida")), 19)

    def test_leaves_out_what_is_not_plain(self):
        self.assertEqual(process_name("Süd Küste 2.0"), "SdKste20Menu.elf")

    def test_says_menu_once(self):
        self.assertEqual(process_name("Night Menu"), "NightMenu.elf")

    def test_cuts_long_names(self):
        self.assertEqual(process_name("The Longest Name"), "TheLongestNMenu.elf")


class UpdateUrl(unittest.TestCase):
    def test_has_the_address(self):
        address = "https://raw.githubusercontent.com/a/b/main/My%20menu/menu/VERSION"
        self.assertIn(f'updateUrl[] = "{address}";', generate("--update-url", address)[1])

    def test_may_have_none(self):
        self.assertIn('updateUrl[] = "";', generate()[1])
        self.assertIn('updateUrl[] = "";', generate("--update-url", "")[1])

    def test_refuses_what_is_no_address(self):
        for address in ("http://a/b", 'https://a/"; int x', "https://a/b c", "file:///a"):
            self.assertNotEqual(generate("--update-url", address)[0], 0)


if __name__ == "__main__":
    unittest.main()
