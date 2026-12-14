#pragma once
#include <cstddef>
#include <cstdint>
namespace device_resources {
enum Id { Font28, Font32, Words, Science, Count };
// Mount only: never formats the card. Provisioning builds install versioned assets.
bool init();
bool sdReady();
const char *status();
const char *path(Id id);
// Caller owns returned PSRAM buffer. Exact length and CRC are checked.
uint8_t *load(Id id, size_t *size);
bool loadFonts();
}
