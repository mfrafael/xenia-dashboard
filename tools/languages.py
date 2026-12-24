#!/usr/bin/env python3
# Dashboard looks - The app's texts: the list a translation starts from, and its check.
# Copyright (C) 2026 mfrafael
# SPDX-License-Identifier: GPL-3.0-or-later
"""The texts of the app, for its languages (docs/LANGUAGES.md).

    tools/languages.py new <language> <file>    an empty translation
    tools/languages.py update <file>            adds new texts, drops old ones
    tools/languages.py check                    every file of assets/languages
    tools/languages.py template                 writes docs/languages/template.json
"""

import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SHIPPED = ROOT / "assets" / "languages"
TEMPLATE = ROOT / "docs" / "languages" / "template.json"
CALL = re.compile(r"(?<![\w.])(?:i18n::)?(tr|trf|marked|say)\(")
LITERAL = re.compile(r'"((?:[^"\\]|\\.)*)"')
COMMENT = re.compile(r'//[^\n]*|("(?:[^"\\]|\\.)*")')
PAGE_ONLY = "key_page.cpp"  # the one file whose say() is tr()
BLANK = re.compile(r"\{\d\}")


def unescape(text):
    """A C++ literal's own characters (the escapes the sources use)."""

    def one(match):
        code = match.group(1)
        if code[0] == "x":
            return bytes([int(code[1:], 16)]).decode("latin-1")
        return {"n": "\n", "t": "\t"}.get(code, code)

    raw = re.sub(r"\\(x[0-9a-fA-F]{2}|.)", one, text.encode("utf-8").decode("latin-1"))
    return raw.encode("latin-1").decode("utf-8")


def first_argument(source, at):
    """From just inside a call's bracket to its first comma or its end."""
    depth = 0
    start = at
    while at < len(source):
        char = source[at]
        if char == '"':
            at = LITERAL.match(source, at).end()
            continue
        if char in "([{":
            depth += 1
        elif char in ")]}":
            if depth == 0:
                break
            depth -= 1
        elif char == "," and depth == 0:
            break
        at += 1
    return source[start:at]


def texts():
    """Every text the sources mark as shown, in the order of the files."""
    found = {}
    for path in sorted((ROOT / "src").rglob("*.[ch]pp")):
        if "third_party" in path.parts or path.name.startswith("i18n.h"):
            continue
        source = COMMENT.sub(lambda m: m.group(1) or "", path.read_text(encoding="utf-8"))
        for call in CALL.finditer(source):
            if call.group(1) == "say" and path.name != PAGE_ONLY:
                continue
            argument = first_argument(source, call.end())
            # Neighbouring literals are one; others are the sides of a "?".
            for run in re.finditer(r'"(?:[^"\\]|\\.)*"(?:\s*"(?:[^"\\]|\\.)*")*', argument):
                before = argument[: run.start()].rstrip()
                if before.endswith(("==", "!=")):
                    continue
                text = "".join(unescape(part) for part in LITERAL.findall(run.group(0)))
                if re.search(r"[A-Za-z]", text) or BLANK.search(text):
                    found.setdefault(text, None)
    found.pop("en", None)  # the language's own code, filled in by the app
    return list(found)


def write(path, language, words):
    path.parent.mkdir(parents=True, exist_ok=True)
    text = json.dumps({"language": language, "words": words}, ensure_ascii=False, indent=1)
    path.write_text(text + "\n", encoding="utf-8")


def read(path):
    data = json.loads(path.read_text(encoding="utf-8-sig"))
    return data["language"], data["words"]


def check():
    known = texts()
    bad = 0
    if list(read(TEMPLATE)[1]) != known:
        print(f"{TEMPLATE.relative_to(ROOT)} is old: tools/languages.py template")
        bad += 1
    for path in sorted(SHIPPED.glob("*.json")):
        _, words = read(path)
        problems = [f"not translated: {text!r}" for text in known if not words.get(text)]
        problems += [f"not in the app: {text!r}" for text in words if text not in known]
        problems += [
            f"blanks differ: {text!r}"
            for text, said in words.items()
            if said and set(BLANK.findall(text)) != set(BLANK.findall(said))
        ]
        for problem in problems:
            print(f"{path.name}: {problem}")
        print(f"{path.name}: {len(known)} texts, {len(problems)} problems")
        bad += len(problems)
    return 1 if bad else 0


def main(arguments):
    if arguments[:1] == ["new"] and len(arguments) == 3:
        path = Path(arguments[2])
        if path.exists():
            sys.exit(f"{path} is already there")
        write(path, arguments[1], dict.fromkeys(texts(), ""))
        return 0
    if arguments[:1] == ["update"] and len(arguments) == 2:
        path = Path(arguments[1])
        language, words = read(path)
        write(path, language, {text: words.get(text, "") for text in texts()})
        return 0
    if arguments == ["template"]:
        write(TEMPLATE, "", dict.fromkeys(texts(), ""))
        return 0
    if arguments == ["check"]:
        return check()
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
