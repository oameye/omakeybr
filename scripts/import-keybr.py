#!/usr/bin/env python3
"""Copy and convert keybr.com's data into data/, which the app compiles in.

Usage: scripts/import-keybr.py <keybr.com checkout>

The output is committed, so building the app never needs a keybr checkout.
Rerun it after moving data/KEYBR_COMMIT to a newer upstream commit.
"""

import json
import re
import shutil
import subprocess
import tempfile
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / "data"


def strip_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def js_numbers_to_json(text: str) -> object:
    """Parse a JS array literal of hex and decimal numbers."""
    text = strip_comments(text)
    text = re.sub(r"0x[0-9a-fA-F]+", lambda m: str(int(m.group(), 16)), text)
    text = re.sub(r",\s*([\]}])", r"\1", text)
    return json.loads(text)


def iife_argument(source: str, name: str) -> str:
    """The array literal passed to `const <name> = ((data) => {...})([ ... ]);`."""
    start = source.index(f"const {name} = ")
    open_at = source.index("})([", start) + 3
    depth = 0
    for i in range(open_at, len(source)):
        c = source[i]
        if c == "[":
            depth += 1
        elif c == "]":
            depth -= 1
            if depth == 0:
                return source[open_at : i + 1]
    raise ValueError(name)


def import_unicode(src: Path) -> None:
    source = (src / "packages/keybr-unicode/lib/normalize.ts").read_text()
    expand = js_numbers_to_json(iife_argument(source, "expandMap"))
    replace = js_numbers_to_json(iife_argument(source, "replaceMap"))
    out = {
        "expand": {str(c): to for to, froms in expand for c in froms},
        "replace": {str(c): to for to, froms in replace for c in froms},
    }
    (DATA / "unicode.json").write_text(json.dumps(out, separators=(",", ":")))


def import_keyboard(src: Path) -> None:
    """Languages, layouts and geometries from keybr-keyboard, evaluated by node.

    The upstream tables are TypeScript with computed zone mods, so bundling the
    real modules and dumping their result is more faithful than parsing them.
    """
    pkgs = src / "packages"
    scripts = ROOT / "scripts"
    with tempfile.TemporaryDirectory() as tmp:
        bundle = Path(tmp) / "export-keyboard.mjs"
        subprocess.run(
            [
                "npx", "--yes", "esbuild@0.25", str(scripts / "export-keyboard.ts"),
                "--bundle", "--platform=node", "--format=esm", "--log-level=warning",
                f"--alias:@keybr/keyboard={pkgs / 'keybr-keyboard'}",
                f"--alias:@keybr/lang={pkgs / 'keybr-lang/lib/index.ts'}",
                f"--alias:@keybr/unicode={pkgs / 'keybr-unicode/lib/index.ts'}",
                f"--alias:@keybr/settings={scripts / 'fixtures/settings-stub.ts'}",
                f"--outfile={bundle}",
            ],
            check=True,
        )
        subprocess.run(["node", str(bundle), str(DATA / "keyboard.json")], check=True)
    # keybr-unicode's diacritics table is not exported, so it is read from the
    # source: [combining code point, base letters, combined letters].
    text = (pkgs / "keybr-unicode/lib/diacritics.ts").read_text()
    table = [
        [int(cp, 16), bases, combined]
        for cp, bases, combined in re.findall(r'(0x03[0-9a-f]{2}),\s*(?://)?\s*"([^"]*)",\s*"([^"]*)"', text)
    ]
    path = DATA / "keyboard.json"
    data = json.loads(path.read_text())
    data["diacritics"] = table
    path.write_text(json.dumps(data, ensure_ascii=False, separators=(",", ":")))


def copy_glob(src_dir: Path, pattern: str, dest: Path) -> list[str]:
    dest.mkdir(parents=True, exist_ok=True)
    names = []
    for path in sorted(src_dir.glob(pattern)):
        shutil.copyfile(path, dest / path.name)
        names.append(path.name)
    return names


def compact_json(dest: Path) -> None:
    for path in dest.glob("*.json"):
        path.write_text(json.dumps(json.loads(path.read_text()), ensure_ascii=False, separators=(",", ":")))


def write_qrc(files: list[str]) -> None:
    lines = ["<RCC>", '    <qresource prefix="/data">']
    lines += [f'        <file alias="{f}">{f}</file>' for f in files]
    lines += ["    </qresource>", "</RCC>", ""]
    (DATA / "data.qrc").write_text("\n".join(lines))


def import_books(src: Path) -> list[str]:
    """Each book's chapters as [title, [paragraphs]], as keybr-content-books keeps them."""
    return ["books/" + n for n in copy_glob(src / "packages/keybr-content-books/lib/data", "*.json", DATA / "books")]


def import_quotes(src: Path) -> list[str]:
    shutil.copyfile(src / "packages/keybr-content-quotes/lib/data/quotes.json", DATA / "quotes.json")
    return ["quotes.json"]


GRAMMAR_PREFIX = "export default "
GRAMMAR_SUFFIX = " as Rules;"


def import_code(src: Path) -> list[str]:
    """The rules of every keybr-code grammar file, which upstream generates from its .g files."""
    rules = {}
    for path in sorted((src / "packages/keybr-code/lib/syntax").glob("*.ts")):
        if path.name == "grammars.ts":
            continue
        text = path.read_text()
        body = text[text.index(GRAMMAR_PREFIX) + len(GRAMMAR_PREFIX) : text.rindex(GRAMMAR_SUFFIX)]
        rules[path.stem] = json.loads(body)
    (DATA / "code").mkdir()
    (DATA / "code/grammars.json").write_text(json.dumps(rules, ensure_ascii=False, separators=(",", ":")))
    return ["code/grammars.json"]


def main() -> None:
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    src = Path(sys.argv[1]).resolve()
    pkgs = src / "packages"
    # sounds/ and fonts/ with their qrc files belong to scripts/import-sounds and import-fonts.
    DATA.mkdir(exist_ok=True)
    for old in DATA.iterdir():
        if old.name in ("sounds", "sounds.qrc", "fonts", "fonts.qrc"):
            continue
        shutil.rmtree(old) if old.is_dir() else old.unlink()

    files: list[str] = []
    files += ["models/" + n for n in copy_glob(pkgs / "keybr-phonetic-model/assets", "model-*.data", DATA / "models")]
    files += ["words/" + n for n in copy_glob(pkgs / "keybr-content-words/lib/data", "words-*.json", DATA / "words")]
    compact_json(DATA / "words")
    files += [
        "blacklist/" + n
        for n in copy_glob(pkgs / "keybr-phonetic-model/lib/blacklist", "blacklist-*.json", DATA / "blacklist")
    ]
    compact_json(DATA / "blacklist")
    import_unicode(src)
    files.append("unicode.json")
    (DATA / "books").mkdir(exist_ok=True)
    files += import_books(src)
    compact_json(DATA / "books")
    files += import_quotes(src)
    compact_json(DATA)
    files += import_code(src)
    import_keyboard(src)
    files.append("keyboard.json")

    commit = subprocess.run(["git", "-C", str(src), "rev-parse", "HEAD"], capture_output=True, text=True).stdout.strip()
    (DATA / "KEYBR_COMMIT").write_text(commit + "\n")
    write_qrc(files)
    print(f"imported {len(files)} files from keybr.com {commit}")


if __name__ == "__main__":
    main()
