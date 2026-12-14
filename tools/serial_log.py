"""Dump the USB serial log of the board for a while (no flashing)."""
import sys
import time

import serial

port = sys.argv[1] if len(sys.argv) > 1 else "COM4"
seconds = float(sys.argv[2]) if len(sys.argv) > 2 else 40.0
out_path = sys.argv[3] if len(sys.argv) > 3 else None
reset = "--reset" in sys.argv

ser = serial.Serial(port, 115200, timeout=0.2)
if reset:
    # USB-Serial/JTAG: RTS drives EN, DTR drives IO0. Pulse EN only.
    ser.setDTR(False)
    ser.setRTS(True)
    time.sleep(0.15)
    ser.setRTS(False)
    time.sleep(0.05)

buffer = bytearray()
deadline = time.time() + seconds
while time.time() < deadline:
    chunk = ser.read(4096)
    if chunk:
        buffer.extend(chunk)
        sys.stdout.write(chunk.decode("utf-8", "replace"))
        sys.stdout.flush()
ser.close()

if out_path:
    with open(out_path, "wb") as handle:
        handle.write(buffer)
print(f"\n[serial] {len(buffer)} bytes captured")
