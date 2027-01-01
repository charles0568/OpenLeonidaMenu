import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

TOOL = Path(__file__).resolve().parents[2] / "tools" / "number_types.py"

START = """
using Size = decltype(sizeof 0);
using Number = __UINT64_TYPE__;
void write(char *text, Size size);
template <Size size> void write(char (&text)[size], Number number) { write(text, size + number); }
"""


@unittest.skipUnless(shutil.which("clang++"), "needs clang")
class NumberTypes(unittest.TestCase):
    def run_tool(self, code):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "one.cpp"
            path.write_text(START + code)
            command = [sys.executable, TOOL, path, "--", "-std=c++20", "-Os"]
            return subprocess.run(command, capture_output=True, text=True, check=False)

    def test_finds_a_call_that_takes_another_function(self):
        done = self.run_tool("void use(Number number) { char text[8]; write(text, number); }")
        self.assertEqual(done.returncode, 1)
        self.assertIn("one.cpp: ", done.stderr)
        self.assertIn("only on the console: ", done.stderr)
        self.assertIn("only in the tests: ", done.stderr)

    def test_the_same_function_with_another_type_is_fine(self):
        done = self.run_tool("void take(Number); void use(Number number) { take(number); }")
        self.assertEqual(done.returncode, 0, done.stderr)

    def test_a_file_has_to_compile(self):
        self.assertIn("does not compile", self.run_tool("nonsense").stderr)


if __name__ == "__main__":
    unittest.main()
