#include "device_resources.hpp"
#include "bsp/esp-bsp.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "zlib.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

extern "C" void font_cn_28_bind(const uint8_t *data);
extern "C" void font_cn_32_bind(const uint8_t *data);
namespace device_resources {
namespace {
constexpr const char *Tag = "SdResources";
constexpr const char *Directory = "/sdcard/STUDY/V1";
struct Resource {const char *name; size_t size; uint32_t crc;};
#include "resource_manifest.inc"
static_assert(sizeof(resources)/sizeof(resources[0]) == Count);
bool mounted = false, initialized = false, complete = false;
char paths[Count][64]{};
bool validFile(const char *file, const Resource &r) {
    FILE *f = std::fopen(file, "rb");
    if (!f) return false;
    uint8_t buffer[1024]; size_t total = 0, n; uint32_t crc = 0;
    while ((n = std::fread(buffer, 1, sizeof(buffer), f)) > 0) {
        total += n; crc = crc32(crc, buffer, n);
        if (total > r.size) break;
    }
    const bool ok = !std::ferror(f) && total == r.size && crc == r.crc;
    std::fclose(f); return ok;
}
#ifdef DEVICE_PROVISIONING
struct Seed {const uint8_t *data; size_t size;};
#include "resource_seed.inc"
void *allocate(void *, unsigned count, unsigned size) {
    return heap_caps_calloc(count, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}
void release(void *, void *p) { std::free(p); }
bool install(unsigned index) {
    const auto &r = resources[index];
    if (validFile(paths[index], r)) return true;
    char temp[64]; std::snprintf(temp, sizeof(temp), "%s/R%u.TMP", Directory, index);
    FILE *f = std::fopen(temp, "wb"); if (!f) return false;
    z_stream z{}; z.zalloc = allocate; z.zfree = release;
    if (inflateInit(&z) != Z_OK) {std::fclose(f); return false;}
    z.next_in = const_cast<Bytef *>(seeds[index].data); z.avail_in = seeds[index].size;
    uint8_t buffer[2048]; int rc = Z_OK; bool ok = true;
    do {
        z.next_out = buffer; z.avail_out = sizeof(buffer);
        rc = inflate(&z, Z_NO_FLUSH);
        const size_t n = sizeof(buffer) - z.avail_out;
        if ((rc != Z_OK && rc != Z_STREAM_END) || z.total_out > r.size ||
            std::fwrite(buffer, 1, n, f) != n) {ok = false; break;}
    } while (rc != Z_STREAM_END);
    ok = ok && z.total_out == r.size && z.avail_in == 0;
    inflateEnd(&z);
    if (std::fflush(f) != 0 || fsync(fileno(f)) != 0) ok = false;
    if (std::fclose(f) != 0) ok = false;
    if (!ok || !validFile(temp, r)) {std::remove(temp); return false;}
    // Only replace this version's own asset after the complete temporary file is verified.
    std::remove(paths[index]);
    if (std::rename(temp, paths[index]) != 0) return false;
    ESP_LOGI(Tag, "installed asset %u: %u bytes", index, unsigned(r.size));
    return true;
}
#endif
}
const char *path(Id id) {return id >= 0 && id < Count ? paths[id] : "";}
bool sdReady() {return mounted && complete;}
const char *status() {return complete ? "ready" : mounted ? "assets incomplete" : "not mounted";}
bool init() {
    if (initialized) return complete;
    initialized = true;
    for (unsigned i=0; i<Count; ++i) std::snprintf(paths[i], sizeof(paths[i]), "%s/%s", Directory, resources[i].name);
#ifdef CONFIG_BSP_SD_FORMAT_ON_MOUNT_FAIL
#error SD card auto-format must remain disabled
#endif
    const esp_err_t err = bsp_sdcard_mount();
    if (err != ESP_OK) {ESP_LOGW(Tag, "mount failed: %s; card was not formatted", esp_err_to_name(err)); return false;}
    mounted = true;
    const auto capacityMiB = static_cast<unsigned long long>(bsp_sdcard->csd.capacity) * bsp_sdcard->csd.sector_size / (1024*1024);
    ESP_LOGI(Tag, "mounted: %llu MiB", capacityMiB);
#ifdef DEVICE_PROVISIONING
    mkdir("/sdcard/STUDY", 0775); mkdir(Directory, 0775);
#endif
    complete = true;
    for (unsigned i=0; i<Count; ++i) {
#ifdef DEVICE_PROVISIONING
        bool ok = install(i);
#else
        bool ok = validFile(paths[i], resources[i]);
#endif
        ESP_LOGI(Tag, "asset %u verified=%d", i, ok);
        complete = complete && ok;
    }
    ESP_LOGI(Tag, "resources ready=%d", complete);
    return complete;
}
uint8_t *load(Id id, size_t *size) {
    if (size) *size = 0;
    if (!mounted || id < 0 || id >= Count) return nullptr;
    const auto &r = resources[id];
    FILE *f = std::fopen(paths[id], "rb"); if (!f) return nullptr;
    auto *data = static_cast<uint8_t *>(heap_caps_malloc(r.size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    bool ok = data && std::fread(data, 1, r.size, f) == r.size && std::fgetc(f) == EOF && !std::ferror(f);
    std::fclose(f);
    if (ok) ok = crc32(0, data, r.size) == r.crc;
    if (!ok) {std::free(data); return nullptr;}
    if (size) *size = r.size;
    return data;
}
bool loadFonts() {
    static uint8_t *font28 = nullptr, *font32 = nullptr;
    if (!font28) font28 = load(Font28, nullptr);
    if (!font32) font32 = load(Font32, nullptr);
    font_cn_28_bind(font28); font_cn_32_bind(font32);
    ESP_LOGI(Tag, "SD fonts loaded: 28=%d 32=%d", font28 != nullptr, font32 != nullptr);
    return font28 && font32;
}
}
