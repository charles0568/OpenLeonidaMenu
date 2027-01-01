#!/usr/bin/env python3
"""Find calls that mean another function on the console than in the tests.

On the console, uint64_t and size_t are the same type. On a Mac, where the tests run, they are two types of
the same size. When a function has overloads or templates for both, a call can take one of them in the tests
and another one on the console, without any warning.

This compiles each file twice, once with the number types of the console and once with those of the Mac, and
compares what each function calls. What the compiler works out while it builds is not compared.

Usage: number_types.py [--compiler clang++] a.cpp b.cpp ... -- <flags of the compiler>
"""

import argparse
import os
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

CONSOLE = "x86_64-unknown-none-elf"
# As on the console, but uint64_t is unsigned long long as on a Mac.
LIKE_MAC = "x86_64-unknown-openbsd"
READABLE = ["-O0", "-Xclang", "-disable-llvm-passes", "-w", "-S", "-emit-llvm", "-o", "-"]

NAME = r'@("[^"]+"|[\w$.]+)\('
FUNCTION = re.compile(rf"define\b.*?{NAME}")
CALL = re.compile(rf"\b(?:call|invoke)\b.*?{NAME}")


def one_name(name):
    """The name of a function as if long long, y and x in it, were the same type as long, m and l."""
    return name.strip('"').translate(str.maketrans("yx", "ml"))


def calls_in(code):
    """Each function in the text form of LLVM, and what it calls. All by one_name(), with the real name."""
    calls = {}
    now = None
    for line in code.splitlines():
        if start := FUNCTION.match(line):
            _, now = calls.setdefault(one_name(start[1]), (start[1].strip('"'), {}))
        elif line == "}":
            now = None
        elif now is not None and (call := CALL.search(line)) and not call[1].startswith("llvm."):
            now[one_name(call[1])] = call[1].strip('"')
    return calls


def differences(console, mac):
    """What each function calls in only one of them. One that is only in one of them is called by another."""
    for function in sorted(console.keys() & mac.keys()):
        (name, ours), (_, theirs) = console[function], mac[function]
        if ours.keys() != theirs.keys():
            yield (
                name,
                sorted(called for key, called in ours.items() if key not in theirs),
                sorted(called for key, called in theirs.items() if key not in ours),
            )


def compile_for(target, compiler, path, flags):
    command = [compiler, *flags, f"--target={target}", *READABLE, str(path)]
    done = subprocess.run(command, capture_output=True, text=True, check=False)
    if done.returncode != 0:
        raise RuntimeError(f"{path} does not compile for {target}:\n{done.stderr}")
    return calls_in(done.stdout)


def readable(names):
    tool = shutil.which("llvm-cxxfilt") or shutil.which("c++filt")
    if not names or not tool:
        return names
    done = subprocess.run([tool], input="\n".join(names), capture_output=True, text=True, check=True)
    return done.stdout.splitlines()


def check(path, compiler, flags):
    found = differences(*(compile_for(target, compiler, path, flags) for target in (CONSOLE, LIKE_MAC)))
    lines = []
    for function, console, mac in found:
        lines.append(f"{path}: {readable([function])[0]}")
        lines += [f"    only on the console: {name}" for name in readable(console)]
        lines += [f"    only in the tests:   {name}" for name in readable(mac)]
    return lines


def main():
    arguments = sys.argv[1:]
    end = arguments.index("--") if "--" in arguments else len(arguments)
    ap = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    ap.add_argument("--compiler", default="clang++")
    ap.add_argument("files", nargs="+", type=Path)
    args = ap.parse_args(arguments[:end])
    flags = arguments[end + 1 :]

    try:
        with ThreadPoolExecutor(os.cpu_count()) as pool:
            results = list(pool.map(lambda path: check(path, args.compiler, flags), args.files))
    except RuntimeError as problem:
        sys.exit(str(problem))
    lines = [line for result in results for line in result]
    if lines:
        print("\n".join(lines), file=sys.stderr)
        sys.exit("a call takes another function on the console: give one of the numbers a type of its own")


if __name__ == "__main__":
    main()
