#pragma once
#include "minimp3.h"
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <algorithm>
namespace music {
// Caller owns the workspace and serializes access to minimp3's shared scratch buffer.
struct Stream {
    mp3dec_t decoder{};
    uint8_t bytes[16384];
    int16_t frame[MINIMP3_MAX_SAMPLES_PER_FRAME], output[4096];
    template <class Ready, class Write> bool decode(FILE *file, Ready ready, Write write) {
        mp3dec_init(&decoder);
        unsigned phase = 0;
        int32_t sum = 0;
        unsigned mixed = 0;
        size_t begin = 0, end = 0;
        bool eof = false, played = false;
        if (fread(bytes, 1, 10, file) != 10)
            return false;
        if (!memcmp(bytes, "ID3", 3)) {
            long size = 0;
            for (int i = 6; i < 10; i++) {
                if (bytes[i] & 128)
                    return false;
                size = size * 128 + bytes[i];
            }
            if (fseek(file, size, SEEK_CUR))
                return false;
        } else
            rewind(file);
        while (ready()) {
            if (!eof && end - begin < 8192) {
                if (begin)
                    memmove(bytes, bytes + begin, end - begin);
                end -= begin;
                begin = 0;
                size_t n = fread(bytes + end, 1, sizeof(bytes) - end, file);
                if (ferror(file))
                    return false;
                end += n;
                eof = feof(file) || !n;
            }
            if (end - begin < 4)
                break;
            mp3dec_frame_info_t info{};
            int count = mp3dec_decode_frame(&decoder, bytes + begin, int(end - begin), frame, &info);
            if (info.frame_bytes <= 0)
                break;
            begin += info.frame_bytes;
            if (!count || info.hz < 8000 || info.hz > 48000 || info.channels < 1 || info.channels > 2)
                continue;
            size_t n = 0;
            for (int i = 0; i < count; i++) {
                int val = frame[i * info.channels];
                if (info.channels == 2)
                    val = (val + frame[i * 2 + 1]) / 2;
                // Average the source samples in each output interval before downsampling.
                sum += val;
                ++mixed;
                phase += 22050;
                while (phase >= unsigned(info.hz)) {
                    output[n++] = int16_t(mixed ? sum / int(mixed) : val);
                    sum = 0;
                    mixed = 0;
                    phase -= info.hz;
                }
            }
            if (n && !write(output, n))
                return false;
            played |= n > 0;
        }
        return played;
    }
};
} // namespace music
