from pathlib import Path
import struct, hashlib
b=Path('build/MC8_Native_OS_X.iso').read_bytes(); k=Path('build/offline.bin').read_bytes(); boot=Path('build/boot.bin').read_bytes(); B=2048
assert len(b)==57*B
assert b[16*B:16*B+7]==b'\x01CD001\x01'
assert b[17*B:17*B+7]==b'\x00CD001\x01'
assert b[18*B:18*B+7]==b'\xffCD001\x01'
c=b[23*B:24*B]; assert sum(struct.unpack('<16H',c[:32]))%65536==0 and c[30:32]==b'\x55\xaa' and c[32]==0x88
assert struct.unpack_from('<I',c,40)[0]==24
assert struct.unpack_from('<H',c,38)[0]==4
assert b[24*B:24*B+len(boot)]==boot
assert b[25*B:25*B+len(k)]==k
assert len(k)<=32*B
print('PASS ISO descriptors, boot catalog, boot and kernel payloads, size bounds')
print('ISO SHA256:',hashlib.sha256(b).hexdigest())
