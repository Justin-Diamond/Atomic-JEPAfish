#pragma once

#include <cstddef>
#include <cstring>

namespace pocket_voice {
// MultiNet 5 Q8 English phoneme labels for Grammar::command(). The file
// "a" uses the letter name /eɪ/ (AY), not the article /ə/. No speech model.
inline bool phonemes(const char* phrase, char* out, size_t capacity) {
    struct Word { char text[8], labels[9]; };
    static constexpr Word words[] = {
        {"a", "d"}, {"b", "Bm"}, {"c", "Sm"}, {"d", "Dm"},
        {"e", "m"}, {"f", "fF"}, {"g", "qm"}, {"h", "dp"},
        {"one", "WcN"}, {"two", "To"}, {"three", "vRm"}, {"four", "FeR"},
        {"five", "FiV"}, {"six", "SgKS"}, {"seven", "SfVcN"}, {"eight", "dT"},
        {"king", "Kgl"}, {"queen", "KWmN"}, {"rook", "RwK"}, {"bishop", "BgscP"},
        {"knight", "NiT"}, {"pawn", "PeN"}, {"takes", "TdKS"}, {"to", "To"},
        {"castle", "KaScL"}, {"side", "SiD"}, {"short", "seRT"}, {"long", "Lel"},
        {"promote", "PRcMbT"}, {"undo", "cNDo"},
        {"alpha", "aLFc"}, {"bravo", "BRnVb"}, {"charlie", "pnRLm"}, {"delta", "DfLTc"},
        {"echo", "fKb"}, {"foxtrot", "FnKSTRnT"}, {"golf", "GnLF"}, {"hotel", "hbTfL"},
    };
    if (!out || !capacity) return false;
    *out = 0;
    if (!phrase) return false;
    size_t used = 0;
    while (*phrase) {
        while (*phrase == ' ') ++phrase;
        if (!*phrase) break;
        const size_t length = std::strcspn(phrase, " ");
        const char* labels = nullptr;
        for (const Word& word : words) {
            if (length == std::strlen(word.text) && !std::memcmp(word.text, phrase, length)) {
                labels = word.labels;
                break;
            }
        }
        if (!labels || used + (used != 0) + std::strlen(labels) >= capacity) {
            *out = 0;
            return false;
        }
        if (used) out[used++] = ' ';
        std::strcpy(out + used, labels);
        used += std::strlen(labels);
        phrase += length;
    }
    return used != 0;
}
} // namespace pocket_voice
