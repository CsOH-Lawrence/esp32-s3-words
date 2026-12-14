// SPDX-License-Identifier: MIT
#include "vocab_engine.hpp"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

using vocab::Card;
using vocab::Engine;
using vocab::Mode;
using vocab::Word;

namespace {
std::vector<Word> makeWords(int count) {
    static std::vector<std::string> words, meanings;
    words.clear();
    meanings.clear();
    for (int i = 0; i < count; ++i) {
        char w[16], m[32];
        std::snprintf(w, sizeof(w), "word%02d", i);
        std::snprintf(m, sizeof(m), "释义%d", i);
        words.push_back(w);
        meanings.push_back(m);
    }
    std::vector<Word> out;
    for (int i = 0; i < count; ++i) out.push_back(Word{words[i].c_str(), "", meanings[i].c_str(), "", ""});
    return out;
}
}  // namespace

int main() {
    auto words = makeWords(60);
    Engine engine;
    engine.bind(words.data(), static_cast<uint16_t>(words.size()));
    engine.randomize(12345);

    assert(engine.size() == 60);
    assert(engine.newCount() == 60);
    assert(engine.dueCount(1) == 0);

    // A session draws the requested number of new words and gives each one a
    // second look, so a fresh deck produces 2x cards.
    engine.beginSession(100, 10, 0);
    assert(engine.planned() == 20);
    assert(engine.remaining() == 20);

    // Every card must carry four distinct options with the answer in range.
    std::set<uint8_t> modes;
    int guard = 0;
    while (engine.sessionActive() && guard++ < 40) {
        Card card{};
        assert(engine.nextCard(card));
        modes.insert(card.mode);
        if (card.choice) {
            assert(card.answer < 4);
            std::set<uint16_t> seen;
            for (int i = 0; i < 4; ++i) {
                assert(seen.insert(card.options[i]).second);
                assert(card.options[i] < engine.size());
            }
            assert(card.options[card.answer] == card.index);
        } else {
            assert(card.mode == vocab::ModeSpell);
        }
        engine.submit(true);
    }
    assert(engine.answered() == 20);
    assert(engine.correct() == 20);
    assert(engine.learningCount() == 10);
    assert(engine.newCount() == 50);

    // Two correct recalls in one session move a new word to box 2 and schedule
    // the next review two days out.
    for (uint16_t i = 0; i < engine.size(); ++i) {
        if (engine.boxOf(i) == 2) {
            assert(engine.dueOf(i) == 102);  // 100 + interval(2)
            break;
        }
    }

    // A wrong answer lowers the box, reschedules for today and comes back in
    // the same session with a different question type.
    engine.beginSession(102, 0, 10);
    assert(engine.sessionActive());
    assert(engine.planned() == 10);
    Card card{};
    assert(engine.nextCard(card));
    const uint16_t wrongIndex = card.index;
    const uint8_t mode = card.mode;
    engine.submit(false);
    assert(engine.boxOf(wrongIndex) == 1);
    assert(engine.dueOf(wrongIndex) == 102);
    assert(engine.remaining() == 10);  // 9 left + requeued
    bool foundAgain = false;
    for (uint16_t i = 0; i < engine.remaining(); ++i) {
        Card next{};
        assert(engine.nextCard(next));
        if (next.index == wrongIndex) {
            foundAgain = true;
            assert(next.mode != mode);
        }
        engine.submit(true);
    }
    assert(foundAgain);

    // Progress round trip.
    std::vector<uint8_t> blob(engine.progressBytes());
    const std::size_t written = engine.saveProgress(blob.data(), blob.size());
    assert(written == blob.size());
    Engine restored;
    restored.bind(words.data(), static_cast<uint16_t>(words.size()));
    assert(restored.loadProgress(blob.data(), blob.size()));
    for (uint16_t i = 0; i < engine.size(); ++i) {
        assert(restored.boxOf(i) == engine.boxOf(i));
        assert(restored.dueOf(i) == engine.dueOf(i));
    }
    assert(!restored.loadProgress(blob.data(), blob.size() - 1));

    // Everything eventually becomes mastered and intervals keep growing.
    for (int round = 0; round < 10; ++round) {
        engine.beginSession(static_cast<uint16_t>(103 + round * 3), 0, 60);
        while (engine.sessionActive()) {
            Card c{};
            if (!engine.nextCard(c)) break;
            engine.submit(true);
        }
    }
    assert(engine.masteredCount() > 0);

    // Listening questions fall back to a choice type when audio is unavailable.
    Engine silent;
    silent.bind(words.data(), static_cast<uint16_t>(words.size()));
    silent.randomize(7);
    silent.allowListen(false);
    for (uint8_t box = 0; box < 7; ++box) {
        assert(silent.modeFor(box, 0) != vocab::ModeListen);
    }
    Engine loud;
    loud.bind(words.data(), static_cast<uint16_t>(words.size()));
    loud.allowListen(true);
    std::set<uint8_t> all;
    for (uint8_t box = 0; box < 7; ++box) all.insert(loud.modeFor(box, 0));
    assert(all.count(vocab::ModeEnCn) && all.count(vocab::ModeCnEn) && all.count(vocab::ModeSpell) &&
           all.count(vocab::ModeListen));

    std::printf("vocab engine tests passed: %u words, %u cards, modes seen %u\n", engine.size(), engine.planned(),
                static_cast<unsigned>(modes.size()));
    return 0;
}
