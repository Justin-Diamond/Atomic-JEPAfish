#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

// A small English command grammar. The chess engine supplies legal moves.
// This module has no microphone, board mutator, heap allocation or platform API.
namespace pocket_voice {
enum class Status { Proposed, Ambiguous, NoMatch, Stale };
enum class Style { Spoken, Radio, Coordinates };
struct Result {
    Status status;
    unsigned id; // 1-based command ID, zero on failure
};

class Grammar {
    struct Move { uint8_t from, to; char promotion; };
    struct Query {
        int file = -1, rank = -1, to = -1;
        char piece = 0, promotion = 0, castle = 0;
        bool takes = false;
    };
    char board[64]{};
    Move moves[256]{};
    unsigned n = 0, pending = 0;
    uint32_t epoch = 0;
    bool allowUndo = false;

    static bool eq(const char* a, const char* b) { return std::strcmp(a, b) == 0; }
    static char lower(char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; }
    static bool digit(char c) { return c >= '0' && c <= '9'; }
    static int square(const char* p) {
        return (p[0] >= 'a' && p[0] <= 'h' && p[1] >= '1' && p[1] <= '8')
             ? p[0] - 'a' + 8 * (p[1] - '1') : -1;
    }
    static const char* fileName(int f, bool radio) {
        static const char* const letters[] = {"a","b","c","d","e","f","g","h"};
        static const char* const names[] = {"alpha","bravo","charlie","delta","echo","foxtrot","golf","hotel"};
        return radio ? names[f] : letters[f];
    }
    static const char* rankName(int r) {
        static const char* const words[] = {"one","two","three","four","five","six","seven","eight"};
        return words[r];
    }
    static const char* pieceName(char p) {
        switch (p) {
            case 'k': return "king";
            case 'q': return "queen";
            case 'r': return "rook";
            case 'b': return "bishop";
            case 'n': return "knight";
            default:  return "pawn";
        }
    }
    static int fileOf(const char* w) {
        static const char* const spoken[] = {"ay","bee","see","dee","ee","eff","gee","aitch"};
        for (int i = 0; i < 8; ++i)
            if (eq(w, fileName(i, false)) || eq(w, fileName(i, true)) || eq(w, spoken[i])) return i;
        return eq(w, "alfa") ? 0 : -1;
    }
    static int rankOf(const char* w) {
        if (w[0] >= '1' && w[0] <= '8' && !w[1]) return w[0] - '1';
        for (int i = 0; i < 8; ++i) if (eq(w, rankName(i))) return i;
        return -1;
    }
    static char pieceOf(const char* w) {
        if (*w && !w[1] && std::strchr("kqrbnp", *w)) return *w;
        for (const char* p = "kqrbnp"; *p; ++p) if (eq(w, pieceName(*p))) return *p;
        return eq(w, "night") ? 'n' : 0;
    }

    struct Words {
        char data[112]{};
        const char* w[14]{};
        int size = 0;
        bool bishop = false;
        bool split(const char* s) {
            if (!s) return false;
            // Split compact notation (Nbd2, exd5, a7a8q) into single symbols.
            bool compact = true, hasDigit = false;
            for (unsigned i = 0; s[i]; ++i) {
                if (i >= 88) return false;
                hasDigit |= digit(s[i]);
                if (!std::strchr("abcdefghknpqr012345678x=", lower(s[i]))) compact = false;
            }
            compact &= hasDigit;
            bishop = compact && *s == 'B' && s[1] == 'x';
            int pos = 0;
            bool inWord = false;
            for (; *s; ++s) {
                const char c = lower(*s);
                if (std::strchr(" \t\r\n-.,", c)) { inWord = false; continue; }
                if (!digit(c) && !(c >= 'a' && c <= 'z') && c != '=') return false;
                if (compact || !inWord || digit(c) || c == '=') {
                    if (size == 14) return false;
                    w[size++] = &data[++pos];
                }
                data[pos++] = c;
                inWord = !digit(c) && c != '=';
            }
            return size != 0;
        }
    };

