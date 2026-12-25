"""Checks the rules in AGENTS.md that no compiler or linter does.

check_rules.py             every tracked file
check_rules.py --commit F  the commit message in file F
"""

import re
import subprocess
import sys

EMOJI = re.compile("[\U0001f000-\U0001faff\u2600-\u27bf\ufe0f]")
TYPES = "feat|fix|perf|refactor|test|docs|style|build|ci|chore|revert"
SIGNATURE = re.compile(r"^co-authored-by:.*(claude|copilot|gpt|gemini|cursor|codex)|generated (with|by) ", re.I | re.M)

CODE = re.compile(r"\.(cpp|hpp|txt|json|yml|html)$|^justfile$")
CODE_RULES = [
    (re.compile(r"\bNOLINT|-Wno-|diagnostic ignored|maybe_unused|__attribute__\(\(unused"), "silences a tool; fix what it reports"),
    (re.compile(r"\b(TODO|FIXME|HACK|XXX)\b"), "unfinished work belongs in an issue"),
]
# Files that others wrote, and this one, which has to spell the patterns out.
SKIP = ("assets/", "cmake/CPM.cmake", "scripts/check_rules.py")


def check_files():
    names = subprocess.run(["git", "ls-files", "-z", "-co", "--exclude-standard"], capture_output=True, check=True).stdout
    problems = []
    for name in filter(None, names.decode().split("\0")):
        if name.startswith(SKIP):
            continue
        try:
            with open(name, encoding="utf-8") as f:
                lines = f.read().splitlines()
        except (UnicodeDecodeError, FileNotFoundError):
            continue  # an image, or a deletion that is not staged yet
        rules = [(EMOJI, "no emoji")] + (CODE_RULES if CODE.search(name) else [])
        for number, line in enumerate(lines, 1):
            problems += [f"{name}:{number}: {why}" for pattern, why in rules if pattern.search(line)]
    return problems


def check_commit(path):
    with open(path, encoding="utf-8") as f:
        lines = [line.rstrip("\n") for line in f if not line.startswith("#")]
    subject, text = (lines or [""])[0], "\n".join(lines)
    if subject.startswith(("Merge ", "fixup! ", "squash! ")):
        return []
    problems = []
    if not re.match(rf"({TYPES})(\([\w-]+\))?!?: \S", subject):
        problems.append(f"the subject must start with one of {TYPES.replace('|', ', ')}, then a colon")
    if len(subject) > 72:
        problems.append(f"the subject is {len(subject)} characters; 72 is the most")
    if len(lines) > 1 and lines[1]:
        problems.append("leave a blank line after the subject")
    if EMOJI.search(text):
        problems.append("no emoji")
    if SIGNATURE.search(text):
        problems.append("no tool signatures or AI co-authors")
    return problems


found = check_commit(sys.argv[2]) if sys.argv[1:2] == ["--commit"] else check_files()
print("\n".join(found) or "rules: ok")
sys.exit(1 if found else 0)
