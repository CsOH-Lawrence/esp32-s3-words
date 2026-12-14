# SD resource generation

Run `.tools/python55/Scripts/python.exe tools/storage/build_resources.py` from the repository root. It extracts the original uncompressed LVGL 4bpp glyph pixels without changing them, checks every glyph's bitmap bounds, and writes the files under `components/device_resources/data`.

Resource order is fixed: `CN28.BIN`, `CN32.BIN`, `WORDS.GZ`, `SCIENCE.SCI`. All names fit FAT 8.3 naming. `resource_manifest.inc` contains the exact size and CRC32. `resource_seed.inc` is the zlib migration payload and is intended only for the provisioning firmware. `data/manifest.json` additionally records SHA256 for computer-side verification.

The chemistry expansion uses SCI2 data with paginated text fields. After editing the chemistry JSON sources, run `tools/science/build_data.py`, `node tools/science/font.js`, and this resource generator in that order. Deploy the provisioning build and verify all four files, then deploy the normal desktop build. Unchanged resources are verified and skipped; only the changed science file needs replacement. Never format the card. An older SCI1 reader rejects SCI2 and falls back to its embedded data.

The generated `fonts/font_cn_28_sd.c` and `font_cn_32_sd.c` retain the original Unicode maps and metrics. Their public names remain `font_cn_28` and `font_cn_32`; call `font_cn_28_bind(bytes)` / `font_cn_32_bind(bytes)` only after checking the exact manifest size and CRC. Keep those bytes alive while the fonts are used. Bind before app construction and do not rebind while rendering. A NULL binding safely falls back to the small embedded `font_cn_24`.

The original font sources stay unchanged for desktop comparisons. Do not compile both original and SD versions with the same public symbols into one firmware.

`tools/storage/test_fonts.cmd` uses the existing native LVGL library in `desktop/build/words-ui/build-large` and the ARM64 Visual Studio toolchain. It compiles the originals with renamed symbols, binds the generated files, and compares all 5,772 supported glyphs' metrics and LVGL-decoded A8 pixels. It also checks that unbound fonts resolve ASCII through the embedded fallback. The generator separately checks all 5,774 glyph descriptors including reserved entries, file sizes, CRC32 and zlib round trips.
