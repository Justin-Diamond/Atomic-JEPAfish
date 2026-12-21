#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "pocket_voice.hpp"
#include "mn5_phonemes.hpp"

using namespace pocket_voice;
static Grammar grammar;
static unsigned checked;
static char result[6];

static void expect(const char* phrase, const char* move) {
    const auto r = grammar.propose(phrase);
    if (r.status != Status::Proposed || !grammar.peek(result, sizeof result) || std::strcmp(move, result)) {
        std::fprintf(stderr, "Failed to resolve '%s' as %s, status %d\n", phrase, move, int(r.status));
        assert(false);
    }
}
static void reject(const char* phrase, Status expected = Status::NoMatch) {
    assert(grammar.propose(phrase).status == expected);
    assert(!grammar.peek(result, sizeof result));
    assert(!grammar.confirm(result, sizeof result));
}
static void roundTrip(const char* fen, const char legal[][6], size_t count, bool undo = false) {
    assert(grammar.build(fen, legal, count, undo));
    assert(grammar.count() == count + undo);
    char phrase[80], labels[64];
    const auto revision = grammar.revision();
    for (unsigned id = 1; id <= grammar.count(); ++id) {
        const char* expected = id <= count ? legal[id - 1] : "undo";
        for (auto style : {Style::Spoken, Style::Radio, Style::Coordinates}) {
            assert(grammar.command(id, phrase, sizeof phrase, style));
            assert(phonemes(phrase, labels, sizeof labels));
            assert(*labels);
            expect(phrase, expected);
            ++checked;
        }
        expect(expected, expected);
        assert(grammar.proposeId(id, revision).status == Status::Proposed);
        assert(grammar.peek(result, sizeof result) && !std::strcmp(expected, result));
    }
}

#ifdef POCKET_VOICE_WITH_ENGINE
#include "jepafish.h"
static void playTests() {
    assert(jf::begin());
    char legal[256][6], fen[128], unchanged[128];
    unsigned random = 0x67724676u;
    for (unsigned g = 0; g < 12; ++g) {
        assert(jf::setPosition());
        for (unsigned ply = 0; ply < 80; ++ply) {
            const auto count = jf::legal(legal, 256);
            if (!count || jf::isDraw()) break;
            assert(jf::fen(fen, sizeof fen));
            roundTrip(fen, legal, count, ply > 1);
            assert(jf::fen(unchanged, sizeof unchanged) && !std::strcmp(fen, unchanged));
            random = random * 1664525u + 1013904223u;
            assert(jf::play(legal[random % count]));
        }
    }
}
#endif

