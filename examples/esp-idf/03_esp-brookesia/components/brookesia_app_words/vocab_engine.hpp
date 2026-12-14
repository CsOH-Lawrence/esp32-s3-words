// SPDX-License-Identifier: MIT
// Pure vocabulary scheduling engine. No LVGL, no ESP-IDF, no allocation:
// the same header is compiled into the firmware and into the host test.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace vocab {

struct Word {
    const char *word;
    const char *ipa;
    const char *cn;
    const char *example;
    const char *exampleCn;
};

enum Mode : uint8_t {
    ModeEnCn = 0,   // English prompt, choose the Chinese meaning
    ModeCnEn = 1,   // Chinese prompt, choose the English word
    ModeSpell = 2,  // Chinese prompt, type the English word
    ModeListen = 3, // audio prompt, choose the English word
    ModeCount,
};

struct Card {
    uint16_t index = 0;
    uint8_t mode = ModeEnCn;
    bool choice = true;      // false => spelling card, compare typed text
    uint8_t answer = 0;      // slot 0..3 holding the right answer
    uint16_t options[4] = {0, 0, 0, 0};
};

// Leitner boxes, intervals in days. Box 0 is "new / relearning".
inline uint16_t reviewInterval(uint8_t box) {
    static const uint16_t days[8] = {0, 1, 2, 4, 7, 15, 30, 60};
    return days[box > 7 ? 7 : box];
}

class Engine {
public:
    static constexpr uint16_t MaxQueue = 96;
    static constexpr uint16_t MaxWords = 4200;
    static constexpr uint8_t MaxBox = 7;
    static constexpr uint16_t MaxDay = 8191;
    static constexpr uint8_t AutoMode = 0xff;

    void bind(const Word *words, uint16_t count) {
        words_ = words;
        count_ = count > MaxWords ? MaxWords : count;
        clearProgress();
    }
    uint16_t size() const { return count_; }
    // Bounded on purpose: a bad index here used to walk off the word array and
    // the label that received the string never finished measuring it.
    const Word &word(uint16_t index) const
    {
        static const Word empty{};
        if (!words_ || index >= count_) return empty;
        return words_[index];
    }

    void randomize(uint32_t seed) { rng_ = seed ? seed : 0x9e3779b9u; }
    void allowListen(bool value) { listen_ = value; }
    bool listenAllowed() const { return listen_; }

    // ---- progress -------------------------------------------------------
    void clearProgress() {
        if (count_) std::memset(box_, 0, count_ * sizeof(box_[0]));
        planned_ = answered_ = correct_ = 0;
        queue_size_ = 0;
        has_current_ = false;
    }
    // 2 bytes per word: box (3 bits) | due day (13 bits), little endian.
    bool loadProgress(const uint8_t *data, std::size_t size) {
        if (!data || size < progressBytes() || !count_) return false;
        for (uint16_t i = 0; i < count_; ++i) box_[i] = static_cast<uint16_t>(data[i * 2] | (data[i * 2 + 1] << 8));
        return true;
    }
    std::size_t saveProgress(uint8_t *out, std::size_t capacity) const {
        const std::size_t need = progressBytes();
        if (!out || capacity < need) return 0;
        for (uint16_t i = 0; i < count_; ++i) {
            out[i * 2] = static_cast<uint8_t>(box_[i] & 0xff);
            out[i * 2 + 1] = static_cast<uint8_t>(box_[i] >> 8);
        }
        return need;
    }
    std::size_t progressBytes() const { return static_cast<std::size_t>(count_) * 2; }

    uint8_t boxOf(uint16_t i) const { return static_cast<uint8_t>(box_[i] >> 13); }
    uint16_t dueOf(uint16_t i) const { return static_cast<uint16_t>(box_[i] & 0x1fff); }
    bool seen(uint16_t i) const { return box_[i] != 0; }

    uint16_t dueCount(uint16_t today) const {
        uint16_t n = 0;
        for (uint16_t i = 0; i < count_; ++i) if (boxOf(i) > 0 && dueOf(i) <= today) ++n;
        return n;
    }
    uint16_t newCount() const {
        uint16_t n = 0;
        for (uint16_t i = 0; i < count_; ++i) if (box_[i] == 0) ++n;
        return n;
    }
    uint16_t learningCount() const {
        uint16_t n = 0;
        for (uint16_t i = 0; i < count_; ++i) { uint8_t b = boxOf(i); if (b >= 1 && b <= 5) ++n; }
        return n;
    }
    uint16_t masteredCount() const {
        uint16_t n = 0;
        for (uint16_t i = 0; i < count_; ++i) if (boxOf(i) >= 6) ++n;
        return n;
    }
    uint16_t todayCount(uint16_t today) const {
        uint16_t n = 0;
        for (uint16_t i = 0; i < count_; ++i) if (dueOf(i) == today && today != 0) ++n;
        return n;
    }

