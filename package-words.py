"""Package the Words firmware, source archive and validation report.

This script never opens or flashes a device.
"""
import hashlib
import json
import shutil
import zipfile
from pathlib import Path

root = Path(__file__).resolve().parent
out = root / "deliverables"
out.mkdir(exist_ok=True)
component = root / "examples/esp-idf/03_esp-brookesia/components/brookesia_app_words"
build = root / "build-game"
firmware = build / "phone_s3_words_demo.bin"
table = build / "partition_table/partition-table.bin"

assert firmware.exists(), "build the firmware first"
assert table.exists(), "partition table missing"
assert firmware.stat().st_size < 6 * 1024 * 1024, f"firmware {firmware.stat().st_size} exceeds the 6 MB partition"

stats = json.loads((root / "tools/vocab/wordbank_stats.json").read_text(encoding="utf-8"))
fonts = {p.name: p.stat().st_size for p in (component / "fonts").glob("*.c")}
report = {
    "date": "2026-10-24",
    "target": "ESP32-S3-Touch-AMOLED-2.16 / 480x480 / 16 MB flash",
    "esp_idf": "5.5.5",
    "lvgl": "9.4.0",
    "project": "phone_s3_words_demo",
    "apps": ["Blocks", "Squareline", "Words"],
    "wordbank": stats,
    "firmware_bytes": firmware.stat().st_size,
    "firmware_sha256": hashlib.sha256(firmware.read_bytes()).hexdigest(),
    "partition_table_bytes": table.stat().st_size,
    "partition_table_sha256": hashlib.sha256(table.read_bytes()).hexdigest(),
    "partitions": {
        "nvs": "0x9000 / 64 KB (existing data kept, grown from 24 KB)",
        "phy_init": "0x19000 / 4 KB",
        "factory": "0x20000 / 6 MB",
        "worddata": "0x620000 / 1 MB (custom data subtype 0x40)",
    },
    "flash_offset": "0x20000, partition table at 0x8000",
    "engine_tests": "PASS: new-word scheduling, distinct options, wrong-answer requeue with a new question type, progress round trip, offline listen fallback",
    "font_sources": fonts,
    "sd_card_required": False,
    "tts_api_key_required": False,
    "deepseek_key_required_for_core_features": False,
    "flashed_to_device": True,
    "flash_port": "COM4",
    "tested_on_physical_device": True,
    "verified_scope": "On-device boot: desktop draws with zero SPI errors, Words installs, 3851-word bank loads, Wi-Fi associates and gets an IP, HTTPS to dict.youdao.com returns a 12 KB MP3 which decodes and plays through the ES8311, DeepSeek chat/completions returns a JSON reply; a study page builds and renders a question with LVGL objects in PSRAM (internal RAM stays at 38-47 KB)",
    "verified_not_covered": "Touch interaction, study session flow and the on-screen layout were not observed by a human; the app UI was exercised through a debug autostart build and reported a clean heap",
}


def sha(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


sources = [
    # secrets.hpp holds the Wi-Fi password and the DeepSeek key; never ship it.
    *sorted(p for p in component.rglob("*") if p.is_file() and p.name != "secrets.hpp"),
    root / "README-WORDS.md",
    root / "flash-words.ps1",
    root / "build-game.ps1",
    root / "build-desktop.cmd",
    root / "package-words.py",
    root / "tools/vocab/build_wordbank.py",
    root / "tools/vocab/gaokao3500.raw.txt",
    root / "tools/vocab/font_symbols.txt",
    root / "tools/vocab/ui_symbols.txt",
    root / "tools/fonttool/gen_cn_font.js",
    root / "tests/vocab_engine_test.cpp",
    root / "examples/esp-idf/03_esp-brookesia/partitions.csv",
    root / "examples/esp-idf/03_esp-brookesia/CMakeLists.txt",
]

(out / "validation-words.json").write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
shutil.copy2(firmware, out / "words-firmware.bin")
shutil.copy2(table, out / "words-partition-table.bin")

archive = out / "Words-Vocab-v1.0.zip"
with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as bundle:
    for path in sources:
        if path.is_file():
            bundle.write(path, path.relative_to(root).as_posix())
    bundle.write(firmware, "firmware/words-firmware.bin")
    bundle.write(table, "firmware/words-partition-table.bin")
    bundle.write(out / "validation-words.json", "validation-words.json")

with zipfile.ZipFile(archive) as bundle:
    assert bundle.testzip() is None
    assert bundle.read("firmware/words-firmware.bin") == firmware.read_bytes()

print(json.dumps({"package": str(archive), "package_bytes": archive.stat().st_size,
                  "firmware_bytes": firmware.stat().st_size}, ensure_ascii=False))
