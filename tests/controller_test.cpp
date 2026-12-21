// Host regression test. Link with jepafish.cpp from the firmware port.
#undef NDEBUG
#include "controller.hpp"
#include <cassert>

using namespace pocket;

int main() {
    assert(jf::begin());
    Game g;
    assert(g.restart());
    assert(!g.confirm() && !g.cancel());
    assert(!g.propose("e2e5"));
    assert(g.propose("e2e4") && g.phase==Phase::Confirm);
    assert(!g.propose("d2d4"));
    g.advance(1);
    assert(!std::strcmp(g.moves[g.cursor],"e2e4"));
    assert(g.squares[12]=='P' && !g.squares[28] && !jf::undo());
    assert(g.cancel() && g.phase==Phase::Select && !g.confirm());
    assert(g.propose("e2e4") && g.confirm() && g.phase==Phase::Thinking);
    assert(!g.confirm() && !g.cancel() && !g.propose("e7e5"));
    assert(g.move("e7e5",true) && g.propose("g1f3"));
    assert(g.squares[6]=='N' && !g.squares[21]);
    g.press();
    assert(g.phase==Phase::Thinking && !g.squares[6] && g.squares[21]=='N');
    assert(g.restart());
    assert(!g.undo());
    assert(g.phase == Phase::Select && g.count == 20 && g.cursor == 13);
    assert(!std::strcmp(g.moves[g.cursor], "e2e4"));
    assert(g.squares[0] == 'R' && g.squares[63] == 'r');
    assert(!g.move("e2e5", false));
    assert(g.groups == 10 && g.group == 6 && !g.choosingTarget);
    g.press();
    assert(g.choosingTarget);
    g.back();
    assert(!g.choosingTarget);
    g.advance(1);
    assert(!std::strcmp(g.moves[g.cursor], "f2f3"));
    g.advance(-1);
    assert(!std::strcmp(g.moves[g.cursor], "e2e3"));
    g.press();
    assert(g.choosingTarget && g.cursor == 12);
    g.advance(-1);
    assert(g.cursor == 13);
    g.press();
    assert(g.phase == Phase::Thinking && !g.white);
    const auto answer = jf::think(100, 2);
    assert(g.move(answer.move, true));
    assert(g.phase == Phase::Reply && g.white);
    g.press();
    assert(g.phase == Phase::Select && g.cursor == 0);
    g.advance(-1);
    assert(g.group == g.groups - 1);
    assert(g.undo() && g.cursor == 13 && !g.undo());
    g.press();
    g.press();
    assert(g.phase == Phase::Thinking);
    assert(g.undo() && g.cursor == 13); // completed search with pending undo

    assert(g.move("f2f3", false) && g.move("e7e5", true));
    assert(g.move("g2g4", false) && g.move("d8h4", true));
    assert(g.phase == Phase::Finished && !std::strcmp(g.message, "JEPAfish wins"));
    assert(g.undo() && !std::strcmp(g.moves[g.cursor], "g2g4"));
    assert(g.undo() && g.count == 20 && !g.undo());

    assert(jf::setPosition("k7/2P5/1K6/8/8/8/8/8 w - - 0 1"));
    assert(g.refresh(Phase::Select, "c7c8q"));
    for (int i = 0; i < 4; ++i) assert(g.moves[g.cursor + i][4] == "qrbn"[i]);
    g.press();
    g.advance(-1);
    assert(!std::strcmp(g.moves[g.cursor], "c7c8n"));
    g.advance(1);
    g.press();
    assert(g.phase == Phase::Finished && !std::strcmp(g.message, "You win!"));
    assert(g.undo() && !std::strcmp(g.moves[g.cursor], "c7c8q"));
    assert(jf::setPosition("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1"));
    assert(g.refresh(Phase::Select, "e1g1") && !std::strcmp(g.notation, "O-O"));
    g.press();
    g.press();
    assert(g.squares[5] == 'R' && g.squares[6] == 'K');
    assert(g.move("e8c8", true) && g.squares[58] == 'k' && g.squares[59] == 'r');
    assert(g.undo() && g.squares[4] == 'K' && g.squares[60] == 'k');
    assert(jf::setPosition("startpos", "e2e4 h7h6 e4e5 d7d5"));
    assert(g.refresh(Phase::Select, "e5d6"));
    g.press();
    g.press();
    assert(g.squares[43] == 'P' && !g.squares[35]);
    assert(g.undo() && g.squares[35] == 'p');
    assert(jf::setPosition("k7/8/1QK5/8/8/8/8/8 b - - 0 1"));
    assert(g.refresh(Phase::Thinking) && g.phase == Phase::Finished);
    assert(!std::strcmp(g.message, "Stalemate"));
    assert(jf::setPosition("k7/8/1K6/8/8/8/8/8 w - - 0 1"));
    assert(g.refresh(Phase::Select) && g.phase == Phase::Finished);
    assert(!std::strcmp(g.message, "Draw"));

    Tilt tilt;
    assert(!tilt.sample(0, 0, 0));
    assert(tilt.sample(1, 0, 12) == 1);
    assert(!tilt.sample(1, 0, 500));
    assert(tilt.sample(1, 0, 533) == 1);
    for (int i = 0; i < 8; ++i) assert(!tilt.sample(0, 0, 540 + i * 12));
    assert(tilt.sample(0, -1, 650) == -2);
    for (int sx : {-1,1}) for (int sy : {-1,1}) for (bool swap : {false,true}) {
        tilt.zero(.25f,-.3f);
        for (int i=0;i<20;++i) assert(!tilt.mapped(.25f,-.3f,swap,sx,sy,i*12));
        assert(tilt.mapped(-.75f,-.3f,swap,sx,sy,260)==(swap?-2*sy:-sx));
    }
    std::puts("Controller tests passed.");
}