    static bool parse(const Words& words, Query& q) {
        const auto* w = words.w;
        int end = words.size, start = 0;
        if (eq(w[0], "castle") || eq(w[0], "castles") || eq(w[end - 1], "castle")) {
            if (eq(w[0], "castle") || eq(w[0], "castles")) ++start;
            else --end;
            if (start == end) { q.castle = '*'; return true; }
            if (end - start == 2 && eq(w[end - 1], "side")) --end;
            if (end - start != 1) return false;
            const char* side = w[start];
            if (eq(side, "king") || eq(side, "kingside") || eq(side, "short")) q.castle = 'k';
            if (eq(side, "queen") || eq(side, "queenside") || eq(side, "long")) q.castle = 'q';
            return q.castle != 0;
        }
        if (eq(w[0], "o") || eq(w[0], "0")) {
            if (end != 2 && end != 3) return false;
            for (int i = 1; i < end; ++i) if (!eq(w[i], w[0])) return false;
            q.castle = end == 2 ? 'k' : 'q';
            return true;
        }
        if ((q.promotion = pieceOf(w[end - 1]))) {
            if (!std::strchr("qrbn", q.promotion)) return false;
            --end;
            if (end && eq(w[end - 1], "to")) --end;
            if (end && (eq(w[end - 1], "promote") || eq(w[end - 1], "promotes") ||
                        eq(w[end - 1], "=") || eq(w[end - 1], "equals"))) --end;
        }
        if (end < 2) return false;
        const int file = fileOf(w[end - 2]), rank = rankOf(w[end - 1]);
        if (file < 0 || rank < 0) return false;
        q.to = rank * 8 + file;
        end -= 2;
        if (end) {
            const char* sep = w[end - 1];
            q.takes = eq(sep, "x") || eq(sep, "takes") || eq(sep, "take") ||
                      eq(sep, "captures") || eq(sep, "capture");
            if (q.takes || eq(sep, "to")) {
                if (--end == 0) return false;
            }
        }
        // A leading b is a file in b2b4 and bxc3, a bishop in Bc3.
        const bool bFile = !words.bishop && end && eq(w[0], "b") &&
                           ((end == 2 && rankOf(w[1]) >= 0) || (end == 1 && q.takes));
        if (end && !bFile && (q.piece = pieceOf(w[0]))) ++start;
        if (start < end && eq(w[start], "from") && ++start == end) return false;
        const int length = end - start;
        if (length > 2) return false;
        if (length > 0) {
            q.file = fileOf(w[start]);
            q.rank = rankOf(w[end - 1]);
            if (length == 2 ? q.file < 0 || q.rank < 0 : q.file < 0 && q.rank < 0) return false;
        }
        if (!q.piece && length < 2) {
            if (length && (!q.takes || q.file < 0)) return false;
            q.piece = 'p';
        }
        return true;
    }

    bool captures(const Move& m) const {
        return board[m.to] || (board[m.from] == 'p' && m.from % 8 != m.to % 8);
    }
    char castle(const Move& m) const {
        if (board[m.from] != 'k') return 0;
        return m.to == m.from + 2 ? 'k' : m.from == m.to + 2 ? 'q' : 0;
    }
    bool matches(const Move& m, const Query& q) const {
        if (q.castle) return castle(m) && (q.castle == '*' || castle(m) == q.castle);
        if (q.to != m.to || (q.piece && q.piece != board[m.from])) return false;
        if (q.file >= 0 && q.file != m.from % 8) return false;
        if (q.rank >= 0 && q.rank != m.from / 8) return false;
        if (q.takes && !captures(m)) return false;
        if (q.piece == 'p' && q.file < 0 && captures(m) && !q.takes) return false;
        return !q.promotion || q.promotion == m.promotion;
    }

public:
    // Standard chess, UCI king-to-destination castling. Rebuild on any state change.
    bool build(const char* fen, const char legal[][6], size_t count, bool canUndo = false) {
        ++epoch;
        pending = n = 0;
        allowUndo = false;
        if (!fen || count > 256 || (count && !legal)) return false;
        std::memset(board, 0, sizeof board);
        int row = 7, col = 0;
        for (; *fen && *fen != ' '; ++fen) {
            char c = *fen;
            if (c == '/') {
                if (col != 8 || --row < 0) return false;
                col = 0;
            } else if (c >= '1' && c <= '8') col += c - '0';
            else if (col < 8 && std::strchr("kqrbnp", lower(c))) board[row * 8 + col++] = c;
            else return false;
        }
        if (row || col != 8 || *fen != ' ' || (fen[1] != 'w' && fen[1] != 'b')) return false;
        for (size_t i = 0; i < count; ++i) {
            const char* u = legal[i];
            const int from = square(u), to = square(u + 2);
            if (from < 0 || to < 0 || from == to || !board[from] ||
                (board[from] < 'a') != (fen[1] == 'w')) return false;
            if (u[4] && (u[5] || !std::strchr("qrbn", u[4]))) return false;
            moves[i] = {uint8_t(from), uint8_t(to), u[4]};
        }
        for (char& c : board) c = lower(c);
        n = unsigned(count);
        allowUndo = canUndo;
        return true;
    }
    unsigned count() const { return n + allowUndo; }
    uint32_t revision() const { return epoch; }

