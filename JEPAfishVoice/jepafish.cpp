// JEPAfish by Justin Diamond. AtomS3R port, see LICENSE and LICENSE-chess.txt.
#include "jepafish.h"
#include <new>
#include <string_view>
#include <cstring>
#include <algorithm>
#if defined(ESP_PLATFORM)
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#endif
#include "src/search.hpp"

namespace jf {
namespace {
using namespace chess;
using namespace jepa;
constexpr size_t maxMoves = 2048;
struct History {
    Move moves[maxMoves];
    size_t size=0;
};
struct Workspace {
    // These tables must be initialized before the first Board is constructed.
    Lookup lookup{};
    History active, scratch;
    alignas(Engine) unsigned char storage[sizeof(Engine)];
};
Workspace* workspace=nullptr;
Engine* engine=nullptr;

bool copyString(const std::string& value, char* dst, size_t capacity) {
    if(!dst || value.size()>=capacity) return false;
    std::memcpy(dst,value.c_str(),value.size()+1);
    return true;
}

bool findLegal(const Board& board, std::string_view uciMove, Move& picked) {
    if(uciMove.size()<4 || uciMove.size()>5) return false;
    Movelist moves;
    movegen::legalmoves(moves,board);
    for(auto m:moves) {
        if(uci::moveToUci(m)==uciMove) {
            picked=m;
            return true;
        }
    }
    return false;
}

bool apply(Board& b, History& h, std::string_view uciMove) {
    Move m(0);
    if(h.size==maxMoves || !findLegal(b,uciMove,m)) return false;
    b.makeMove(m);
    h.moves[h.size++]=m;
    return true;
}

bool validPosition(const Board& b) {
    for(auto color:{Color::WHITE, Color::BLACK}) {
        if (b.pieces(PieceType::KING,color).count()!=1 ||
            b.pieces(PieceType::PAWN,color).count()>8 || b.us(color).count()>16) return false;
    }
    if(b.pieces(PieceType::PAWN).getBits() & 0xff000000000000ffULL) return false;
    const auto turn=b.sideToMove();
    return !b.isAttacked(b.kingSq(~turn),turn);
}
} // namespace

size_t hashBytes() { return engine ? engine->pageCount*sizeof(Engine::Page) : 0; }
size_t workspaceBytes() { return sizeof(Workspace)+hashBytes(); }

namespace {
void shrinkHash(size_t count) {
    while(engine->pageCount>count) {
        auto*& page=engine->pages[--engine->pageCount];
#if defined(ESP_PLATFORM)
        heap_caps_free(page);
#else
        ::operator delete(page);
#endif
        page=nullptr;
    }
    engine->hashMask=count ? Engine::pageSize*count-1 : 0;
}
}
bool releaseHash() {
    if(!engine) return false;
    shrinkHash(0);
    return true;
}
bool restoreHash(size_t preferredMiB) {
    if(!engine) return false;
    const size_t desired=preferredMiB>=4 ? 64 : preferredMiB>=2 ? 32 : 16;
    static_assert(Engine::maxPages==64 && sizeof(Engine::Page)==65536);
    if(engine->pageCount==desired) return true;
    while(engine->pageCount<desired) {
#if defined(ESP_PLATFORM)
        void* raw=heap_caps_aligned_alloc(alignof(Engine::Page),sizeof(Engine::Page),
                                          MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
#else
        void* raw=::operator new(sizeof(Engine::Page),std::nothrow);
#endif
        if(!raw) break;
        engine->pages[engine->pageCount++]=new (raw) Engine::Page{};
    }
    // Only power-of-two counts map all low hash bits uniformly.
    size_t usable=desired;
    while(usable>engine->pageCount) usable>>=1;
    shrinkHash(usable);
    return usable!=0;
}

bool begin() {
    if(engine) return engine->pageCount || restoreHash();
#if defined(ESP_PLATFORM)
    auto* buf=heap_caps_aligned_alloc(alignof(Workspace),sizeof(Workspace),
                                     MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
#else
    auto* buf=::operator new(sizeof(Workspace),std::align_val_t(alignof(Workspace)),std::nothrow);
#endif
    if(!buf) return false;
    workspace=new (buf) Workspace{};
    chess::initLookup(workspace->lookup);
    engine=new (workspace->storage) Engine();
    return restoreHash();
}

void clear() { if(engine) engine->clear(); }

bool setPosition(const char* position, const char* moves) {
    if(!engine || !position || !moves || std::strlen(position)>160) return false;
    Board candidate;
    if(std::strcmp(position,"startpos")!=0) {
        // Reject a missing/extra king before the library checks castling or en passant.
        const std::string_view text(position);
        const auto pieces=text.substr(0,text.find(' '));
        if(std::count(pieces.begin(),pieces.end(),'K')!=1 ||
           std::count(pieces.begin(),pieces.end(),'k')!=1 ||
           !candidate.setFen(position) || !validPosition(candidate)) return false;
    }
    auto& trial=workspace->scratch;
    trial.size=0;
    std::string_view rest(moves);
    constexpr const char* space=" \t\n\r";
    while(!rest.empty()) {
        const auto first=rest.find_first_not_of(space);
        if(first==std::string_view::npos) break;
        rest.remove_prefix(first);
        const auto move=rest.substr(0,rest.find_first_of(space));
        if(!apply(candidate,trial,move)) return false;
        rest.remove_prefix(move.size());
    }
    engine->board=std::move(candidate);
    auto& played=workspace->active;
    played.size=trial.size;
    std::copy_n(trial.moves,trial.size,played.moves);
    return true;
}

bool play(const char* uciMove) {
    return engine && uciMove && apply(engine->board,workspace->active,uciMove);
}
bool undo() {
    if(!engine || !workspace->active.size) return false;
    auto& h=workspace->active;
    engine->board.unmakeMove(h.moves[--h.size]);
    return true;
}
size_t legal(char moves[][6],size_t capacity) {
    if(!engine || !moves) return 0;
    Movelist list;
    movegen::legalmoves(list,engine->board);
    size_t i=0;
    for(auto m:list) {
        if(i==capacity) break;
        copyString(uci::moveToUci(m),moves[i++],6);
    }
    return i;
}
bool san(const char* uciMove,char* out,size_t capacity) {
    Move m(0);
    return engine && uciMove && findLegal(engine->board,uciMove,m)
        && copyString(uci::moveToSan(engine->board,m),out,capacity);
}
bool fen(char* out,size_t capacity) {
    return engine && copyString(engine->board.getFen(),out,capacity);
}
bool inCheck() { return engine && engine->board.inCheck(); }
bool isDraw() {
    return engine && engine->board.isGameOver().second==GameResult::DRAW;
}

Result think(unsigned milliseconds,unsigned maxDepth,uint32_t maxNodes) {
    if(!engine || (!engine->pageCount && !restoreHash())) return {};
    Limits l;
    l.ms=int(std::min(3600000u,milliseconds));
    l.depth=int(std::clamp(maxDepth,1u,64u));
    if(maxNodes) l.nodes=maxNodes;
    return engine->go(l);
}
} // namespace jf
