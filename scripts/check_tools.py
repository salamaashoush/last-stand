"""Reports which tools are missing, and what each one is for."""

import os
import re
import shutil
import subprocess
import sys

LLVM = 23  # formatting differs between major versions, so CI and contributors share one


def version(tool):
    if shutil.which(tool) is None:
        return None
    out = subprocess.run([tool, "--version"], capture_output=True, text=True).stdout
    found = re.search(r"(\d+)\.(\d+)", out)
    return (int(found[1]), int(found[2])) if found else (0, 0)


problems = 0
for tool, least, purpose in [
    ("cmake", (3, 30), "building"),
    ("ninja", (1, 10), "building"),
    ("clang-format", (LLVM, 0), "just format"),
    ("clang-tidy", (LLVM, 0), "just tidy"),
]:
    have = version(tool)
    pinned = least[0] == LLVM
    good = have is not None and (have[0] == LLVM if pinned else have >= least)
    want = str(LLVM) if pinned else ".".join(map(str, least)) + "+"
    state = "ok" if good else "MISSING" if have is None else "WRONG VERSION"
    print(f"{state:14}{tool} {want}, for {purpose}")
    problems += not good

emscripten = os.path.join(os.environ.get("EMSDK", ""), "upstream", "emscripten")
print(f"{'ok' if os.path.isdir(emscripten) else 'optional':14}emsdk, for just web (set EMSDK to its folder)")

if problems:
    print("\nmacOS:  brew install cmake ninja llvm")
    print(f"Others: pip install cmake ninja clang-format=={LLVM}.* clang-tidy=={LLVM}.*")
sys.exit(1 if problems else 0)
