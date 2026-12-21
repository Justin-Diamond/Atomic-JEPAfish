# Offline chess commands

`pocket_voice.hpp` maps a recognizer's text or command ID to a **proposal**.
The caller owns the board, the microphone and confirmation. Neither speech nor
this library can play a move or undo a turn by itself.

1. Build `pocket_voice::Grammar g` with `g.build(fen, legal, count, canUndo)`.
   Pass the current, trusted list of standard-chess UCI moves in `char[][6]`.
   Rebuild on every position change. Save `g.revision()` before listening.
2. Export phrases using `g.command(id, phrase, sizeof phrase)` for IDs
   1 through `g.count()`. Use an 80-byte phrase buffer. The optional fourth
   argument `Style::Radio` uses “echo four” and `Style::Coordinates` uses
   “e two to e four”. For English MultiNet 5 Q8, include `mn5_phonemes.hpp`.
   Convert each phrase to a 64-byte label buffer with
   `pocket_voice::phonemes(phrase, labels, sizeof labels)`.
3. Use `g.proposeId(id, revision)` with the recognized **command ID**, or
   `g.propose(text, revision)` with a transcript. Only `Status::Proposed`
   allows `g.peek(uci, sizeof uci)` to return a choice in a six-byte buffer.
   Ambiguous, invalid and stale inputs clear the pending choice.
4. Show that choice. Call `g.confirm(uci, sizeof uci)` only on a separate
   physical or UI confirmation. Recheck legality before applying the returned
   UCI move or `undo` action. A successful confirmation invalidates the grammar.
   Use `g.cancel()` to drop a proposal. Never register “confirm” as a command.

The text resolver accepts “e four” for a pawn push, “knight to f three”,
“rook one to a two”, “d takes e five”, “e eight promote to knight”, and
“castle short” or “castle queen side”. Bare “castle” needs a unique legal
wing. Speech devices only recognize the phrases actually registered. For an
ambiguous result ask for the source square, promotion or side of castling.

The fixed pronunciation table uses the [Espressif label alphabet](https://github.com/espressif/arduino-esp32/blob/3.3.6/libraries/ESP_SR/tools/gen_sr_commands.py)
and [CMUdict](https://github.com/cmusphinx/cmudict) pronunciations.
Keep `LICENSE-cmudict.txt` with source and binary distributions.

From the extracted root, use a C++17 compiler to run the standalone tests with

```sh
c++ -std=c++17 -IJEPAfishVoice tests/grammar_test.cpp -o grammar_test
./grammar_test
```

Add `-DPOCKET_VOICE_WITH_ENGINE JEPAfishVoice/jepafish.cpp` to also check
generated phrases against the real legal lists across twelve simulated
games. These tests cover encoding and resolution. Microphone accuracy and
device performance require separate hardware tests.

Run all three host checks with the engine from the archive root.

```sh
c++ -std=c++17 -O2 -IJEPAfishVoice -DPOCKET_VOICE_WITH_ENGINE tests/grammar_test.cpp JEPAfishVoice/jepafish.cpp -o grammar_full
./grammar_full
c++ -std=c++17 -O2 -IJEPAfishVoice tests/controller_test.cpp JEPAfishVoice/jepafish.cpp -o controller_test
./controller_test
c++ -std=c++17 -O2 -IJEPAfishVoice tests/hash.cpp JEPAfishVoice/jepafish.cpp -o cache_test
./cache_test
```
