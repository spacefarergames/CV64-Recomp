"""Build a validated binary geometry cache; JSON stays the source of truth."""
import json,struct,sys
from pathlib import Path

def prepare_cache(directory):
 directory=Path(directory);raw=(directory/'model.cvhd.json').read_bytes();j=json.loads(raw);fingerprint=14695981039346656037
 for b in raw:fingerprint=((fingerprint^b)*1099511628211)&0xffffffffffffffff
 out=bytearray(b'CVHDBIN1'+struct.pack('<QIII',fingerprint,len(j['bones']),len(j['vertices']),len(j['indices'])))
 for b in j['bones']:out+=struct.pack('<Ii19f',b['mesh'],b['parent'],*b['position'],*b['inverseBind'])
 for v in j['vertices']:out+=struct.pack('<8f4I4fI',*v['position'],*v['normal'],*v['uv'],*v['joints'],*v['weights'],int(v.get('headRigid',False)))
 out+=struct.pack('<'+'I'*len(j['indices']),*j['indices']);(directory/'model.cvhd.bin').write_bytes(out);print(directory,len(out),'geometry cache bytes')
if __name__=='__main__':
 for path in sys.argv[1:]:prepare_cache(path)
