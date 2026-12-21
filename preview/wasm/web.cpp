// Exhibition only. A stable offset per root move slightly favors different
// close choices across games. Normal searches always pass zero.
static unsigned watchSeed;
static int watchOffset(unsigned move) {
    if (!watchSeed) return 0;
    unsigned v = watchSeed ^ (move * 0x9e3779b9u);
    v = (v ^ (v >> 16)) * 0x7feb352du;
    v = (v ^ (v >> 15)) * 0x846ca68bu;
    return int((v ^ (v >> 16)) % 21) - 10;
}

#include "search.hpp"
using namespace jepa;
static Engine engine;
static char positionText[16384];

// The matched supervised control has the same 50/50 blend and no predictor.
extern "C" Network* setup(int baseline) {
    static_assert(N==192 && sizeof(Network)==604452);
    engine.mode=baseline ? FIXED : SUPER;
    net=make_unique<Network>();
    flex=false;
    static_assert(sizeof(Predictor)==198400);
    pred.reset();
    if(!baseline) pred=make_unique<Predictor[]>(1);
    return net.get();
}
extern "C" Predictor* predictors() { return pred.get(); }
extern "C" char* inputBuffer() { return positionText; }

static void staticReport(bool terminal) {
    const auto& b=engine.board;
    const int stm=b.sideToMove(), sign=stm ? -1 : 1;
    auto& acc=engine.acc[0];
    acc.reset(b);
    auto x=acc.embed(stm);
    ostringstream out;
    out<<"{\"mode\":\""<<modes[engine.mode]<<"\",\"terminal\":"<<(terminal?"true":"false")
       <<",\"current\":"<<concepts(x,stm)
       <<",\"blendCp\":["<<sign*acc.score(stm)<<','<<acc.positional[b.occ().count()<14]
       <<','<<sign*engine.evaluate(0)<<']';
    cout<<out.str()<<"}\n"<<flush;
}

// Occlude features on a copy of the unclipped accumulators. Even a king can
// be masked here because the legal board and search are never modified.
static void pieceReport() {
    const auto& b=engine.board;
    const int stm=b.sideToMove(), sign=stm ? -1 : 1;
    Acc full;
    full.reset(b);
    const auto x=full.embed(stm);
    const int current=sign*value(x);
    ostringstream out;
    out<<"{\"fen\":\""<<b.getFen()<<"\",\"currentCp\":"<<current;
    out<<",\"pieces\":[";
    auto occ=b.occ();
    while(occ) {
        const Square sq(occ.pop());
        const auto piece=b.at(sq);
        Acc masked=full;
        for(int view=0;view<2;++view) {
            const auto& feature=Acc::row(view,piece,sq.index());
            for(int j=0;j<N;++j) masked.side[view][j]-=feature[j];
        }
        const auto y=masked.embed(stm);
        const int now=current-sign*value(y);
        out<<"{\"square\":\""<<string(sq)<<"\",\"piece\":\""<<string(piece)
           <<"\",\"currentCp\":"<<now;
        out<<'}';
        if(occ) out<<',';
    }
    cout<<out.str()<<"]}\n"<<flush;
}

enum Request { PLAY, EVALUATE, OCCLUSION, CONTROL };

extern "C" int think(int milliseconds, int nodes, int request, unsigned seed) {
    watchSeed = request == 0 ? seed : 0;
    // When a move list is supplied, replay it from the ordinary start. This
    // keeps repetition history. A bare FEN also supports custom positions.
    istringstream input(positionText);
    string fen, token;
    getline(input,fen);
    Board b;
    bool history=false;
    while(input>>token) {
        if(b.isGameOver().second!=GameResult::NONE) return 2;
        Movelist legal;
        movegen::legalmoves(legal,b);
        auto it=find_if(legal.begin(),legal.end(),[&](Move m){return uci::moveToUci(m)==token;});
        if(it==legal.end()) return 2;
        // Match the web board's FEN when an en passant capture is pinned.
        b.makeMove<true>(*it);
        history=true;
    }
    if(!fen.empty()) {
        Board supplied;
        if(!supplied.setFen(fen)) return 1;
        if(history) {
            if(supplied.hash()!=b.hash()) return 3;
        } else b=std::move(supplied);
    }
    if(b.isAttacked(b.kingSq(~b.sideToMove()),b.sideToMove())) return 1;
    const bool terminal=b.isGameOver().second!=GameResult::NONE;
    engine.board=std::move(b);
    if(request==EVALUATE) {
        staticReport(terminal);
        return 0;
    }
    if(terminal) return 4;
    if(request==CONTROL) return 5;
    if(request==OCCLUSION) {
        pieceReport();
        return 0;
    }
    if(engine.table.empty()) engine.resize(4);
    engine.clear();
    engine.stop=false;
    Limits limits;
    if(nodes>0) limits.nodes=nodes;
    else limits.ms=max(1,milliseconds-2);
    // Both searches cold-start above. The control changes only root scoring,
    // retaining the identical JEPA-trained evaluator and diagnostic readouts.
    const auto previous=engine.mode;
    if(request==CONTROL) engine.mode=TUNED;
    engine.go(limits);
    engine.mode=previous;
    return 0;
}

extern "C" int hashBytes() { return engine.table.size()*sizeof(Entry); }
