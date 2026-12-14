"""Create bounded, valid-zlib fixtures that must fall back due to excess fields."""
from pathlib import Path
import struct
import sys
import zlib

root = Path(__file__).resolve().parents[2]
blob = (root / 'examples/esp-idf/03_esp-brookesia/components/brookesia_app_science/data/science.sci').read_bytes()
magic, version, count, total, dc, dr = struct.unpack_from('<4sIIIII', blob)
dict_offset = 24 + count*12
packed_dict = blob[dict_offset:dict_offset+dc]
dictionary = zlib.decompress(packed_dict)
records = []
for i in range(count):
    offset, packed, raw = struct.unpack_from('<III', blob, 24+i*12)
    decoder = zlib.decompressobj(zdict=dictionary)
    records.append(decoder.decompress(blob[offset:offset+packed]) + decoder.flush())


def write(name, record, replacement):
    changed = records.copy()
    changed[record] = replacement
    index, packed_records = [], []
    offset = dict_offset + dc
    for raw in changed:
        encoder = zlib.compressobj(9, zdict=dictionary)
        packed = encoder.compress(raw) + encoder.flush()
        index.append(struct.pack('<III', offset, len(packed), len(raw)))
        packed_records.append(packed)
        offset += len(packed)
    result = struct.pack('<4sIIIII', magic, version, count, offset, dc, dr)
    result += b''.join(index) + packed_dict + b''.join(packed_records)
    (destination / name).write_bytes(result)


destination = Path(sys.argv[1]).resolve()
destination.mkdir(parents=True, exist_ok=True)
write('excess-fields.sci', 0, b'x\x1f'*1000 + b'x')
fields = records[36].split(b'\x1f')
fields[3] = b'header\x1e' + b'\x1e'.join([b'entry']*257)
write('excess-items.sci', 36, b'\x1f'.join(fields))
print('Wrote two malformed SCI2 fixtures with valid compression')
