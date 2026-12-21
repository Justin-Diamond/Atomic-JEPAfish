#undef NDEBUG
#include "jepafish.h"
#include <cassert>
#include <string>
#include <cstdio>

static std::string state() {
    char buf[160];
    assert(jf::fen(buf,sizeof(buf)));
    return buf;
}
int main() {
    assert(jf::begin() && jf::hashBytes()==4194304);
    const auto init=state();
    char legal[256][6];
    for(int i=0;i<8;i++) {
        assert(jf::releaseHash() && jf::hashBytes()==0);
        assert(jf::releaseHash());
        jf::clear();
        assert(state()==init);
        assert(jf::legal(legal,256)==20);
        assert(jf::play("e2e4"));
        auto p=state();
        const int budget=1<<(i%3);
        assert(jf::restoreHash(budget) && jf::hashBytes()==size_t(budget)*1048576);
        assert(p==state());
        auto r=jf::think(0,5,3000);
        assert(std::string(r.move)!="0000" && jf::play(r.move) && jf::undo() && state()==p);
        assert(jf::undo() && state()==init);
    }
    assert(jf::releaseHash());
    auto r=jf::think(0,3,8000);
    assert(jf::hashBytes()==4194304 && r.depth==3);
    printf("8 repeated release/resize/search/undo cycles and auto-restore OK, host workspace %zu bytes\n",jf::workspaceBytes());
}
