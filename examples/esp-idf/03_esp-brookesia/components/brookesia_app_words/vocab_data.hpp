// SPDX-License-Identifier: MIT
#pragma once
#include "vocab_engine.hpp"
#include <cstddef>
#include <cstdint>

namespace vocab {

// Owns one loaded word book. Word strings point into memory owned by the bank.
class Bank {
public:
    ~Bank() { unload(); }
    Bank() = default;
    Bank(const Bank &) = delete;
    Bank &operator=(const Bank &) = delete;

    bool loadBuiltin();                                   // embedded gzip blob
    bool loadText(const char *text, std::size_t len, const char *name);  // downloaded / user file
    bool loadFile(const char *path);
    void unload();

    uint16_t count() const { return count_; }
    const Word *words() const { return words_; }
    const char *name() const { return name_; }
    bool loaded() const { return count_ > 0; }

private:
    bool parseBinary(const uint8_t *blob, std::size_t len);
    void *pool_ = nullptr;
    Word *words_ = nullptr;
    uint16_t count_ = 0;
    char name_[40] = {0};
};

}  // namespace vocab
