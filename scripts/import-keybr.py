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


def main() -> None:
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    src = Path(sys.argv[1]).resolve()
    pkgs = src / "packages"
    # data/sounds and data/sounds.qrc belong to scripts/import-sounds, so only
    # what this script writes is cleared.
    for owned in ("models", "words", "blacklist"):
        shutil.rmtree(DATA / owned, ignore_errors=True)
    DATA.mkdir(exist_ok=True)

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
    import_keyboard(src)
    files.append("keyboard.json")

    commit = subprocess.run(["git", "-C", str(src), "rev-parse", "HEAD"], capture_output=True, text=True).stdout.strip()
    (DATA / "KEYBR_COMMIT").write_text(commit + "\n")
    write_qrc(files)
    print(f"imported {len(files)} files from keybr.com {commit}")


if __name__ == "__main__":
    main()
