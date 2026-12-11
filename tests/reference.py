"""Read-only verification of either supported InventoryDoll DLL. No files modified."""
import hashlib, pathlib, re, struct, sys
b=pathlib.Path(sys.argv[1]).read_bytes()
src=pathlib.Path(__file__).resolve().parents[1]/'src'
std=(src/'Reference.h').read_text(); mos=(src/'MosReference.h').read_text()
digest=hashlib.sha256(b).hexdigest()
for label,h,navh in [('Clearspace 5.1',std,(src/'NavReference.h').read_text()),('MOS Compatch 1.1',mos,mos)]:
    if digest==re.search(r'expectedHash\[\]="([a-f0-9]+)"',h)[1]:break
else:raise SystemExit('Unreviewed DLL: no supported SHA-256')
def const(name):return int(re.search(r'\b'+name+r'=(0x[0-9a-f]+|[0-9]+)',h)[1],0)
assert len(b)==const('fileSize')
pe=struct.unpack_from('<I',b,0x3c)[0]; assert b[pe:pe+4]==b'PE\0\0'
assert struct.unpack_from('<H',b,pe+4)[0]==0x8664
assert struct.unpack_from('<H',b,pe+24)[0]==0x20b
assert struct.unpack_from('<I',b,pe+24+56)[0]==const('imageSize')
assert struct.unpack_from('<I',b,pe+24+120)[0]==const('importRva')
sections=[]; n=struct.unpack_from('<H',b,pe+6)[0]; sh=pe+24+struct.unpack_from('<H',b,pe+20)[0]
for i in range(n):
    off=sh+40*i; vs,va,rs,raw=struct.unpack_from('<IIII',b,off+8); sections.append((va,rs,raw,vs,struct.unpack_from('<I',b,off+36)[0]))
def read(r,n):
    for va,rs,raw,vs,flags in sections:
        if va<=r and r+n<=va+rs:return b[raw+r-va:raw+r-va+n]
    raise ValueError(hex(r))
def section_has(r,n,flag):return any(va<=r and r+n<=va+max(rs,vs) and flags&flag for va,rs,raw,vs,flags in sections)
def ref(text,name):
    r=int(re.search(fr'{name}Rva=0x([a-f0-9]+)',text)[1],16)
    data=bytes(int(x,16) for x in re.search(fr'{name}=\{{([^}}]+)\}}',text)[1].split(','))
    assert read(r,len(data))==data and section_has(r,len(data),0x20000000)
    return r
poll,caller1,caller2,consumer=[ref(h,'ref'+str(i)) for i in range(4)]
framecall,install,nav,hor=[ref(navh,k) for k in ('navCall','navInstall','navRequest','navHorizontal')]
cache=const('cacheRva'); resolver=const('resolverIat'); nameRva=const('nameRva')
def rip(r,op,target):
    assert read(r,len(op))==op,(hex(r),op)
    assert r+len(op)+4+struct.unpack('<i',read(r+len(op),4))[0]==target,(hex(r),hex(target))
for r,op,target in [(poll+0x59,b'\xff\x15',resolver),(poll+0x5f,b'\x48\x89\x05',cache),(poll+0x68,b'\x48\x8b\x05',cache),(poll+0x92,b'\x48\x8b\x05',cache),(poll+0x4f,b'\x48\x8d\x15',nameRva),(caller1,b'\xe8',poll),(caller2,b'\xe8',poll),(poll+6,b'\x80\x3d',const('initRva')-1)]:
    # CMP's final immediate byte is part of its RIP-relative instruction length.
    rip(r,op,target)
assert const('resolverReturn')==poll+0x5f
assert const('initRva')==cache+8 and section_has(cache,9,0x80000000)
assert read(nameRva,15)==b'XInputGetState\0'
for i in range(64):
    oft,_,_,name,iat=struct.unpack('<IIIII',read(const('importRva')+20*i,20))
    if not name:break
    if read(name,13).lower()!=b'kernel32.dll\0':continue
    k=(resolver-iat)//8; assert k>=0 and iat+8*k==resolver
    nr=struct.unpack('<Q',read(oft+8*k,8))[0];assert read(nr+2,15)==b'GetProcAddress\0';break
else:raise AssertionError('KERNEL32 import not found')
assert name and read(name,13).lower()==b'kernel32.dll\0'
print(label+': SHA256, PE identity, input spans, RIP/call references and resolver import verified')
# Independently pin both original frame ownership layouts and game addresses.
wrapper,framecache=(0x1d540,0x6e4a8) if h==std else (0x1cd20,0x6d4a8)
assert framecall==wrapper+0x30 and section_has(framecache,8,0x80000000)
for r,op,target in [(framecall+0x7a,b'\xff\x15',framecache),(install+0x72,b'\x48\x89\x05',framecache),(install+0x7e,b'\x48\x8d\x05',wrapper)]:rip(r,op,target)
assert read(install+7,7)==bytes.fromhex('48 8d 98 68 32 c8 04')
assert read(install+14,6)==bytes.fromhex('48 05 d0 7c 5e 01')
assert read(nav+0x26,5)==bytes.fromhex('bf 01 00 00 00')
assert read(nav+0x53,5)==bytes.fromhex('bf 02 00 00 00')
assert read(hor+0x1c,5)==bytes.fromhex('bf 03 00 00 00')
assert read(hor+0x3f,5)==bytes.fromhex('bf 04 00 00 00')
print(label+': frame cache call/store, original hook destination, game slot and request values 1/2/3/4 verified')
