# Offline Atom preview

Open the generated `JEPAfish-Atom.html` in a recent desktop browser.
No server, package manager or network connection is required. Type “e four” or
“knight to f three”, review the highlighted move and confirm. The on-screen
controls also let you select a piece and destination, inspect the board and
undo a turn.

The preview uses JavaScript for notation, text input and controls. A dedicated
WebAssembly worker searches 8,000 nodes per reply with a 4 MiB transposition
table. The module’s 8 MiB linear memory ceiling excludes browser memory.
The preview does not emulate microphone input, motion sensors or chip speed.

## Rebuild the HTML

From the repository root, use Python 3.9 or newer.

```sh
python preview/build.py
python preview/build.py --check
```

The builder reads the piece masks in `JEPAfishVoice/screen.hpp`, the evaluator
and predictor in `reference/`, and the files under `preview/`. It embeds these
assets and the license notices in the single HTML file.

With Node.js 20 or newer, run `node preview/test.mjs` to exercise typed input,
selection, confirmation, cancellation, search and undo. The test uses simple
control substitutes and the actual embedded engine. It does not test rendering.

## Rebuild the WebAssembly module

The precompiled module is included. To check its source with Zig 0.14.1, run

```sh
python preview/wasm/rebuild.py --check
```

Use `--zig /path/to/zig` if needed. Omit `--check` to replace the module after
editing its source, then rebuild and test the HTML. The script builds a WASI
reactor with SIMD and relinks with a 512 KiB stack. It uses a temporary
compiler cache so the selected runtime objects come from the same build.

## Credits

- JEPAfish engine, trained weights and artwork by Justin Diamond. See
  [the project license](../LICENSE).
- [chess.js 1.4.0](https://github.com/jhlywa/chess.js/tree/v1.4.0)
  supplies browser move validation and notation. See its [BSD license](assets/chess.js-LICENSE.txt).
- The WebAssembly engine uses [chess-library 0.9.12](https://github.com/Disservin/chess-library).
  Its [MIT license](../JEPAfishVoice/LICENSE-chess.txt) also appears in the vendored header.
- [Inter](https://github.com/rsms/inter) is distributed under the
  [SIL Open Font License](assets/site-nav-inter-LICENSE.txt).
