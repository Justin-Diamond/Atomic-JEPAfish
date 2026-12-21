# JEPAfish Voice for the AtomS3R AI Chatbot Kit V1B

JEPAfish by Justin Diamond · Personal and research build · 21 December 2026

This build targets the **M5Stack AtomS3R AI Chatbot Kit V1B (K147-V1B)** with its Atomic Voice Base, 8 MB of flash and 8 MB of octal PSRAM. The firmware compiled for the ESP32-S3 and passed host checks. **It has not been run on a physical kit.** Speech accuracy, microphone sensitivity, button behavior, heat, sustained memory use, move time and strength need testing on the device.

## Try it first

Open **JEPAfish-Atom.html** in a recent desktop browser. If you downloaded the source, first run `python preview/build.py`. The preview runs the trained engine offline at 8,000 nodes per move, with a 4 MiB cache and an 8 MiB WebAssembly memory ceiling. Your browser uses additional memory. Type a phrase to test a proposal, cancel it or confirm it. The preview accepts text in place of microphone audio and cannot reproduce the chip’s speed. It uses JavaScript for the controls and chess notation.

## Install on the kit

If your folder contains only source files, follow the [Windows build guide](build/README.md) and run `python build/package.py`. Extract the kit ZIP from `dist`. It places the verified image, verification file and installer together.

The complete image replaces all existing firmware and data on the kit. It includes the bootloader, partition table, JEPAfish, speech application and English model. Only use it on your own unprotected V1B device. Keep a verified backup private. Flash contents may include network credentials.

1. With the kit powered off, attach its Atomic Voice Base. Plug the controller into USB using a data cable. Close any serial monitor. In Windows Device Manager, identify the COM port that appears when you connect this device. Disconnect other ESP32 boards.
2. Extract this ZIP. In the extracted folder, open PowerShell. You need [Espressif esptool 5](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/installation.html). If needed, install it with `py -m pip install "esptool>=5,<6"`. If esptool.exe is outside your PATH, use the script's `-EsptoolPath` option.
3. Replace COM7 with the kit's actual port, then run `./Install-Atom.ps1 -Port COM7`. The installer verifies the image, checks the chip and flash size, creates a full backup under `%LOCALAPPDATA%\JEPAfish\AtomBackups` and checks it by reading the device. Use `-BackupOnly` to stop after the backup.
4. Check the backup path and port before entering the install phrase. The script writes the entire 8 MiB image starting at address zero, then verifies the flash. If power or USB is interrupted, use the manufacturer's download mode and restore your backup. Do not override secure boot or flash-encryption protections.
5. Reset the device. A working voice configuration should offer **Tap to speak**. If it starts in manual mode, check that the base was attached before startup and that the merged firmware includes the speech partition. Arduino's default upload alone omits that partition.

For a manual installation with esptool 5, substitute your port and a new private backup filename for the following commands. Stop on any error. Check the backup before writing.

```
esptool --chip esp32s3 --port COM7 --after no-reset flash-id
esptool --chip esp32s3 --port COM7 --after no-reset read-flash 0x0 0x800000 my-private-backup.bin
esptool --chip esp32s3 --port COM7 --after no-reset verify-flash 0x0 my-private-backup.bin
esptool --chip esp32s3 --port COM7 --after no-reset write-flash 0x0 JEPAfishVoice-8MiB.bin
esptool --chip esp32s3 --port COM7 --after no-reset verify-flash 0x0 JEPAfishVoice-8MiB.bin
```

The [no-reset option](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/advanced-options.html) keeps the chip in its bootloader between checks, so the application cannot alter stored data before verification. After verification or cancellation, reset the board or disconnect and reconnect USB.

