#pragma once

#include <M5Unified.h>
#include "controller.hpp"

namespace pocket {

// Nine-by-ten silhouettes in P, N, B, R, Q, K order. A one-pixel opposite
// outline keeps the pieces readable even on the highlighted squares.
constexpr uint16_t pieces[6][10] = {
    {0,0,0x038,0x07c,0x07c,0x038,0x038,0x07c,0x0fe,0x0fe},
    {0x020,0x038,0x07c,0x0be,0x1fe,0x1ce,0x01e,0x03e,0x07e,0x0ff},
    {0x010,0x038,0x074,0x0ee,0x0de,0x07c,0x038,0x07c,0x0fe,0x1ff},
    {0x1bb,0x1bb,0x1ff,0x0fe,0x07c,0x07c,0x07c,0x07c,0x0fe,0x1ff},
    {0x111,0x111,0x1bb,0x1ff,0x0fe,0x0fe,0x07c,0x07c,0x0fe,0x1ff},
    {0x010,0x038,0x010,0x0ee,0x1ff,0x1ff,0x0fe,0x07c,0x0fe,0x1ff}
};

struct Screen {
    M5Canvas image{&M5.Display};
    static constexpr uint16_t black = 0x1082, white = 0xffbc, gold = 0xfcc0, mint = 0x56ba;
    bool begin() {
        image.setColorDepth(16);
        return image.createSprite(128, 128) != nullptr;
    }
    void text(int x, int y, const char* s, uint16_t color = white) {
        image.setTextColor(color);
        image.drawString(s, x, y);
    }
    void banner(const char* title, const char* hint) {
        image.fillScreen(black);
        image.setTextSize(2);
        text(16, 42, title, gold);
        image.setTextSize(1);
        text(64 - 3 * int(std::strlen(hint)), 73, hint);
        image.pushSprite(0, 0);
    }
    void piece(char p, int x, int y) {
        const char* marks = "PNBRQKpnbrqk";
        const int id = int(std::strchr(marks, p) - marks);
        const uint16_t body = id < 6 ? white : black, edge = id < 6 ? black : white;
        const auto& icon = pieces[id % 6];
        for (int pass = 0; pass < 2; ++pass)
            for (int row = 0; row < 10; ++row)
                for (int col = 0; col < 9; ++col)
                    if (icon[row] & (256 >> col)) {
                        if (!pass) image.fillRect(x + col + 1, y + row + 1, 3, 3, edge);
                        else image.drawPixel(x + col + 2, y + row + 2, body);
                    }
    }

    void draw(const Game& g, const char* hint = nullptr) {
        const bool confirming = g.phase == Phase::Confirm;
        const bool selecting = g.phase == Phase::Select || confirming;
        const char* move = selecting ? g.moves[g.cursor] : g.last;
        const bool sources = selecting && !g.choosingTarget;
        const int from = *move ? square(move) : -1, to = *move && !sources ? square(move + 2) : -1;
        bool option[64]{};
        if (sources) {
            for (int j = 0; j < g.groups; ++j) option[square(g.moves[g.starts[j]])] = true;
        } else if (selecting && !confirming) {
            for (int j = g.starts[g.group]; j < g.starts[g.group+1]; ++j)
                option[square(g.moves[j] + 2)] = true;
        }
        image.fillScreen(black);
        for (int i = 0; i < 64; ++i) {
            const int x = 12 + 13 * (i % 8), y = 12 + 13 * (7 - i / 8);
            uint16_t color = (i % 8 + i / 8) % 2 ? 0xee54 : 0x9287;
            if (i == from) color = gold;
            if (i == to) color = mint;
            image.fillRect(x, y, 13, 13, color);
            if (option[i] && i != from && i != to) {
                image.drawRect(x, y, 13, 13, sources ? gold : mint);
                if (!g.squares[i]) image.fillCircle(x + 6, y + 6, 2, mint);
            }
            if (g.squares[i]) piece(g.squares[i], x, y);
            if (i == to && !g.squares[i]) image.fillCircle(x + 6, y + 6, 2, black);
            if (!(i % 8)) {
                const char rank[2] = {char('1' + i / 8), 0};
                text(3, y + 3, rank, 0xbdf7);
            }
        }
        char header[24]{}, footer[24]{};
        if (confirming) {
            std::snprintf(header, sizeof header, "%s  %s", move, g.notation);
            std::strcpy(footer, "Tap: yes  Hold: no");
        } else if (sources) {
            std::snprintf(header, sizeof header, "Piece %c%c %d/%d", move[0], move[1],
                          g.group + 1, g.groups);
            std::strcpy(footer, g.check ? "Check! Pick piece" : "Tap to select");
        } else if (selecting) {
            const int first = g.starts[g.group];
            std::snprintf(header, sizeof header, "%c%c-%s %d/%d", move[0], move[1], move + 2,
                          g.cursor + 1 - first, g.starts[g.group + 1] - first);
            std::snprintf(footer, sizeof footer, "Play %s", g.notation);
        } else if (g.phase == Phase::Thinking) {
            std::snprintf(header, sizeof header, "You  %s", g.notation);
            std::strcpy(footer, "JEPAfish thinking");
        } else if (g.phase == Phase::Reply) {
            std::snprintf(header, sizeof header, "JEPAfish  %s", g.notation);
            std::strcpy(footer, g.check ? "Check! Tap to play" : "Tap to continue");
        } else {
            std::snprintf(header, sizeof header, "%s", g.message);
            std::strcpy(footer, g.phase == Phase::Finished ? "Tap for new game" : "See USB console");
        }
        text(3, 2, header, g.phase == Phase::Reply ? mint : gold);
        const char* label = hint ? hint : footer;
        text(64 - 3 * int(std::strlen(label)), 118, label);
        image.pushSprite(0, 0);
    }
};
}  // namespace pocket
