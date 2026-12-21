#undef NDEBUG
#include "jepafish.h"
#include <cassert>
#include <string>
#include <iostream>
using namespace jf;
static std::string state() {
    char buf[160];
    assert(fen(buf, sizeof(buf)));
    return buf;
}
int main() {
    assert(begin());
    std::cout<<"Workspace bytes "<<workspaceBytes()<<"\n";
    char list[256][6],buf[24];
    const auto start=state();
    assert(legal(list,256)==20);
    assert(!play("e2e5"));
    assert(play("e2e4") && undo());
    assert(start==state() && !undo());
    assert(san("g1f3",buf,sizeof(buf)) && std::string(buf)=="Nf3");
    assert(setPosition("startpos","e2e4 c7c5 g1f3"));
    assert(undo());
    assert(!setPosition("startpos","a2a4 e7e3"));
    assert(state().find("rnbqkbnr/pp1ppppp/8/2p5/4P3/8/PPPP1PPP/RNBQKBNR w")==0);
    assert(!setPosition("8/8/8/8/8/8/8/8 w - - 0 1"));
    assert(setPosition("7k/6Q1/6K1/8/8/8/8/8 b - - 0 1"));
    assert(inCheck() && !isDraw() && std::string(think(10).move)=="0000");
    assert(setPosition("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1"));
    assert(!inCheck() && isDraw());
    assert(setPosition("startpos", "g1f3 g8f6 f3g1 f6g8 g1f3 g8f6 f3g1 f6g8"));
    assert(isDraw());
    assert(setPosition("4k3/P7/8/8/8/8/8/4K3 w - - 0 1"));
    assert(play("a7a8n") && undo());
    assert(setPosition("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1"));
    assert(play("e1g1") && undo());
    assert(setPosition("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1"));
    assert(play("e5d6") && undo());
    std::string position;
    while(std::getline(std::cin,position)) {
        assert(setPosition(position.c_str()));
        clear();
        const auto before=state();
        auto r=think(0,64,8000);
        assert(state()==before);
        assert(play(r.move) && undo() && state()==before);
        std::cout<<r.move<<' '<<r.depth<<' '<<r.cp<<' '<<r.windowCp<<' '<<r.retries<<' '<<r.nodes<<' '<<r.elapsedMs<<std::endl;
    }
}
