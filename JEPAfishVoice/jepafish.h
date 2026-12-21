#pragma once
#include <stdint.h>
#include <stddef.h>

// Single-owner API. Wait for think() to return before accessing another function.
namespace jf {
struct Result {
    char move[6] = "0000"; // checkmate, stalemate, or drawn
    int cp = 0;            // root side to move, mate encoded as +/- (30000 - plies)
    uint32_t nodes = 0;
    uint32_t elapsedMs = 0;
    int depth = 0;         // zero if the budget expired before depth one
    int windowCp = 0;      // live forecast's aspiration half-width
    int retries = 0;
    int selectiveDepth = 0;
};
// Single owner only. The engine task and the recognizer must never overlap.
bool begin();              // default 4 MiB transposition table
bool releaseHash();        // keep board, history, move generation and weights
bool restoreHash(size_t preferredMiB = 4); // may fall back if PSRAM fragmented
size_t hashBytes();        // zero while released, otherwise the allocated bytes
void clear();              // clear transpositions/history/killers, keep current board
bool setPosition(const char* fen = "startpos", const char* moves = "");
bool play(const char* uci);
bool undo();               // go back one ply within the supplied sequence
size_t legal(char moves[][6], size_t capacity);
bool san(const char* uci, char* out, size_t capacity);
bool fen(char* out, size_t capacity);
bool inCheck();
bool isDraw();             // stalemate, insufficient material, 50 moves, or repetition
// Search only, play(result.move) commits the move. Zero disables time/node limits.
Result think(unsigned milliseconds, unsigned maxDepth = 64, uint32_t maxNodes = 0);
size_t workspaceBytes();   // excludes stack, firmware, dynamic history and UI
}
