"""Read-only identity and RIP-relative reference verification for supplied DLL."""
import hashlib, pathlib, re, struct, sys
b=pathlib.Path(sys.argv[1]).read_bytes()
h=(pathlib.Path(__file__).resolve().parents[1]/'src/Reference.h').read_text()
assert len(b)==461312 and hashlib.sha256(b).hexdigest()==re.search(r'expectedHash\[\]="([a-f0-9]+)"',h)[1]
pe=struct.unpack_from('<I',b,0x3c)[0]; assert b[pe:pe+4]==b'PE\0\0'
assert struct.unpack_from('<H',b,pe+4)[0]==0x8664
assert struct.unpack_from('<I',b,pe+24+56)[0]==0x76000
assert struct.unpack_from('<I',b,pe+24+120)[0]==0x6a504
sections=[]; n=struct.unpack_from('<H',b,pe+6)[0]; sh=pe+24+struct.unpack_from('<H',b,pe+20)[0]
for i in range(n):
 off=sh+40*i; vs,va,rs,raw=struct.unpack_from('<IIII',b,off+8); sections.append((va,rs,raw))
def read(r,n):
 for va,rs,raw in sections:
  if va<=r and r+n<=va+rs:return b[raw+r-va:raw+r-va+n]
 raise ValueError(hex(r))
for i in range(4):
 r=int(re.search(fr'ref{i}Rva=0x([a-f0-9]+)',h)[1],16); ref=bytes(int(x,16) for x in re.search(fr'ref{i}=\{{([^}}]+)\}}',h)[1].split(',')); assert read(r,len(ref))==ref
# Resolver call, store, load and second cached read all refer to exact slots.
for r,op,target in [(0x1dc79,b'\xff\x15',0x510f0),(0x1dc7f,b'\x48\x89\x05',0x6e5a0),(0x1dc88,b'\x48\x8b\x05',0x6e5a0),(0x1dcb2,b'\x48\x8b\x05',0x6e5a0),(0x1dc6f,b'\x48\x8d\x15',0x545e8),(0x1e2a6,b'\xe8',0x1dc20),(0x1e95f,b'\xe8',0x1dc20)]:
 assert read(r,len(op))==op
 assert r+len(op)+4+struct.unpack('<i',read(r+len(op),4))[0]==target
assert read(0x545e8,15)==b'XInputGetState\0'
# Check import table identity, not only instruction target.
for i in range(64):
 oft,_,_,name,iat=struct.unpack('<IIIII',read(0x6a504+20*i,20))
 if not name:break
 if read(name,13).lower()!=b'kernel32.dll\0':continue
 k=(0x510f0-iat)//8; assert k>=0 and iat+8*k==0x510f0
 nr=struct.unpack('<Q',read(oft+8*k,8))[0];assert read(nr+2,15)==b'GetProcAddress\0';break
else:raise AssertionError('KERNEL32 import not found')
assert name and read(name,13).lower()==b'kernel32.dll\0'
print('InventoryDoll SHA256, PE identity, four live byte references, seven RIP/call references and resolver import verified')
# Optional v0.1.7 frame cache evidence, including original game vtable ownership.
navh=(pathlib.Path(__file__).resolve().parents[1]/'src/NavReference.h').read_text()
for label in ('navCall','navInstall','navRequest','navHorizontal'):
 r=int(re.search(fr'{label}Rva=0x([a-f0-9]+)',navh)[1],16)
 ref=bytes(int(x,16) for x in re.search(fr'{label}=\{{([^}}]+)\}}',navh)[1].split(','))
 assert read(r,len(ref))==ref
for r,op,target in [(0x1d5ea,b'\xff\x15',0x6e4a8),(0x216b9,b'\x48\x89\x05',0x6e4a8),(0x216c5,b'\x48\x8d\x05',0x1d540)]:
 assert read(r,len(op))==op
 assert r+len(op)+4+struct.unpack('<i',read(r+len(op),4))[0]==target
assert read(0x2164e,7)==bytes.fromhex('48 8d 98 68 32 c8 04')
assert read(0x21655,6)==bytes.fromhex('48 05 d0 7c 5e 01')
print('Frame cache call/store, original hook destination, game slot and original frame address verified')

assert read(0x1f5bb,5)==bytes.fromhex("bf 03 00 00 00")
assert read(0x1f5de,5)==bytes.fromhex("bf 04 00 00 00")
print("Horizontal request 3/4 writer verified")
