"""Writes the C++ tables from zh_tw.json and zh_cn.json. Run it after changing one of them:

python3 menu/lang/make_tables.py
"""

import json
import re
import sys
from pathlib import Path

FOLDER = Path(__file__).parent
TABLES = {"zh_tw": "traditionalChinese", "zh_cn": "simplifiedChinese"}
MOST_BYTES = 199  # what the menu has room for in an explanation
MOST_PARTS = 3


def hash_of(text: str) -> int:
    value = 0xCBF29CE484222325
    for byte in text.encode():
        value = ((value ^ byte) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return value


def quoted(text: str) -> str:
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'


def check(source: str, text: str) -> None:
    problems = []
    if len(text.encode()) > MOST_BYTES:
        problems.append("too long")
    if source.count("{}") != text.count("{}") or source.count("{}") > MOST_PARTS:
        problems.append("other parts {}")
    if text.count("#") > source.count("#"):
        problems.append("more numbers #")
    if re.findall(r"~\w+~", source) != re.findall(r"~\w+~", text):
        problems.append("other codes ~")
    if problems:
        sys.exit(f"{source!r}: {', '.join(problems)}")


def write_table(name: str, variable: str) -> None:
    texts = json.loads((FOLDER / f"{name}.json").read_text(encoding="utf-8"))
    for source, text in texts.items():
        check(source, text)
    whole = sorted((hash_of(source), source, text) for source, text in texts.items() if "{}" not in source)
    if len({key for key, _, _ in whole}) != len(whole):
        sys.exit("two texts have the same hash")
    patterns = [(source, text) for source, text in texts.items() if "{}" in source]
    lines = [
        "/* Made by make_tables.py. Change the .json file instead. */",
        "",
        '#include "lang/tables.hpp"',
        "",
        "/* clang-format off */",
        "",
        "namespace {",
        "",
        "constexpr uint64_t keys[] = {",
    ]
    lines += [f"    0x{key:016X}," for key, _, _ in whole]
    lines += ["};", "", "constexpr uint32_t places[] = {"]
    place = 0
    for _, _, text in whole:
        lines.append(f"    {place},")
        place += len(text.encode()) + 1
    lines += ["};", "", "constexpr char letters[] ="]
    lines += [f'    {quoted(text)} "\\0"' for _, _, text in whole]
    lines[-1] += ";"
    lines += ["", "constexpr ol::TranslatedPattern patterns[] = {"]
    lines += [f"    {{.from = {quoted(source)}, .to = {quoted(text)}}}," for source, text in patterns]
    lines += [
        "};",
        "",
        "} // namespace",
        "",
        f"constexpr ol::Translation {variable} = {{"
        ".keys = keys, .places = places, .letters = letters, .patterns = patterns};",
        "",
    ]
    (FOLDER / f"{name}.cpp").write_text("\n".join(lines), encoding="utf-8")
    print(f"{name}: {len(whole)} texts, {len(patterns)} patterns, {place} bytes")


for table, made in TABLES.items():
    write_table(table, made)
