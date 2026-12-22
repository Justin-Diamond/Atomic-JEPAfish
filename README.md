<img src="preview/assets/jepafish-320.webp" width="108" alt="JEPAfish holding a chess pawn" align="right">

# Atomic JEPAfish

**[Play the AtomS3R simulator in your browser →](https://justin-diamond.github.io/Atomic-JEPAfish/)**

Play chess on a physical board against a 24 mm computer. Say **“Knight to F three”**, check **Nf3 · g1 → f3** on the screen and tap to confirm. The Atom displays its reply. Move both pieces on your board.

**Hardware prototype · [AtomS3R AI Chatbot Kit V1B](https://shop.m5stack.com/products/atoms3r-ai-chatbot-kit-8mb-psram-v1b) · ESP32-S3 · offline**

[Setup and controls](START-HERE.md) · [Build the firmware](build/README.md) · [Try the browser preview](preview/README.md) · [Downloads](https://github.com/Justin-Diamond/Atomic-JEPAfish/releases)

![Preview of the large Nf3 confirmation and source and destination squares](screens/confirm.png)

The firmware compiles for the ESP32-S3. The board, microphone and physical controls still need hardware testing. The screenshots show the desktop preview. They do not measure readability at actual size.

## One small screen, three ways to play

| Input | Choose a move | Commit or cancel |
| --- | --- | --- |
| Voice | Tap the screen button, wait for **Speak** and say a legal move. Try “E four,” “castle short” or “castle long.” | Review the squares. Tap to confirm or hold to cancel. |
| Motion | Tilt left or right to choose a piece, tap, then tilt among its legal destinations. Tap to review. | Tap again to confirm or hold to cancel. |
| USB serial | At 115200 baud, send `e2e4` or `knight to f3`. | Send `confirm` or `cancel` separately. |

Hold for 0.8 seconds between turns to request an undo. Confirm the takeback with a tap. Tilt down for a board view. The 128 × 128 display fits a 13-pixel square, so large move text is the default.

The voice base is removable. Power off before detaching or reattaching it. On startup the firmware checks for the base and offers manual controls if it is absent. Voice recognition runs on the device, listens only on request and never confirms a move. An incorrect recognition can still name a legal move. Always check the preview.

<details>
<summary>See the optional board and piece selector</summary>

![Board preview](screens/board.png)

</details>

## What runs on the Atom

This standalone hardware port uses the JEPAfish v0.1.0 weights. A joint embedding predictive architecture (JEPA) trained the incremental neural evaluator. A four-ply feature forecast guides the initial score window for alpha-beta search. The evaluator combines the neural value with classical material and placement scores. Neither the browser nor a cloud service plays the device's moves.

| Resource | Allocation |
| --- | --- |
| Flash | 8 MiB. The app contains 802,852 bytes of trained evaluator and predictor weights. The separate English speech bundle occupies 2,468,362 bytes. |
| External RAM | 8 MiB. During search the transposition table occupies 4 MiB. The rest supports position data, lookup tables, display and other work. |
| Speech | The engine releases the table before starting MultiNet 5 Q8. The firmware frees speech resources and verifies a new 4 MiB table before searching. The board and move history survive. Cached positions do not. |
| Search | 750 ms target per reply on the device. The desktop preview uses 8,000 nodes. Playing strength and sustained memory usage on the Atom remain unmeasured. |

## Try it without hardware

Run `python preview/build.py` from this folder, then open `JEPAfish-Atom.html`. The engine runs locally. In the [hosted simulator](https://justin-diamond.github.io/Atomic-JEPAfish/), select a white piece and its destination or press **Speak a move** and say “knight to F three.” Review and press **Confirm** to play. Say “show board” or “notation mode” to switch views. Browser recognition differs from the offline Atom microphone. The simulator adds direct square selection and display commands for testing.

Run `python tests/run.py` with a C++17 compiler on your path. The tests exercise microphone buffering with generated samples, legality, confirmation, undo, castling, promotion, motion calibration and cache restoration. They compare 50 fixed-budget searches with saved desktop reference decisions. [Test details](tests/Voice-grammar.md)

## Install carefully

The full installation replaces the contents of the Atom's flash. The [installer](Install-Atom.ps1) checks the image, makes a verified backup and asks for confirmation before writing. Read the [setup guide](START-HERE.md) first. Keep device backups private.

## Credits

**JEPAfish by Justin Diamond.** This repository contains the hardware port, its own build and tests, and an offline preview. It can be built without checking out another JEPAfish project.

[Personal and research license](LICENSE) · [Third-party notices](notices/) · [Preview credits](preview/README.md#credits)

Noncommercial use requires credit. Commercial use requires a separate license. Third-party code and models retain their respective terms.
