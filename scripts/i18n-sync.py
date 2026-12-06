#!/usr/bin/env python3
"""Rewrites src/i18n/en.json from the strings the sources translate, and
prints the strings each other catalog still lacks.

A counted string (qsTr(text, "", n)) gets English "one" and "other" forms;
"one" replaces %Ln with 1. Catalogs keep only keys en.json has.
"""
import json
import re
import sys
from pathlib import Path

SRC = Path(__file__).resolve().parent.parent / "src"
CALL = re.compile(r"""\b(?:qsTr|tr)\(\s*((?:"(?:[^"\\]|\\.)*"\s*)+|'(?:[^'\\]|\\.)*')(\s*,[^)]*)?\)""")


def literal(text: str) -> str:
    if text.startswith("'"):
        return json.loads('"' + text[1:-1].replace('"', '\\"').replace("\\'", "'") + '"')
    return "".join(json.loads(part) for part in re.findall(r'"(?:[^"\\]|\\.)*"', text))


def main() -> None:
    found: dict[str, bool] = {}
    for path in sorted(SRC.glob("*")):
        if path.suffix not in (".qml", ".cpp", ".h", ".js"):
            continue
        code = re.sub(r"/\*.*?\*/", "", path.read_text(), flags=re.S)
        code = re.sub(r"(^|\s)//[^\n]*", r"\1", code)
        for m in CALL.finditer(code):
            counted = bool(m.group(2)) and m.group(2).count(",") >= 2
            found[literal(m.group(1))] = counted or found.get(literal(m.group(1)), False)
    english = {}
    for key in sorted(found):
        if found[key]:
            english[key] = {"one": key.replace("%Ln", "%Ln").replace("%n", "%n"), "other": key}
        else:
            english[key] = key
    old = json.loads((SRC / "i18n/en.json").read_text())
    for key, value in english.items():
        if isinstance(value, dict) and isinstance(old.get(key), dict):
            english[key] = old[key]
    (SRC / "i18n/en.json").write_text(json.dumps(english, ensure_ascii=False, indent=2) + "\n")
    for catalog in sorted((SRC / "i18n").glob("*.json")):
        if catalog.name == "en.json":
            continue
        data = json.loads(catalog.read_text())
        kept = {k: v for k, v in data.items() if k in english}
        catalog.write_text(json.dumps(dict(sorted(kept.items())), ensure_ascii=False, indent=2) + "\n")
        missing = [k for k in english if k not in kept]
        if missing and "-q" not in sys.argv:
            print(f"{catalog.stem}: {len(missing)} missing")
            for k in missing:
                print("   ", json.dumps(k, ensure_ascii=False))


if __name__ == "__main__":
    main()
