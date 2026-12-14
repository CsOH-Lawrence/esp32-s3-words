#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"
#undef MINIMP3_IMPLEMENTATION
#include "music_stream.hpp"
#include <cassert>
#include <memory>
int main(int argc, char **argv) {
    assert(argc == 2);
    auto stream = std::make_unique<music::Stream>();
    auto src = fopen(argv[1], "rb");
    assert(src);
    auto f = tmpfile();
    assert(f);
    unsigned char header[10] = {'I', 'D', '3', 3, 0, 0, 0, 2, 0, 0};
    fwrite(header, 1, 10, f);
    for (int i = 0; i < 32768; i++)
        fputc(0, f);
    for (int i = 0; i < 16; i++) {
        rewind(src);
        for (int c; (c = fgetc(src)) != EOF;)
            fputc(c, f);
    }
    fclose(src);
    rewind(f);
    size_t total = 0;
    bool audible = false;
    auto sink = [&](int16_t *p, size_t n) {
        assert(n <= 4096);
        for (size_t i = 0; i < n; i++)
            audible |= p[i] != 0;
        total += n;
        return true;
    };
    assert(stream->decode(f, [] { return true; }, sink));
    assert(total > 22050 * 12 && audible);
    printf("streamed %.1f s of nonempty PCM\n", total / 22050.);
    rewind(f);
    total = 0;
    assert(stream->decode(f, [&] { return total < 22050; }, sink));
    assert(total >= 22050 && total < 26146);
    rewind(f);
    assert(!stream->decode(f, [] { return true; }, [](int16_t *, size_t) { return false; }));
    fclose(f);
    auto bad = tmpfile();
    assert(bad);
    fputs("not an audio file", bad);
    rewind(bad);
    assert(!stream->decode(bad, [] { return true; }, sink));
    fclose(bad);
    puts("PASS: long stream, ID3, cancellation, write failure and invalid input");
}