int main() {
    const char* opening = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
    const char start[][6] = {"e2e4","b1c3","g1f3","e2e3","a2a4","b2b3","f2f4"};
    roundTrip(opening, start, 7);
    expect("e4", "e2e4");
    expect("E four", "e2e4");
    expect("Knight to F3", "g1f3");
    expect("Nf3", "g1f3");
    expect("night to foxtrot three", "g1f3");
    expect("  pawn from E two to E four. ", "e2e4");
    expect("b one to c three", "b1c3");
    reject("knight takes f3");
    reject("pawn takes e4");
    reject("f3");
    reject("e5");
    reject("e3 or e4");
    reject("confirm");
    reject("undo");
    reject("");
    reject(nullptr);
    reject("castle");
    reject("e4!");
    reject("e4 e4 e4 e4 e4 e4 e4 e4 e4 e4");
    assert(!grammar.command(1, result, 2));
    assert(!grammar.command(0, result, sizeof result));
    assert(grammar.proposeId(0, grammar.revision()).status == Status::NoMatch);
    assert(grammar.proposeId(9, grammar.revision()).status == Status::NoMatch);
    char labels[64];
    assert(phonemes("e four", labels, sizeof labels) && !std::strcmp(labels, "m FeR"));
    assert(phonemes("knight to f three", labels, sizeof labels) && !std::strcmp(labels, "NiT To fF vRm"));
    assert(phonemes("a three", labels, sizeof labels) && !std::strcmp(labels, "d vRm"));
    assert(!phonemes("invalid", labels, sizeof labels));
    assert(!phonemes("knight to f three", labels, 5) && !*labels);

    const char castle[][6] = {"e1g1","e1c1"};
    const char* castles = "r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1";
    roundTrip(castles, castle, 2, true);
    reject("castle", Status::Ambiguous);
    expect("castle short", "e1g1");
    expect("castle king side", "e1g1");
    expect("castle kingside", "e1g1");
    expect("O-O", "e1g1");
    expect("castle long", "e1c1");
    expect("castle queen side", "e1c1");
    expect("castle queenside", "e1c1");
    expect("queen-side castle", "e1c1");
    expect("0-0-0", "e1c1");
    expect("undo", "undo");
    grammar.cancel();
    assert(!grammar.confirm(result, sizeof result));
    expect("undo", "undo");
    const uint32_t previous = grammar.revision();
    assert(grammar.confirm(result, sizeof result) && !std::strcmp(result, "undo"));
    assert(!grammar.confirm(result, sizeof result) && !grammar.count());
    roundTrip(castles, castle, 1);
    expect("castle", "e1g1");
    assert(grammar.proposeId(1, previous).status == Status::Stale);
    assert(grammar.propose("castle", previous).status == Status::Stale);
    assert(!grammar.confirm(result, sizeof result));
    expect("castle", "e1g1");
    assert(grammar.confirm(result, sizeof result) && !std::strcmp(result, "e1g1"));
    assert(!grammar.confirm(result, sizeof result));

    const char knights[][6] = {"b1d2","f1d2"};
    roundTrip("4k3/8/8/8/8/8/8/1N2KN2 w - - 0 1", knights, 2);
    reject("knight to d two", Status::Ambiguous);
    expect("Nbd2", "b1d2");
    expect("knight b to d two", "b1d2");
    expect("knight from f1 to d2", "f1d2");
    const char rooks[][6] = {"a1a2","a3a2"};
    roundTrip("4k3/8/8/8/8/R7/8/R3K3 w - - 0 1", rooks, 2);
    reject("rook to a2", Status::Ambiguous);
    expect("rook one to a two", "a1a2");
    expect("R3a2", "a3a2");

    const char promotions[][6] = {"e7e8q","e7e8r","e7e8b","e7e8n","e7f8n","e7f8q"};
    roundTrip("k4r2/4P3/8/8/8/8/8/4K3 w - - 0 1", promotions, 6);
    reject("e eight", Status::Ambiguous);
    expect("e eight promote to knight", "e7e8n");
    expect("e8=Q", "e7e8q");
    expect("e takes f eight promote to queen", "e7f8q");
    expect("exf8=N", "e7f8n");
    const char captures[][6] = {"d4e5","f4e5","b4c5","e3c5"};
    roundTrip("4k3/8/8/2p1p3/1P1P1P2/4B3/8/4K3 w - - 0 1", captures, 4);
    reject("pawn takes e five", Status::Ambiguous);
    expect("d takes e5", "d4e5");
    expect("bxc5", "b4c5");
    expect("Bxc5", "e3c5");
    expect("bishop captures c five", "e3c5");
    const char ep[][6] = {"e5d6"};
    roundTrip("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1", ep, 1);
    expect("e takes d six", "e5d6");
    const char black[][6] = {"e7e5","b8c6","g8f6"};
    roundTrip("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1", black, 3);
    expect("knight to c six", "b8c6");
    roundTrip("k7/8/1QK5/8/8/8/8/8 b - - 0 1", nullptr, 0, true);
    expect("undo", "undo");
    assert(!grammar.build("bad", nullptr, 0) && !grammar.count());
    assert(!grammar.build(opening, black, 3));
#ifdef POCKET_VOICE_WITH_ENGINE
    playTests();
#endif
    std::printf("Passed %u canonical phrase round trips, Grammar %zu bytes.\n", checked, sizeof grammar);
}
