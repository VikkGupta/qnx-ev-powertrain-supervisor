"""Separate Python process. No access to C command authority. Windows/Linux."""
import argparse, socket, time, json, math, sys
from protocol import decode_observation,encode_advisory,MODEL_HASH
from shared_model import optimize

def main():
    p=argparse.ArgumentParser();p.add_argument('--bind',default='127.0.0.1');p.add_argument('--port',type=int,default=49092);p.add_argument('--peer',default='127.0.0.1');p.add_argument('--session',type=int,required=True);p.add_argument('--grid',type=int,default=200);p.add_argument('--mode',choices=['jev','reference'],default='jev');p.add_argument('--log',required=True);p.add_argument('--duration-sec',type=float,default=0);p.add_argument('--drop-after',type=int,default=0,help='fault injection: drop replies after N responses');a=p.parse_args()
    if not 0<a.session<2**64 or not 1<=a.grid<=1000 or not 1<=a.port<=65535 or a.duration_sec<0 or a.drop_after<0: p.error('invalid bounds')
    seq=0;last=0;endpoint=None;start=time.monotonic()
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as sock,open(a.log,'x',encoding='utf-8') as log:
        sock.bind((a.bind,a.port));sock.settimeout(.1)
        print(f'LISTEN {a.bind}:{a.port} peer={a.peer} session={a.session} mode={a.mode} sha={MODEL_HASH.hex()}',flush=True)
        try:
            while not a.duration_sec or time.monotonic()-start<a.duration_sec:
                try:data,addr=sock.recvfrom(1024)
                except socket.timeout:continue
                if addr[0]!=a.peer or (endpoint is not None and addr!=endpoint):continue
                try:o=decode_observation(data)
                except ValueError:continue
                if o['session']!=a.session or o['source']<=last:continue
                endpoint=addr;last=o['source'];seq+=1
                t=time.perf_counter_ns();err=None
                try:
                    if a.mode=='jev':status,beta,objective=optimize(o,a.grid)
                    else:status,beta,objective=1,.35,None
                except Exception as exc:status,beta,objective=3,.5,None;err=repr(exc)
                elapsed=time.perf_counter_ns()-t
                if elapsed>100_000_000:status,beta=3,.5
                dropped=bool(a.drop_after and seq>a.drop_after)
                if not dropped:sock.sendto(encode_advisory(a.session,seq,last,beta,status),addr)
                log.write(json.dumps(dict(**o,seq=seq,status=status,beta=beta,chemical_w=objective,optimizer_ns=elapsed,dropped=dropped,error=err),allow_nan=False)+'\n');log.flush()
        except KeyboardInterrupt:pass
    return 0
if __name__=='__main__':raise SystemExit(main())
