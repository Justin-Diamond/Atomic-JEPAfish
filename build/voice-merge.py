"""Merge and verify the Espressif speech model for the 8 MiB voice image."""
from pathlib import Path
import hashlib, json, struct, sys

if not __debug__: raise RuntimeError('Verification requires assertions')
root, model_path, sketch, output = map(Path,sys.argv[1:])
def sha(b): return hashlib.sha256(b).hexdigest()
def read(tag): return (root/('JEPAfishVoice.ino'+tag+'.bin')).read_bytes()
models=model_path.read_bytes()
assert len(models)==2468362 and sha(models)=='0312f2dde9581cd604e752fbfa287d687a2acc0631e593a35a24c4a518d75879'
assert b'mn5q8_en' in models[:512]
parts=read('.partitions')
rows={}
for i in range(0,len(parts),32):
    magic,kind,sub,offset,size,name,flags=struct.unpack_from('<HBBII16sI',parts,i)
    if magic!=0x50aa: break
    key=name.split(b'\0')[0].decode('ascii')
    rows[key]=(kind,sub,offset,size)
assert rows=={'nvs':(1,2,0x9000,0x5000),'otadata':(1,0,0xe000,0x2000),
    'app0':(0,16,0x10000,0x4f0000),'model':(1,130,0x500000,0x2f0000),
    'coredump':(1,3,0x7f0000,0x10000)},rows
app=read('')
boot=read('.bootloader')
assert app[0]==0xe9 and boot[0]==0xe9 and len(app)<=rows['app0'][3]
assert len(models)<=rows['model'][3]
merged=bytearray(read('.merged'))
assert len(merged)==0x800000 and merged[:len(boot)]==boot
assert merged[0x8000:0x8000+len(parts)]==parts and merged[0x10000:0x10000+len(app)]==app
offset=rows['model'][2]
reserved=merged[offset:offset+len(models)]
assert reserved==b'\xff'*len(models) or reserved==models
merged[offset:offset+len(models)]=models
assert merged[offset:offset+len(models)]==models
for relative in ['jepafish.h','jepafish.cpp','src/weights.hpp','src/nnue.hpp','src/chess.hpp','src/search.hpp',
                 *(file.name for file in sketch.glob('*.hpp'))]:
    compiled=(root/'sketch'/relative).read_text(encoding='utf8')
    if compiled.startswith('#line 1 '): compiled=compiled.split('\n',1)[1]
    assert (sketch/relative).read_text(encoding='utf8').rstrip()==compiled.rstrip(),relative
sketch_main='JEPAfishVoice.ino'
assert (root/'sketch'/(sketch_main+'.cpp.merged')).read_text(encoding='utf8').strip().endswith((sketch/sketch_main).read_text(encoding='utf8').strip())
for name in ("JEPAfish-384.nnue","JEPAfish-live.pred"):
    weights=(sketch.parent/"reference"/name).read_bytes()
    assert weights in app, name+" missing in voice image"
    print(name, len(weights), "bytes found in firmware")
assert b':\\Users\\' not in merged and b':/Users/' not in merged, 'A local path leaked into the image'
output.mkdir(exist_ok=True,parents=True)
out=output/'JEPAfishVoice-8MiB.bin'
out.write_bytes(merged)
assert out.read_bytes()==merged
details=dict(hardware='ESP32-S3, 8 MiB flash and OPI PSRAM',hardware_tested=False,partitions=rows,
    image_bytes=len(merged),image_sha256=sha(merged),app_bytes=len(app),app_sha256=sha(app),
    speech_bytes=len(models),speech_offset=offset,speech_sha256=sha(models),flash_offset=0,
    note='Full flash image including the 8 MiB partition table and speech model. Preserve device data before installing.')
(output/'verification.json').write_text(json.dumps(details,indent=2)+'\n')
print(out,len(merged),sha(merged))
print('App',len(app),'speech',len(models),'at',hex(offset))
