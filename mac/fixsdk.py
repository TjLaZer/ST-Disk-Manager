# Marks the program as built for the macOS 12 look, so newer systems do not restyle its window.
import struct,sys
b=bytearray(open(sys.argv[1],'rb').read()); n=struct.unpack_from('<I',b,16)[0]; p=32; ok=0
for _ in range(n):
    c,s=struct.unpack_from('<II',b,p)
    if c==0x24: struct.pack_into('<I',b,p+12,12<<16); ok=1
    if c==0x32: struct.pack_into('<I',b,p+16,12<<16); ok=1
    p+=s
assert ok; open(sys.argv[1],'wb').write(b)