    // ---- session --------------------------------------------------------
    void beginSession(uint16_t today, uint16_t newLimit, uint16_t reviewLimit) {
        today_ = today;
        queue_size_ = 0;
        answered_ = correct_ = 0;
        has_current_ = false;
        if (!count_) { planned_ = 0; return; }

        uint16_t picked[MaxQueue];
        uint16_t pickedCount = 0;
        // Due words first, oldest due first with random tie-breaking.
        for (uint16_t n = 0; n < reviewLimit; ++n) {
            int32_t chosen = -1;
            uint16_t chosenDue = 0xffff;
            for (uint16_t i = 0; i < count_; ++i) {
                if (!(boxOf(i) > 0 && dueOf(i) <= today)) continue;
                bool already = false;
                for (uint16_t k = 0; k < pickedCount; ++k) if (picked[k] == i) { already = true; break; }
                if (already) continue;
                uint16_t due = dueOf(i);
                if (due < chosenDue || (due == chosenDue && (next() & 1))) { chosen = i; chosenDue = due; }
            }
            if (chosen < 0) break;
            picked[pickedCount++] = static_cast<uint16_t>(chosen);
            if (pickedCount >= MaxQueue) break;
        }
        // New words: pick random unseen entries.
        uint16_t newTaken = 0;
        for (uint16_t tries = 0; tries < newLimit * 40 && newTaken < newLimit; ++tries) {
            uint16_t i = static_cast<uint16_t>(next() % count_);
            if (box_[i] != 0) continue;
            bool already = false;
            for (uint16_t k = 0; k < pickedCount; ++k) if (picked[k] == i) { already = true; break; }
            if (already) continue;
            if (pickedCount >= MaxQueue) break;
            picked[pickedCount++] = i;
            ++newTaken;
        }
        // Shuffle so new and due words interleave.
        for (uint16_t i = pickedCount; i > 1; --i) {
            uint16_t j = static_cast<uint16_t>(next() % i);
            uint16_t t = picked[i - 1]; picked[i - 1] = picked[j]; picked[j] = t;
        }
        for (uint16_t i = 0; i < pickedCount; ++i) push(picked[i], 0);

        // A brand new word gets a second look in the same session, which also
        // gives it a second question type.
        uint16_t firstRound = queue_size_;
        for (uint16_t i = 0; i < firstRound && queue_size_ < MaxQueue; ++i) {
            if (box_[queue_[i].index] == 0) push(queue_[i].index, 0);
        }
        planned_ = queue_size_;
    }

    bool sessionActive() const { return queue_size_ > 0 || has_current_; }
    uint16_t remaining() const { return queue_size_ + (has_current_ ? 1 : 0); }
    uint16_t planned() const { return planned_; }
    uint16_t answered() const { return answered_; }
    uint16_t correct() const { return correct_; }
    uint16_t indexOfCurrent() const { return current_.index; }

    bool nextCard(Card &card) {
        if (!queue_size_) { has_current_ = false; return false; }
        current_ = queue_[0];
        for (uint16_t i = 1; i < queue_size_; ++i) queue_[i - 1] = queue_[i];
        --queue_size_;
        has_current_ = true;
        buildCard(card);
        return true;
    }

    void submit(bool ok) {
        if (!has_current_) return;
        const uint16_t idx = current_.index;
        const uint8_t box = boxOf(idx);
        if (ok) {
            uint8_t next_box = box < MaxBox ? static_cast<uint8_t>(box + 1) : MaxBox;
            setState(idx, next_box, clampDay(today_ + reviewInterval(next_box)));
            ++correct_;
        } else {
            uint8_t next_box = box ? static_cast<uint8_t>(box - 1) : 0;
            setState(idx, next_box, clampDay(today_));
            if (current_.retries < 2 && queue_size_ < MaxQueue) {
                // Bring it back soon, not immediately, and never with the same
                // question type it was just missed on.
                uint8_t nextMode = static_cast<uint8_t>((current_mode_ + 1) % ModeCount);
                if (nextMode == ModeListen && !listen_) nextMode = ModeCnEn;
                const uint16_t at = queue_size_ < 4 ? queue_size_ : 4;
                for (uint16_t i = queue_size_; i > at; --i) queue_[i] = queue_[i - 1];
                queue_[at] = Item{idx, static_cast<uint8_t>(current_.retries + 1), nextMode};
                ++queue_size_;
            }
        }
        ++answered_;
        has_current_ = false;
    }

