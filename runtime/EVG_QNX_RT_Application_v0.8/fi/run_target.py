"""Windows/Linux orchestration of target execution using OpenSSH; no QNX Python needed."""
import argparse, pathlib, subprocess, sys, hashlib, json, datetime, uuid, shlex, re, platform, os, shutil, tempfile
from plan import PLAN
from verify import audit
ROOT=pathlib.Path(__file__).resolve().parents[1]
TESTS={'test_schedule_math':62,'test_guardian_time':18,'test_guardian':39,'test_plant_vmodel':23,'test_v071_regression':13}
BIN=['evg_qnx_rt_fi','evg_qnx_rt_app',*TESTS]
SSH=['-o','MACs=hmac-sha2-512']
def sha(p):
    h=hashlib.sha256()
    with p.open('rb') as f:
        for chunk in iter(lambda:f.read(1024*1024),b''):h.update(chunk)
    return h.hexdigest()
def run(cmd):
    subprocess.run([str(x) for x in cmd],check=True,cwd=ROOT)
def log_metrics(path):
    s=path.read_text(errors='replace'); m=re.findall(r'batch mean / max\s*:\s*([0-9.]+)\s*/\s*([0-9.]+) us',s)
    def n(label):
        x=re.search(r'^\s*'+re.escape(label)+r'\s*:\s*(\d+)',s,re.M);return int(x.group(1)) if x else None
    return {'batch_elapsed_mean_us':float(m[0][0]) if m else None,'batch_elapsed_max_us':float(m[0][1]) if m else None,'batch_cpu_mean_us':float(m[1][0]) if len(m)>1 else None,'missed_slots':n('missed release slots'),'overruns':n('batch execution overruns'),'steps':n('Completed plant substeps')}
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--local',action='store_true',help='POSIX host orchestration smoke test, not QNX');p.add_argument('--remote',default='qnxuser@192.168.12.128');p.add_argument('--target',default='/data/home/qnxuser/EVG_QNX_RT_Application_v0.8');p.add_argument('--scheduler',choices=['rr','fifo'],default='rr');p.add_argument('--reps',type=int,default=1);p.add_argument('--seed',type=int,default=9001);p.add_argument('--scenario',choices=PLAN,action='append');p.add_argument('--baseline-trials',type=int,default=1,help='number of 30s normal-vs-traced pairs');p.add_argument('--nominal-sec',type=int,default=30);a=p.parse_args()
    if not 1<=a.reps<=30 or not 0<=a.baseline_trials<=30 or not 1<=a.nominal_sec<=60 or not 0<=a.seed<=999900:p.error('reps 1..30, baseline-trials 0..30, nominal-sec 1..60, seed 0..999900')
    if not re.fullmatch(r'[A-Za-z0-9_.-]+@[A-Za-z0-9_.-]+',a.remote) or not re.fullmatch(r'/[A-Za-z0-9_./-]+',a.target) or '..' in a.target.split('/'):p.error('unsupported remote address or target path')
    if a.local and os.name!='posix':p.error('--local requires a POSIX host and GCC')
    if a.local:run([sys.executable,'scripts/build_host_runtime.py'])
    scheduler_arg='' if a.local else f' --scheduler {a.scheduler}'
    expected_scheduler='SCHED_OTHER' if a.local else f'SCHED_{a.scheduler.upper()}'
    b=ROOT/('build/host' if a.local else 'build/qnx');files=[b/n for n in BIN]
    if any(not f.is_file() for f in files):p.error('missing QNX binaries; run scripts\\build_v08.cmd first')
    name='campaign_'+datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%dT%H%M%SZ')+'_'+uuid.uuid4().hex[:8];out=ROOT/'evidence/v08'/name;out.mkdir(parents=True,exist_ok=False)
    remote=a.target+'/'+name; selected=list(dict.fromkeys(a.scenario or PLAN));runs=[];plain=[];lines=['#!/bin/sh','set -eu','mkdir results','uname -a > results/platform.txt','date >> results/platform.txt','chmod +x '+ ' '.join(BIN), 'echo "Target component tests"']
    lines+=['{']+['  ./'+x for x in TESTS]+['} > results/qnx_tests.log 2>&1','cat results/qnx_tests.log','cp '+' '.join(BIN)+' run.sh results/']
    def add(sc,rep,seconds,mode,seed,prefix):
        d=dict(prefix=prefix,scenario=sc,seed=seed,seconds=seconds,mode=mode,requirement=PLAN[sc]['requirement']);runs.append(d)
        lines.extend([f'echo "=== {prefix} ({mode}, {seconds}s) ==="','rc=0',f'./evg_qnx_rt_fi --scenario {sc} --seed {seed} --duration-sec {seconds}{scheduler_arg} --mode {mode} --trace-prefix results/{prefix} > results/{prefix}.log 2>&1 || rc=$?',f'echo "$rc" > results/{prefix}.exit','echo "Runtime exit: $rc"'])
    for i in range(a.baseline_trials):
        pre=f'baseline_{i+1:02d}_normal';pair=f'baseline_{i+1:02d}_traced';plain.append(dict(prefix=pre,paired=pair,seconds=a.nominal_sec))
        def normal():lines.extend([f'echo "=== {pre} ==="','rc=0',f'./evg_qnx_rt_app --duration-sec {a.nominal_sec}{scheduler_arg} --mode diagnostic > results/{pre}.log 2>&1 || rc=$?',f'echo "$rc" > results/{pre}.exit','echo "Runtime exit: $rc"'])
        if i%2==0:normal();add('nominal',i,a.nominal_sec,'diagnostic',a.seed+i,pair)
        else:add('nominal',i,a.nominal_sec,'diagnostic',a.seed+i,pair);normal()
    for rep in range(a.reps):
        # Rotate order across repetitions; fixed seeds allow reproduction.
        order=selected[rep%len(selected):]+selected[:rep%len(selected)]
        for sc in order:
            spec=PLAN[sc];add(sc,rep,spec['seconds'],spec['mode'],a.seed+rep,f'{sc}_r{rep+1:02d}')
    sourcefiles=[*sorted((ROOT/'src').glob('*.c')),*sorted((ROOT/'common').glob('*.h')),*sorted((ROOT/'app').glob('*.c')),*sorted((ROOT/'tests').glob('*.c')),*sorted((ROOT/'fi').glob('*.py')),*sorted((ROOT/'fi').glob('*.h')),*sorted((ROOT/'scripts').glob('*.cmd')),*sorted((ROOT/'scripts').glob('*.py')),ROOT/'sil/run_campaign.py',ROOT/'sil/abi.py']
    manifest={'campaign':name,'scope':'POSIX Linux orchestration test (not QNX)' if a.local else 'QNX VM instrumented integration test (not physical HIL)','scheduler_requested':expected_scheduler,'host':platform.platform(),'args':vars(a),'runs':runs,'baseline_pairs':plain,'source_sha256':{str(x.relative_to(ROOT)):sha(x) for x in sourcefiles},'binary_sha256':{x.name:sha(x) for x in files}}
    script=out/'run.sh';script.write_bytes(('\n'.join(lines)+'\n').encode());manifest['script_sha256']=sha(script)
    probe=subprocess.run(['gcc','--version'] if a.local else ['qcc','-V'],capture_output=True,text=True,errors='replace')
    manifest['compiler_probe']={'exit':probe.returncode,'output':probe.stdout+probe.stderr}
    (out/'campaign.json').write_text(json.dumps(manifest,indent=2));print('Evidence directory:',out,flush=True)
    try:
        if a.local:
            with tempfile.TemporaryDirectory() as d:
                work=pathlib.Path(d)
                for f in [*files,script]:shutil.copy2(f,work/f.name)
                status=subprocess.run(['sh','run.sh'],cwd=work).returncode
                shutil.copytree(work/'results',out/'results')
        else:
            run(['ssh',*SSH,a.remote,'mkdir -p '+shlex.quote(remote)])
            run(['scp',*SSH,*[f.relative_to(ROOT) for f in files],script.relative_to(ROOT),a.remote+':'+remote+'/'])
            # Always attempt to retrieve partial logs if target runner fails.
            status=subprocess.run(['ssh',*SSH,a.remote,'cd '+shlex.quote(remote)+' && sh run.sh'],cwd=ROOT).returncode
            run(['scp',*SSH,'-r',a.remote+':'+remote+'/results',out.relative_to(ROOT)])
    except (OSError,subprocess.CalledProcessError) as e:print('TRANSFER/EXECUTION FAILURE',e);return 1
    results=out/'results';(results/'campaign.json').write_text(json.dumps(manifest,indent=2));errors=[]
    if status:errors.append(f'remote runner exit={status}')
    for fname,digest in manifest['binary_sha256'].items():
        if not (results/fname).is_file() or sha(results/fname)!=digest:errors.append('binary round-trip mismatch: '+fname)
    if not (results/'run.sh').is_file() or sha(results/'run.sh')!=manifest['script_sha256']:errors.append('script round-trip mismatch')
    try:
        log=(results/'qnx_tests.log').read_text(errors='replace')
        for n in TESTS.values():
            if not re.search(rf'\b{n} PASS[,]?\s+0 FAIL\b',log):errors.append(f'missing component test summary: {n} PASS')
    except OSError:errors.append('missing component test log')
    for r in runs:
        try:
            log=(results/(r['prefix']+'.log')).read_text(errors='replace')
            if f'Scheduler: {expected_scheduler}' not in log:errors.append('scheduler mismatch: '+r['prefix'])
        except OSError:errors.append('missing run log: '+r['prefix'])
    baseline=[]
    for pair in plain:
        try:
            x,y=pair['prefix'],pair['paired'];normal=log_metrics(results/(x+'.log'));traced=log_metrics(results/(y+'.log'));rc=int((results/(x+'.exit')).read_text())
            base_log=(results/(x+'.log')).read_text(errors='replace');valid=rc in (0,2) and all(v is not None for v in normal.values()) and f'Scheduler: {expected_scheduler}' in base_log and normal['steps']==10*(pair['seconds']*100-normal['missed_slots'])
            if not valid:errors.append('invalid uninstrumented benchmark '+x)
            baseline.append({'normal':normal,'instrumented':traced,'normal_exit':rc,'valid':valid});print('Baseline pair',x,baseline[-1],flush=True)
        except (OSError,ValueError,TypeError) as e:errors.append('baseline evidence '+str(e))
    (results/'transport.json').write_text(json.dumps({'binary_roundtrip':not any('round-trip' in e for e in errors),'errors':errors,'baseline_pairs':baseline},indent=2))
    verdict=audit(results,manifest)
    # Freeze all retrieved evidence hashes after independent audit.
    (out/'evidence_sha256.json').write_text(json.dumps({str(x.relative_to(out)):sha(x) for x in sorted(results.rglob('*')) if x.is_file()},indent=2))
    if errors:print('EVIDENCE/DEPLOYMENT FAIL',errors);return 1
    if any(x['normal_exit']!=0 for x in baseline) and verdict==0:verdict=2
    print('Final campaign exit:',verdict,'Evidence:',out,flush=True);return verdict
if __name__=='__main__':sys.exit(main())