    // IDs are local to one revision. Upper bound for the English phrase is 80 bytes.
    bool command(unsigned id, char* out, size_t len, Style style = Style::Spoken) const {
        if (!out || !len) return false;
        *out = 0;
        if (!id || id > count()) return false;
        if (id > n) {
            if (len <= 4) return false;
            std::strcpy(out, "undo");
            return true;
        }
        const Move& m = moves[id - 1];
        const bool radio = style == Style::Radio;
        const char p = board[m.from];
        const char* src = fileName(m.from % 8, radio);
        const char* dst = fileName(m.to % 8, radio);
        char origin[32]{};
        int written;
        if (castle(m) && style != Style::Coordinates) {
            written = std::snprintf(out, len, "castle %s side", castle(m) == 'k' ? "king" : "queen");
        } else {
            if (style == Style::Coordinates) {
                std::snprintf(origin, sizeof origin, "%s %s", src, rankName(m.from / 8));
            } else if (p != 'p') {
                bool conflict = false, sameFile = false, sameRank = false;
                for (unsigned i = 0; i < n; ++i) {
                    const auto& other = moves[i];
                    if (other.from == m.from || m.to != other.to || board[other.from] != p) continue;
                    conflict = true;
                    sameFile |= other.from % 8 == m.from % 8;
                    sameRank |= other.from / 8 == m.from / 8;
                }
                const char* f = conflict && (!sameFile || sameRank) ? src : "";
                const char* r = sameFile ? rankName(m.from / 8) : "";
                std::snprintf(origin, sizeof origin, "%s%s%s%s%s", pieceName(p),
                              *f ? " " : "", f, *r ? " " : "", r);
            } else if (captures(m)) std::strcpy(origin, src);
            written = std::snprintf(out, len, "%s%s%s %s%s%s", origin,
                      !*origin ? "" : captures(m) ? " takes " : " to ", dst, rankName(m.to / 8),
                      m.promotion ? " promote to " : "", m.promotion ? pieceName(m.promotion) : "");
        }
        if (written < 0 || size_t(written) >= len) { *out = 0; return false; }
        return true;
    }

    Result proposeId(unsigned id, uint32_t snapshot) {
        pending = 0;
        if (snapshot != epoch) return {Status::Stale, 0};
        if (!id || id > count()) return {Status::NoMatch, 0};
        pending = id;
        return {Status::Proposed, id};
    }
    Result propose(const char* text, uint32_t snapshot) {
        pending = 0;
        if (snapshot != epoch) return {Status::Stale, 0};
        Words tokens;
        if (!tokens.split(text)) return {Status::NoMatch, 0};
        if (tokens.size == 1 && eq(tokens.w[0], "undo")) return proposeId(n + 1, epoch);
        Query q;
        if (!parse(tokens, q)) return {Status::NoMatch, 0};
        unsigned id = 0;
        for (unsigned i = 0; i < n; ++i) if (matches(moves[i], q)) {
            if (id) return {Status::Ambiguous, 0};
            id = i + 1;
        }
        return proposeId(id, epoch);
    }
    Result propose(const char* text) { return propose(text, epoch); }
    void cancel() { pending = 0; }
    bool peek(char* out, size_t len) const {
        if (!out || !len) return false;
        *out = 0;
        if (!pending || len < 6) return false;
        if (pending > n) std::strcpy(out, "undo");
        else {
            const auto& m = moves[pending - 1];
            out[0] = char('a' + m.from % 8); out[1] = char('1' + m.from / 8);
            out[2] = char('a' + m.to % 8); out[3] = char('1' + m.to / 8);
            out[4] = m.promotion; out[5] = 0;
        }
        return true;
    }
    // Only a separate physical/UI confirmation calls this. A successful choice
    // consumes the entire grammar until the owner supplies the next position.
    bool confirm(char* out, size_t len) {
        if (!peek(out, len)) return false;
        pending = n = 0;
        allowUndo = false;
        ++epoch;
        return true;
    }
};
} // namespace pocket_voice