    void abandonSession() { queue_size_ = 0; has_current_ = false; }

    // Deterministic question type for a box, shifted on retries.
    uint8_t modeFor(uint8_t box, uint8_t retries) const {
        static const uint8_t order[7] = {ModeEnCn, ModeCnEn, ModeSpell, ModeListen, ModeCnEn, ModeSpell, ModeListen};
        uint8_t slot = static_cast<uint8_t>((box > 6 ? 6 : box) + retries);
        if (slot > 6) slot = 6;
        uint8_t mode = order[slot];
        if (mode == ModeListen && !listen_) mode = ModeCnEn;
        return mode;
    }

private:
    struct Item { uint16_t index; uint8_t retries; uint8_t force; };

    void push(uint16_t index, uint8_t retries, uint8_t force = AutoMode) {
        if (queue_size_ >= MaxQueue) return;
        queue_[queue_size_++] = Item{index, retries, force};
    }
    void setState(uint16_t idx, uint8_t box, uint16_t day) {
        box_[idx] = static_cast<uint16_t>((box & 0x7) << 13) | (day & 0x1fff);
    }
    static uint16_t clampDay(uint32_t day) { return static_cast<uint16_t>(day > MaxDay ? MaxDay : day); }

    uint32_t next() {  // xorshift32
        uint32_t x = rng_;
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        rng_ = x ? x : 0x9e3779b9u;
        return rng_;
    }

    uint16_t pickOption(uint16_t answer, const uint16_t *used, uint8_t usedCount) {
        // Prefer a distractor that shares the first letter or a similar shape,
        // so multiple choice is not trivially solvable by length or spelling.
        for (int attempt = 0; attempt < 60; ++attempt) {
            uint16_t cand = static_cast<uint16_t>(next() % count_);
            if (cand == answer) continue;
            bool skip = false;
            for (uint8_t k = 0; k < usedCount; ++k) if (used[k] == cand) { skip = true; break; }
            if (skip) continue;
            if (std::strcmp(words_[cand].cn, words_[answer].cn) == 0) continue;
            if (attempt < 30) {
                const char a = words_[answer].word[0], c = words_[cand].word[0];
                if (a != c) continue;
            }
            return cand;
        }
        // Fall back to any other entry.
        for (uint16_t step = 1; step < count_; ++step) {
            uint16_t cand = static_cast<uint16_t>((answer + step) % count_);
            bool skip = false;
            for (uint8_t k = 0; k < usedCount; ++k) if (used[k] == cand) { skip = true; break; }
            if (!skip) return cand;
        }
        return answer;
    }

    void buildCard(Card &card) {
        card.index = current_.index;
        card.mode = current_.force != AutoMode ? current_.force : modeFor(boxOf(current_.index), current_.retries);
        current_mode_ = card.mode;
        card.choice = card.mode != ModeSpell;
        const uint16_t answerWord = current_.index;
        card.answer = static_cast<uint8_t>(next() % 4);
        uint16_t used[4] = {answerWord, answerWord, answerWord, answerWord};
        for (uint8_t slot = 0; slot < 4; ++slot) {
            if (slot == card.answer) { card.options[slot] = answerWord; continue; }
            uint16_t cand = pickOption(answerWord, used, slot);
            card.options[slot] = cand;
            used[slot] = cand;
        }
    }

    const Word *words_ = nullptr;
    uint16_t count_ = 0;
    uint16_t box_[MaxWords]{};  // box:3 | due day:13 per entry
    uint32_t rng_ = 0x9e3779b9u;
    bool listen_ = true;

    Item queue_[MaxQueue]{};
    uint16_t queue_size_ = 0;
    Item current_{0, 0, AutoMode};
    uint8_t current_mode_ = ModeEnCn;
    bool has_current_ = false;
    uint16_t today_ = 0;
    uint16_t planned_ = 0, answered_ = 0, correct_ = 0;
};

}  // namespace vocab
