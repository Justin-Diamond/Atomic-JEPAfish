#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "jepafish.h"

namespace pocket {

// A1 is zero. Move ordering is independent of the engine's move ordering.
inline int square(const char* s) { return (s[1] - '1') * 8 + (s[0] - 'a'); }
inline int key(const char* m) {
    const char* promotions = "qrbn";
    return (square(m) * 64 + square(m + 2)) * 5 +
           (m[4] ? int(std::strchr(promotions, m[4]) - promotions) : 0);
}

enum class Phase { Select, Confirm, Thinking, Reply, Finished, Error };

struct Game {
    char moves[256][6]{};
    int count = 0, cursor = 0;
    int starts[17]{}, groups = 0, group = 0;
    bool choosingTarget = false;
    char squares[64]{}, position[128]{}, last[6]{}, human[6]{}, notation[16]{};
    bool check = false, white = true;
    Phase phase = Phase::Select;
    const char* message = "";

    bool fail(const char* reason) {
        phase = Phase::Error;
        message = reason;
        return false;
    }

    int indexOf(const char* uci) const {
        for (int i = 0; i < count; ++i)
            if (!std::strcmp(uci, moves[i])) return i;
        return -1;
    }

    void select(int i) {
        cursor = i;
        if (!jf::san(moves[i], notation, sizeof notation))
            std::strcpy(notation, moves[i]);
    }

    // Read the core only on the foreground thread while the search task is idle.
    bool refresh(Phase next, const char* preferred = "") {
        if (!jf::fen(position, sizeof position)) return fail("No position");
        int row = 7, file = 0;
        const char* p = position;
        std::memset(squares, 0, sizeof squares);
        for (; *p && *p != ' '; ++p) {
            if (*p == '/') {
                if (file != 8 || --row < 0) return fail("Invalid rank");
                file = 0;
            } else if (*p >= '1' && *p <= '8') {
                file += *p - '0';
            } else if (file < 8 && std::strchr("PNBRQKpnbrqk", *p)) {
                squares[row * 8 + file++] = *p;
            } else return fail("Invalid board");
        }
        if (row != 0 || file != 8 || *p != ' ' || (p[1] != 'w' && p[1] != 'b'))
            return fail("Invalid position");
        white = p[1] == 'w';
        check = jf::inCheck();
        count = int(jf::legal(moves, 256));
        if (count < 0 || count > 256) return fail("Move list error");
        if (!count || jf::isDraw()) {
            phase = Phase::Finished;
            message = !count && check ? (white ? "JEPAfish wins" : "You win!") :
                      !count ? "Stalemate" : "Draw";
            return true;
        }
        phase = next;
        if (phase == Phase::Thinking) return true;
        // Arrays of six characters cannot be moved with std::sort.
        for (int i = 1; i < count; ++i)
            for (int j = i; j && key(moves[j]) < key(moves[j - 1]); --j)
                std::swap(moves[j - 1], moves[j]);
        cursor = std::max(0, indexOf(preferred));
        group = groups = 0;
        for (int i = 0; i < count; ++i) {
            if (i && square(moves[i - 1]) == square(moves[i])) continue;
            if (groups >= 16) return fail("Invalid pieces");
            if (i <= cursor) group = groups;
            starts[groups++] = i;
        }
        starts[groups] = count;
        choosingTarget = false;
        if (phase == Phase::Select) select(cursor);
        return true;
    }

    bool restart() {
        jf::clear();
        if (!jf::setPosition()) return fail("Reset failed");
        last[0] = human[0] = 0;
        return refresh(Phase::Select, "e2e4");
    }

    void advance(int step) {
        if (phase != Phase::Select) return;
        if (choosingTarget) {
            const int first = starts[group], size = starts[group + 1] - first;
            select(first + (cursor - first + size + step) % size);
        } else {
            group = (group + groups + step) % groups;
            select(starts[group]);
        }
    }

    void back() {
        if (phase == Phase::Select) choosingTarget = false;
    }

    // A coordinate from the USB console only proposes a legal move. Lock
    // the highlighted pair so motion cannot alter it while the user reviews.
    bool propose(const char* uci) {
        if (!white || (phase != Phase::Select && phase != Phase::Reply)) return false;
        const int i = indexOf(uci);
        if (i < 0) return false;
        group = 0;
        while (group+1 < groups && starts[group+1] <= i) ++group;
        select(i);
        choosingTarget = true;
        phase = Phase::Confirm;
        return true;
    }

    bool confirm() {
        return phase == Phase::Confirm && move(moves[cursor], false);
    }

    bool cancel() {
        if (phase != Phase::Confirm) return false;
        phase = Phase::Select;
        choosingTarget = false;
        return true;
    }

    bool move(const char* uci, bool engine) {
        if (engine != (phase == Phase::Thinking) || phase == Phase::Finished ||
            phase == Phase::Error || indexOf(uci) < 0) return false;
        if (!jf::san(uci, notation, sizeof notation)) std::strcpy(notation, uci);
        if (!jf::play(uci)) return fail("Move failed");
        std::strcpy(last, uci);
        if (!engine) std::strcpy(human, uci);
        return refresh(engine ? Phase::Reply : Phase::Thinking);
    }

    void press() {
        if (phase == Phase::Confirm) confirm();
        else if (phase == Phase::Reply) {
            phase = Phase::Select;
            select(cursor);
        } else if (phase == Phase::Select) {
            if (choosingTarget) move(moves[cursor], false);
            else choosingTarget = true;
        }
        else if (phase == Phase::Finished) restart();
    }

    bool undo() {
        // If White just delivered mate or the search was cancelled, undo White alone.
        if (!jf::undo()) return false;
        if (white && !jf::undo()) return fail("Undo failed");
        last[0] = 0;
        const bool ok = refresh(Phase::Select, human);
        human[0] = 0;
        return ok;
    }
};

// A neutral zone, two thresholds and a repeat delay prevent one gesture
// from scrolling through all the moves. Values are accelerations in g.
struct Tilt {
    float x = 0, y = 0, zeroX = 0, zeroY = 0;
    bool centered = false;
    int axis = 0;
    uint32_t when = 0;
    void zero(float rawX, float rawY) {
        *this = {};
        zeroX = rawX;
        zeroY = rawY;
    }
    int mapped(float ax, float ay, bool swap, int signX, int signY, uint32_t now) {
        float dx = ax - zeroX, dy = ay - zeroY;
        return sample(signX * (swap ? dy : dx), signY * (swap ? dx : dy), now);
    }
    int sample(float ax, float ay, uint32_t now) {
        x += (ax - x) * .25f;
        y += (ay - y) * .25f;
        const float horizontal = std::fabs(x), vertical = std::fabs(y);
        const float amplitude = std::max(horizontal, vertical);
        if (amplitude < .105f) {
            centered = true;
            axis = 0;
            return 0;
        }
        if (!centered || amplitude < .22f) return 0;
        const int direction = horizontal >= vertical ? (x > 0 ? 1 : -1) : (y > 0 ? 2 : -2);
        if (axis && (direction != axis || int32_t(now - when) < 0)) return 0;
        when = now + (axis ? 225 : 520);
        return axis = direction;
    }
};
}  // namespace pocket
