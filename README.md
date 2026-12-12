# Omakeybr

An offline typing tutor for Omarchy: a native C++/Qt Quick port of
[keybr.com](https://github.com/aradzie/keybr.com). It follows the Omarchy theme
and language live.

![Omakeybr practising the first six letters](share/screenshot.png)

The lesson begins with the six most frequent letters. A new letter unlocks once
every letter already in the lesson reaches the target speed (35 wpm by default).
Each lesson focuses on the weakest letter, using real words when enough of them
can be typed and keybr's phonetic pseudo-words when not. The lesson generator,
the forgiving text input and the per-letter statistics are ported from keybr.
Seeded output is tested against upstream's own code.

The typing test is keybr's: pick 15 seconds, 30 seconds, a minute or a number
of characters, and a text source (common words, pseudo-words, a book or
quotes). The first key starts the clock, and a report follows with speed,
accuracy, errors and the speed over time. Like upstream, it does not add to the
lessons' results.

To bring your history over from keybr.com, press "Download data" at the bottom
of its profile page, then "Import results" in Omakeybr's settings and pick the
`typing-data.json` it saved. Results already there are skipped.

## Shortcuts

| Keys | Action |
| --- | --- |
| Ctrl+1 to Ctrl+6 | Practice, typing test, profile, settings, help, layouts |
| Ctrl+, | Open the settings |
| Ctrl+R | Start this text over |
| Ctrl+N | Skip to a new text |
| Enter | Start the next typing test, after a report |
| Ctrl+Backspace | Delete the word |
| Ctrl+=, Ctrl+-, Ctrl+0 | Make everything bigger, smaller, or the default size |
| F1, Ctrl+? | Show or hide the shortcuts |
| Ctrl+Q | Quit |

## Build

```sh
bin/build
bin/test
cmake --install build --prefix ~/.local
```

## Data

`data/` holds keybr's language models, word lists and blacklists. It is copied
from upstream at the commit in `data/KEYBR_COMMIT` by
`scripts/import-keybr.py <keybr checkout>`. `scripts/make-fixtures <keybr checkout>`
regenerates `tests/fixtures/upstream.json` from upstream's TypeScript.

## License

GNU AGPL 3.0, as keybr.com. See `LICENSE` and `NOTICE`.
