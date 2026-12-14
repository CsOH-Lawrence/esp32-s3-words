// SPDX-License-Identifier: MIT
#include "vocab_data.hpp"
#include "device_resources.hpp"

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <new>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "zlib.h"

namespace vocab {
namespace {
constexpr const char *Tag = "VocabData";
constexpr uint16_t HeaderSize = 16;
constexpr uint8_t FieldCount = 5;

extern "C" {
extern const uint8_t wordbank_vwb_gz_start[] asm("_binary_wordbank_vwb_gz_start");
extern const uint8_t wordbank_vwb_gz_end[] asm("_binary_wordbank_vwb_gz_end");
}

void *psramAlloc(std::size_t size) {
    void *p = heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!p) p = heap_caps_malloc(size, MALLOC_CAP_8BIT);
    return p;
}

// gzip -> raw bytes. Uses the ISIZE trailer so the buffer is allocated once.
uint8_t *gunzip(const uint8_t *data, std::size_t len, std::size_t *outLen) {
    if (len < 18) return nullptr;
    const uint32_t isize = static_cast<uint32_t>(data[len - 4]) | (static_cast<uint32_t>(data[len - 3]) << 8) |
                           (static_cast<uint32_t>(data[len - 2]) << 16) | (static_cast<uint32_t>(data[len - 1]) << 24);
    if (isize == 0 || isize > 6u * 1024u * 1024u) return nullptr;
    auto *out = static_cast<uint8_t *>(psramAlloc(isize));
    if (!out) return nullptr;
    z_stream stream{};
    stream.next_in = const_cast<Bytef *>(data);
    stream.avail_in = static_cast<uInt>(len);
    stream.next_out = out;
    stream.avail_out = isize;
    if (inflateInit2(&stream, 15 + 32) != Z_OK) { free(out); return nullptr; }
    const int rc = inflate(&stream, Z_FINISH);
    inflateEnd(&stream);
    if (rc != Z_STREAM_END) { free(out); return nullptr; }
    *outLen = stream.total_out;
    return out;
}

char *copyTrimmed(char *dst, std::size_t cap, const char *begin, const char *end) {
    while (begin < end && (*begin == ' ' || *begin == '\t' || *begin == '\r')) ++begin;
    while (end > begin && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r')) --end;
    std::size_t n = static_cast<std::size_t>(end - begin);
    if (n > cap - 1) n = cap - 1;
    std::memcpy(dst, begin, n);
    dst[n] = 0;
    return dst + n + 1;
}
}  // namespace

void Bank::unload() {
    if (pool_) { free(pool_); pool_ = nullptr; }
    if (words_) { free(words_); words_ = nullptr; }
    count_ = 0;
    name_[0] = 0;
}

bool Bank::parseBinary(const uint8_t *blob, std::size_t len) {
    if (len < HeaderSize || std::memcmp(blob, "VWB2", 4) != 0) return false;
    const uint16_t count = static_cast<uint16_t>(blob[4] | (blob[5] << 8));
    const uint8_t stride = blob[6];
    const uint32_t poolLen = static_cast<uint32_t>(blob[8]) | (static_cast<uint32_t>(blob[9]) << 8) |
                             (static_cast<uint32_t>(blob[10]) << 16) | (static_cast<uint32_t>(blob[11]) << 24);
    const uint32_t crc = static_cast<uint32_t>(blob[12]) | (static_cast<uint32_t>(blob[13]) << 8) |
                         (static_cast<uint32_t>(blob[14]) << 16) | (static_cast<uint32_t>(blob[15]) << 24);
    if (stride != FieldCount || count == 0 || count > Engine::MaxWords) return false;
    const std::size_t indexBytes = static_cast<std::size_t>(count) * FieldCount * 4;
    if (HeaderSize + indexBytes + poolLen > len) return false;
    const uint8_t *pool = blob + HeaderSize + indexBytes;
    if (crc32(0, pool, poolLen) != crc) {
        ESP_LOGW(Tag, "word bank crc mismatch");
        return false;
    }
    auto *words = static_cast<Word *>(psramAlloc(sizeof(Word) * count));
    if (!words) return false;
    for (uint16_t i = 0; i < count; ++i) {
        const uint32_t *offsets = reinterpret_cast<const uint32_t *>(blob + HeaderSize + i * FieldCount * 4);
        const char *fields[FieldCount];
        for (uint8_t f = 0; f < FieldCount; ++f) {
            fields[f] = (offsets[f] < poolLen) ? reinterpret_cast<const char *>(pool + offsets[f]) : "";
        }
        words[i] = Word{fields[0], fields[1], fields[2], fields[3], fields[4]};
    }
    pool_ = const_cast<uint8_t *>(blob);
    words_ = words;
    count_ = count;
    std::snprintf(name_, sizeof(name_), "高考 3500");
    return true;
}

bool Bank::loadBuiltin() {
    unload();
    size_t sdSize = 0, sdRawSize = 0;
    if (auto *packed = device_resources::load(device_resources::Words, &sdSize)) {
        auto *raw = gunzip(packed, sdSize, &sdRawSize);
        free(packed);
        if (raw && parseBinary(raw, sdRawSize)) {
            ESP_LOGI(Tag, "SD bank: %u words, %u bytes", count_, unsigned(sdRawSize));
            return true;
        }
        free(raw);
    }
    const auto size = static_cast<std::size_t>(wordbank_vwb_gz_end - wordbank_vwb_gz_start);
    std::size_t rawLen = 0;
    uint8_t *raw = gunzip(wordbank_vwb_gz_start, size, &rawLen);
    if (!raw) { ESP_LOGE(Tag, "inflate builtin bank failed"); return false; }
    if (!parseBinary(raw, rawLen)) { free(raw); return false; }
    ESP_LOGI(Tag, "builtin bank: %u words, %u bytes", count_, static_cast<unsigned>(rawLen));
    return true;
}

bool Bank::loadText(const char *text, std::size_t len, const char *name) {
    unload();
    if (!text || len < 8) return false;
    if (len > 3 && static_cast<uint8_t>(text[0]) == 0xEF && static_cast<uint8_t>(text[1]) == 0xBB &&
        static_cast<uint8_t>(text[2]) == 0xBF) {
        text += 3;  // skip the UTF-8 BOM that Windows editors like to add
        len -= 3;
    }
    // Two passes: count entries, then fill. Accepts "word|ipa|cn|ex|cn" lines
    // and the classic three-line "word / [ipa] / meaning" layout.
    const char *end = text + len;
    const char *p = text;
    char bookName[40] = {0};
    uint16_t count = 0;
    bool pipeFormat = false;
    // First pass: detect format and count.
    bool sawContent = false;
    while (p < end) {
        const char *lineEnd = static_cast<const char *>(std::memchr(p, '\n', end - p));
        if (!lineEnd) lineEnd = end;
        if (!sawContent && p < lineEnd) {
            if (*p == '#') {
                if (std::strncmp(p, "#name=", 6) == 0 && lineEnd - p > 6) {
                    std::snprintf(bookName, sizeof(bookName), "%.*s", static_cast<int>(lineEnd - p - 6), p + 6);
                }
            } else {
                sawContent = true;
                pipeFormat = std::memchr(p, '|', lineEnd - p) != nullptr;
            }
        }
        p = lineEnd + 1;
    }
    if (pipeFormat) {
        p = text;
        while (p < end) {
            const char *lineEnd = static_cast<const char *>(std::memchr(p, '\n', end - p));
            if (!lineEnd) lineEnd = end;
            if (p < lineEnd && *p != '#' && std::memchr(p, '|', lineEnd - p)) ++count;
            p = lineEnd + 1;
        }
    } else {
        p = text;
        while (p < end) {
            const char *lineEnd = static_cast<const char *>(std::memchr(p, '\n', end - p));
            if (!lineEnd) lineEnd = end;
            if (p < lineEnd && *p != '#') {
                // A word line is the one followed by a "[ipa]" line.
                const char *next = lineEnd + 1;
                if (next < end && *next == '[') ++count;
            }
            p = lineEnd + 1;
        }
    }
    if (!count) return false;
    if (count > Engine::MaxWords) count = Engine::MaxWords;

    auto *words = static_cast<Word *>(psramAlloc(sizeof(Word) * count));
    auto *arena = static_cast<char *>(psramAlloc(len + static_cast<std::size_t>(count) * 8 + 64));
    if (!words || !arena) { free(words); free(arena); return false; }
    char *cursor = arena;
    char *arenaEnd = arena + len + static_cast<std::size_t>(count) * 8 + 64;
    uint16_t filled = 0;

    auto push = [&](const char *w, const char *ipa, const char *cn, const char *ex, const char *excn) {
        if (filled >= count) return;
        const std::size_t need = std::strlen(w) + std::strlen(ipa) + std::strlen(cn) + std::strlen(ex) + std::strlen(excn) + 5;
        if (cursor + need > arenaEnd) return;
        char *a = cursor; cursor += std::strlen(w) + 1; std::strcpy(a, w);
        char *b = cursor; cursor += std::strlen(ipa) + 1; std::strcpy(b, ipa);
        char *c = cursor; cursor += std::strlen(cn) + 1; std::strcpy(c, cn);
        char *d = cursor; cursor += std::strlen(ex) + 1; std::strcpy(d, ex);
        char *e = cursor; cursor += std::strlen(excn) + 1; std::strcpy(e, excn);
        words[filled++] = Word{a, b, c, d, e};
    };

    if (pipeFormat) {
        p = text;
        while (p < end && filled < count) {
            const char *lineEnd = static_cast<const char *>(std::memchr(p, '\n', end - p));
            if (!lineEnd) lineEnd = end;
            if (p < lineEnd && *p != '#') {
                const char *bar[4];
                int bars = 0;
                for (const char *q = p; q < lineEnd && bars < 4; ++q) if (*q == '|') bar[bars++] = q;
                if (bars >= 2) {
                    char w[96], ipa[96], cn[256], ex[256], excn[192];
                    copyTrimmed(w, sizeof(w), p, bar[0]);
                    copyTrimmed(ipa, sizeof(ipa), bar[0] + 1, bar[1]);
                    const char *cnEnd = bars >= 3 ? bar[2] : lineEnd;
                    copyTrimmed(cn, sizeof(cn), bar[1] + 1, cnEnd);
                    if (bars >= 3) copyTrimmed(ex, sizeof(ex), bar[2] + 1, bars >= 4 ? bar[3] : lineEnd);
                    else ex[0] = 0;
                    if (bars >= 4) copyTrimmed(excn, sizeof(excn), bar[3] + 1, lineEnd);
                    else excn[0] = 0;
                    if (w[0] && cn[0]) push(w, ipa, cn, ex, excn);
                }
            }
            p = lineEnd + 1;
        }
    } else {
        p = text;
        while (p < end && filled < count) {
            const char *lineEnd = static_cast<const char *>(std::memchr(p, '\n', end - p));
            if (!lineEnd) lineEnd = end;
            const char *next = lineEnd + 1;
            if (p < lineEnd && *p != '#' && next < end && *next == '[') {
                char w[96], ipa[96], cn[256];
                copyTrimmed(w, sizeof(w), p, lineEnd);
                const char *ipaEnd = static_cast<const char *>(std::memchr(next, '\n', end - next));
                if (!ipaEnd) ipaEnd = end;
                copyTrimmed(ipa, sizeof(ipa), next, ipaEnd);
                const char *meaning = ipaEnd + 1;
                const char *meaningEnd = static_cast<const char *>(std::memchr(meaning, '\n', end - meaning));
                if (!meaningEnd) meaningEnd = end;
                copyTrimmed(cn, sizeof(cn), meaning, meaningEnd);
                if (w[0] && cn[0]) push(w, ipa, cn, "", "");
                p = meaningEnd + 1;
                continue;
            }
            p = lineEnd + 1;
        }
    }
    if (!filled) { free(words); free(arena); return false; }
    pool_ = arena;
    words_ = words;
    count_ = filled;
    std::snprintf(name_, sizeof(name_), "%s", bookName[0] ? bookName : (name ? name : "自定义词库"));
    ESP_LOGI(Tag, "text bank '%s': %u words", name_, count_);
    return true;
}

bool Bank::loadFile(const char *path) {
    FILE *f = std::fopen(path, "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    const long size = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (size <= 0 || size > 4 * 1024 * 1024) { std::fclose(f); return false; }
    auto *buf = static_cast<char *>(psramAlloc(static_cast<std::size_t>(size) + 1));
    if (!buf) { std::fclose(f); return false; }
    const std::size_t got = std::fread(buf, 1, static_cast<std::size_t>(size), f);
    std::fclose(f);
    buf[got] = 0;
    const char *base = std::strrchr(path, '/');
    const bool ok = loadText(buf, got, base ? base + 1 : path);
    free(buf);
    return ok;
}

}  // namespace vocab