To restore the same device, use the final two commands with your own verified original backup in place of the JEPAfish image. [Device and pinout](https://docs.m5stack.com/en/core/AtomS3R-AI_Chatbot) · [Download mode](https://docs.m5stack.com/en/core/AtomS3R) · [Read and write flash](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/basic-commands.html) · [Verify flash](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/advanced-commands.html)

## Play on a real chessboard

You play White. Start with a normal board and move both sides' pieces yourself. The kit tracks the position internally. It has no sensors on your chessboard.

1. Press the screen button once. Wait for **Speak** after the microphone warms up. Say one command clearly. A second press cancels listening. The device processes one short utterance locally, with no network connection, audio file or background wake word.
2. Check the large notation and the start and end squares. The speech model can mistake one word for another. **A suggested move never plays automatically.** Tap to confirm or hold for 0.8 seconds to discard. Move your piece only after confirmation.
3. JEPAfish searches as Black. Its move and both squares stay on the screen. Play the reply on your board, then tap once to acknowledge it. Tap again when you want to speak.
4. Hold the button to request an undo of your most recent turn and the engine reply. Tap to confirm. Holding during search queues the question until search finishes. Holding while reviewing a proposal cancels that proposal instead. After game over, tap and confirm to start over.

The recognizable vocabulary changes with each position. Try the following when legal.

| Speak | Intended meaning |
| --- | --- |
| “E four” or “Echo four” | Move a pawn to e4 |
| “Knight to F three” or “Knight to Foxtrot three” | Play Nf3 |
| “D takes E five” | Capture from the d-file with a pawn |
| “Castle”, “castle short” or “castle king side” | Use bare “castle” only when one side is possible |
| “Castle long” or “castle queen side” | Castle queenside |
| “E eight promote to queen” | Promote to a queen |
| “Undo” | Request a takeback when a prior turn exists |

If more than one knight can reach a square, include the source file or rank. The USB command `moves` lists the canonical spoken phrases for that exact position. The recognizer only knows its active vocabulary. An illegal spoken move can sound like a legal move, so always review the suggestion. Weak or uncertain matches ask you to repeat. Use manual input if speech fails.

## Manual controls and USB

To use the Atom without voice, turn it off, unplug the Atomic Voice Base, and turn the controller back on. It starts in manual mode. To restore voice, turn off the controller and reconnect its base before restarting. Both modes use the same firmware and search cache. The voice files stay in flash even when the base is absent.

Tilt left or right to bring up the board. Gold marks movable pieces. Tilt left or right to choose a piece, tap to select it, then choose among its legal destinations in mint. The promotion piece cycles with the destination. Tap to review, then tap to confirm. Tilt up to go back. Tilt down to inspect the board and tap to return. Bring the device back to level between tilts. If axes are reversed, use the USB calibration commands.

With a serial terminal at 115200 baud, send one line at a time. Type `e2e4` or `knight to f3` to propose. A separate `confirm` or tap is required. Other commands include `cancel`, `undo`, `new`, `moves`, `fen`, `board`, `listen`, `stats`, `zero`, `flipx`, `flipy` and `swap`. The last four adjust motion. Reset to restore defaults. Wait for the proposal before sending confirmation.

## Memory and development roadmap

The trained evaluator and four-ply predictor total 802,852 bytes. The application reads them from flash. The speech bundle occupies 2,468,362 bytes in its own partition at 0x500000. The full image contains unused padding. The engine releases its cache while listening, keeps the board and history, then destroys the recognizer and restores a 4,194,304-byte cache before search. Recreating it discards previous transpositions. A cache allocation failure stops play with a diagnostic. The search target is 750 ms per move. The model weights are unchanged. Device Elo is unknown.

1. **Bring-up.** Verify screen, microphone, orientation and USB. Use `stats` to check the restored cache and available internal RAM and PSRAM after voice capture. Verify that a wrong or cancelled move never changes `fen`.
2. **Reliability.** Test 100 listening cycles, accented speech, silence, room noise, similar file letters, ambiguous knights, both castles and underpromotion. Record mistakes and rejected phrases separately. Check free memory for drift after each capture. Tune confidence only after collecting real audio results.
3. **Strength.** Measure nodes per second, move time and reply quality on the device. Compare 1, 2 and 4 MiB at equal time, then compare persistent and recycled caches. Use the desktop Arena as a separate reference.
4. **Ergonomics.** Check the display beside a board at normal playing distance. Test larger text and optional spoken replies. The current kit displays replies visually.

This is a personal test build. JEPAfish and bundled third-party components retain their respective licenses. See the supplied notices and source. The kit does not connect to the Arena or store games online.
