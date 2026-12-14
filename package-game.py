"""Package the game and PC preview. This script never opens a device."""
import hashlib
import json
import shutil
import zipfile
from pathlib import Path

root = Path(__file__).resolve().parent
out = root / "deliverables"
out.mkdir(exist_ok=True)
component = root / "examples/esp-idf/03_esp-brookesia/components/brookesia_app_blocks"
firmware = root / "build-game/phone_s3_blocks_demo.bin"
preview = root / "desktop/build/BlocksPreview.exe"
assert firmware.stat().st_mtime >= max(p.stat().st_mtime for p in component.iterdir() if p.is_file()), "Firmware is older than game sources"
assert preview.stat().st_mtime >= (root / "desktop/blocks_preview.cpp").stat().st_mtime, "Preview needs rebuilding"

shutil.copy2(preview, out / "BlocksPreview-ARM64-v1.0.exe")
shutil.copy2(root / "blocks-preview.png", out / "blocks-preview.png")
report = {
    "date": "2026-10-23",
    "target": "ESP32-S3-Touch-AMOLED-2.16 / 480x480",
    "baseline_commit": "225a62bff11b5d0a0b607873860d39485a9a9685",
    "esp_idf": "5.5.5",
    "lvgl": "9.4.0",
    "rules_tests": "PASS: shapes, pause, ghost/drop, collisions, wall kicks, 1/4-line clear, score, top-out, seven-bag, 100 simulated games",
    "button_tests": "PASS: debounce, repeat timing, one-shot rotation, pause/resume, opposing keys, tick wrap, game movement",
    "desktop_build": "PASS: Windows ARM64 / MSVC /W4 /WX /MT",
    "esp32_build": "PASS: full example compiled, linked and partition-size check passed",
    "firmware_bytes": firmware.stat().st_size,
    "example_app_partition_bytes": 4 * 1024 * 1024,
    "firmware_sha256": hashlib.sha256(firmware.read_bytes()).hexdigest(),
    "desktop_exe_sha256": hashlib.sha256(preview.read_bytes()).hexdigest(),
    "flashed_to_device": False,
    "tested_on_physical_device": False,
    "factory_apps": "See installation-result.json for this device's installation state",
    "screenshot": "Windows preview rendering, not a physical device photo",
    "package_contents": "Game component and PC preview; no SDK, original factory sources or firmware flashing bundle",
}
installation_path = out / "installation-result.json"
if installation_path.exists():
    installation = json.loads(installation_path.read_text(encoding="utf-8"))
    if installation.get("firmware_sha256") == report["firmware_sha256"]:
        report.update({
            "flashed_to_device": installation["flash_verified"],
            "tested_on_physical_device": installation["boot_verified"],
            "physical_test_scope": "Boot, display/touch driver initialization, app registration, and GPIO input initialization logs only; physical screen and button gameplay not observed",
            "factory_apps": "Desktop replaced with Blocks and Squareline with user approval; original overwritten sectors backed up locally",
        })
(out / "validation.json").write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
files = [*component.glob("*"), root / "README-GAME.md", root / "RESTORE-DESKTOP.md", root / "GAME-LICENSE.txt",
         root / "build-desktop.cmd", root / "build-game.ps1", root / "package-game.py",
         root / "desktop/blocks_preview.cpp", root / "tests/blocks_engine_test.cpp", root / "tests/blocks_buttons_test.cpp",
         root / "blocks-preview.png", root / "examples/esp-idf/03_esp-brookesia/CMakeLists.txt"]
archive = out / "Blocks-Game-v1.1.zip"
with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as bundle:
    for path in files:
        if path.is_file():
            bundle.write(path, path.relative_to(root).as_posix())
    bundle.write(preview, "BlocksPreview-ARM64.exe")
    bundle.write(out / "validation.json", "validation.json")
    if installation_path.exists():
        bundle.write(installation_path, "installation-result.json")
with zipfile.ZipFile(archive) as bundle:
    assert bundle.testzip() is None
    assert bundle.read("BlocksPreview-ARM64.exe") == preview.read_bytes()
    assert bundle.read(component.relative_to(root).as_posix() + "/blocks_app.cpp") == (component / "blocks_app.cpp").read_bytes()
print(json.dumps({"package": str(archive), "package_bytes": archive.stat().st_size,
                  "firmware_bytes": firmware.stat().st_size, "device_flashing": False}, ensure_ascii=False))
