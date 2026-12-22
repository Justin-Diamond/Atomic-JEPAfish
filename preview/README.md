# Atomic JEPAfish simulator

**[Play on GitHub Pages](https://justin-diamond.github.io/Atomic-JEPAfish/)** or open the generated HTML locally. Chess and typed commands work offline.

- **Board** · Tap a white piece and then a highlighted square. The larger buttons next to the display work in either view. Only legal moves appear. Promotion choices include the piece.
- **Notation** · Read the move in large type. Press the display to speak in a supported browser. Switch views using the tabs, the down arrow, or a spoken or typed “show board” or “notation mode” command.
- **Voice** · Press **Speak a move** and allow microphone access. Try “E four”, “knight to Foxtrot three”, “castle short”, “castle queenside” or “undo”. The browser may send audio to its speech service. If unavailable, type a phrase, standard notation or coordinates like `g1f3`.
- **One-button controls** · Use the left and right arrows to tilt and Enter to select a piece, destination and confirmation. Up goes back. Hold the display for 0.8 seconds to request undo or cancel a proposal.
- **Confirmation** · Only a tap or key press commits a move, undo or reset. A voice command cannot confirm.
- **Size** · Zoom out to display the 128 × 128 screen at 128 CSS pixels. Physical size varies by display.

The browser adds direct square selection, persistent view tabs and spoken view commands. The physical device has a single push button and tilt input. See [hardware controls](../START-HERE.md). Browser speech uses a different recognizer. This preview does not measure microphone quality, motion or chip speed.

The preview uses JavaScript for notation, text input and controls. A dedicated
WebAssembly worker searches 8,000 nodes per reply with a 4 MiB transposition
table. The module’s 8 MiB linear memory ceiling excludes browser memory.
The hosted version uses the same self-contained HTML as the local preview, published as `index.html` on the `gh-pages` branch.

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
