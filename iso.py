from pathlib import Path
import struct as s
B=2048
boot=Path('build/boot.bin').read_bytes(); kernel=Path('build/offline.bin').read_bytes()
assert len(boot)<=B and len(kernel)<=32*B
N=57; img=bytearray(N*B)
def both(n,k):return n.to_bytes(k,'little')+n.to_bytes(k,'big')
def put(l,data):img[l*B:l*B+len(data)]=data
def rec(l,n,name,flags=0):
 r=bytearray(33+len(name)+(len(name)%2==0));r[0]=len(r);r[2:10]=both(l,4);r[10:18]=both(n,4);r[18:25]=bytes([126,12,10,0,0,0,0]);r[25]=flags;r[28:32]=both(1,2);r[32]=len(name);r[33:33+len(name)]=name;return r
p=bytearray(B);p[:7]=b'\x01CD001\x01';p[8:40]=b'MC8'.ljust(32);p[40:72]=b'MC8_Native_OS_X'.ljust(32);p[80:88]=both(N,4);p[120:124]=both(1,2);p[124:128]=both(1,2);p[128:132]=both(B,2);p[132:140]=both(10,4);p[140:144]=s.pack('<I',20);p[148:152]=s.pack('>I',21);p[156:190]=rec(22,B,b'\0',2);p[881]=1;put(16,p)
r=bytearray(B);r[:7]=b'\x00CD001\x01';r[7:39]=b'EL TORITO SPECIFICATION'.ljust(32,b'\0');r[71:75]=s.pack('<I',23);put(17,r);put(18,b'\xffCD001\x01')
put(20,b'\x01\x00'+s.pack('<IH',22,1)+b'\0\0');put(21,b'\x01\x00'+s.pack('>IH',22,1)+b'\0\0')
put(22,rec(22,B,b'\0',2)+rec(22,B,b'\1',2)+rec(24,33*B,b'BOOT.IMG;1'))
c=bytearray(B);c[0]=1;c[30:32]=b'\x55\xaa';c[28:30]=s.pack('<H',(-sum(s.unpack('<16H',c[:32])))&65535);c[32]=0x88;c[34:36]=s.pack('<H',0x1000);c[38:40]=s.pack('<H',4);c[40:44]=s.pack('<I',24);put(23,c);put(24,boot);put(25,kernel)
assert sum(s.unpack('<16H',c[:32]))%65536==0
Path('build/MC8_Native_OS_X.iso').write_bytes(img)
