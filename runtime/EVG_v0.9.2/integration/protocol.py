"""EVG2 protocol v1. Network byte order; all times belong to QNX clock."""
import struct, math, hashlib
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
MODEL_BYTES = (ROOT / 'config/model.json').read_bytes()
MODEL_HASH = hashlib.sha256(MODEL_BYTES).digest()
OBS = struct.Struct('!4sHHQQQ32s10dI')
ADV = struct.Struct('!4sHHQQQ32sdB7x')

def decode_observation(data):
    if len(data) != OBS.size: raise ValueError('observation size')
    magic, version, kind, session, source, stamp, h, *v = OBS.unpack(data)
    if (magic,version,kind,h)!=(b'EVG2',1,1,MODEL_HASH) or not all((session,source,stamp)) or v[-1]!=0 or not all(map(math.isfinite,v[:-1])): raise ValueError('observation header or quality')
    demand,vx,wf,wr,soc,temp,mu,grade,pf,pr,_=v
    if not (.5<=vx<=80 and 0<=wf and 0<=wr and .05<=soc<=.95 and -40<=temp<=120 and .05<=mu<=1.5 and abs(grade)<=.15): raise ValueError('observation domain')
    return dict(session=session,source=source,stamp=stamp,demand=demand,vx=vx,wf=wf,wr=wr,soc=soc,temp=temp,mu=mu,grade=grade,pf=pf,pr=pr)

def encode_advisory(session, seq, source, beta, status):
    if not all((session,seq,source)) or status not in (1,2,3) or not math.isfinite(beta) or not 0<=beta<=1: raise ValueError('advisory field')
    return ADV.pack(b'EVG2',1,2,session,seq,source,MODEL_HASH,beta,status)
