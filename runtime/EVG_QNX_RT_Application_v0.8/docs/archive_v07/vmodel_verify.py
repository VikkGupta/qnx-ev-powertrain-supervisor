#!/usr/bin/env python3
"""EVG v0.6.2 V-model evidence verifier; stdlib only. Run from repository root.
Commands: --host (GCC unit tests), --logs PATH (QNX reports), or both.
Never treats missed deadlines as a PASS. Writes machine-readable evidence.
"""
import argparse
import datetime
import hashlib
import json
import pathlib
import re
import subprocess
import sys

ROOT=pathlib.Path(__file__).resolve().parents[1]
EVIDENCE=ROOT/'evidence'/'vmodel'

def sha256(path):
    h=hashlib.sha256()
    with open(path,'rb') as f:
        for chunk in iter(lambda:f.read(65536),b''): h.update(chunk)
    return h.hexdigest()

def metric(s,label):
    m=re.search(r'^\s*'+re.escape(label)+r'\s*:\s*([^\n]+)',s,re.M)
    if not m: raise ValueError('missing metric: '+label)
    return m.group(1).strip()

def number(s,label):
    m=re.match(r'(-?\d+(?:\.\d+)?)',metric(s,label))
    if not m: raise ValueError('non-numeric metric: '+label)
    return float(m.group(1))

def parse_report(path):
    s=path.read_text(errors='replace')
    if '=== EVG QNX 100 Hz RUNTIME REPORT v0.6.2 ===' not in s:
        raise ValueError('not a v0.6.2 report')
    n=lambda label:int(number(s,label))
    v={k:n(label) for k,label in {
      'scheduled':'Scheduled release slots','batches':'Completed OS cycles',
      'observations':'Release observations','substeps':'Completed plant substeps',
      'snapshots':'wake snapshots recorded','snapshot_fail':'snapshot construction fail',
      'late_snapshots':'full-period-late wakes','deadline_misses':'release deadline misses',
      'skipped':'missed release slots','overruns':'batch execution overruns',
      'valid_batch':'valid batch timing samples','invalid_batch':'invalid batch timing obs.',
      'valid_intervals':'valid intervals measured','invalid_intervals':'invalid interval obs.'
    }.items()}
    v['sim_s']=number(s,'Simulated model time')
    v['wall_s']=number(s,'Wall-clock elapsed')
    v['max_snapshot_late_us']=number(s,'max wake lateness')
    # The report's absolute-lateness 'mean / max' occurs once after the heading.
    block=s.split('Absolute release lateness vs CLOCK_MONOTONIC schedule:',1)[1]
    mm=re.search(r'^\s*mean / max\s*:\s*([\d.]+)\s*/\s*([\d.]+)\s*us',block,re.M)
    if not mm: raise ValueError('missing absolute lateness max')
    v['max_scheduler_late_us']=float(mm.group(2))
    exits=re.findall(r'^RUN\d+_EXIT=(\d+)\s*$',s,re.M)
    v['exit_codes_in_file']=list(map(int,exits))
    v['checks']={
      'VM-RUN-001-slot-accounting':v['scheduled']==v['batches']+v['skipped'],
      'VM-RUN-002-substeps':v['substeps']==10*v['batches'],
      'VM-RUN-003-sim-time':abs(v['sim_s']-0.01*v['batches'])<1e-8,
      'VM-RUN-004-observations':v['observations']==v['batches'],
      'VM-RUN-005-snapshots':v['snapshots']==v['observations'] and v['snapshot_fail']==0,
      'VM-RUN-006-late-count':v['late_snapshots']==v['deadline_misses'],
      'VM-RUN-007-max-lateness':abs(v['max_snapshot_late_us']-v['max_scheduler_late_us'])<0.002,
      'VM-RUN-008-batch-sample-accounting':v['valid_batch']+v['invalid_batch']==v['batches'],
      'VM-RUN-009-interval-accounting':v['valid_intervals']+v['invalid_intervals']==max(0,v['observations']-1),
      'VM-RUN-010-no-batch-overruns':v['overruns']==0,
      'VM-RUN-011-no-invalid-samples':v['invalid_batch']==0 and v['invalid_intervals']==0,
      'VM-SYS-001-zero-missed-deadlines':v['deadline_misses']==0 and v['skipped']==0,
      'VM-SYS-002-timing-acceptance':v['deadline_misses']==0 and v['skipped']==0 and v['overruns']==0 and v['invalid_batch']==0 and v['invalid_intervals']==0,
    }
    v['warnings']=[]
    if len(set(exits))>1: v['warnings'].append('Conflicting appended exit codes; use first immediate capture, investigate provenance')
    if not exits: v['warnings'].append('No captured process exit code in report')
    elif exits[0] != (0 if v['checks']['VM-SYS-002-timing-acceptance'] else 2):
        v['warnings'].append('First captured exit code disagrees with acceptance outcome')
    return v

def run_host():
    EVIDENCE.mkdir(parents=True,exist_ok=True)
    binary_dir=EVIDENCE/'host_bin';binary_dir.mkdir(exist_ok=True)
    suites=[('schedule','tests/test_schedule_math.c',None),
            ('guardian_time','tests/test_guardian_time.c',None),
            ('plant','tests/test_plant_vmodel.c','src/evg_plant.c')]
    results={}
    for name,src,extra in suites:
        exe=binary_dir/('test_'+name)
        cmd=['gcc','-std=c99','-O2','-Wall','-Wextra','-Werror','-pedantic','-Icommon',src]
        if extra:cmd.append(extra)
        cmd+=['-lm','-o',str(exe)]
        cp=subprocess.run(cmd,cwd=ROOT,text=True,capture_output=True)
        entry={'compile_command':cmd,'compile_exit':cp.returncode,'compile_output':cp.stdout+cp.stderr}
        if cp.returncode==0:
            rp=subprocess.run([str(exe)],cwd=ROOT,text=True,capture_output=True)
            entry.update(run_exit=rp.returncode,output=rp.stdout+rp.stderr)
        results[name]=entry
    return results

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--host',action='store_true',help='Compile and run host unit suites (GCC)')
    ap.add_argument('--logs',type=pathlib.Path,help='Directory containing QNX v0.6.2 runtime reports')
    args=ap.parse_args()
    if not args.host and not args.logs:ap.error('specify --host and/or --logs')
    EVIDENCE.mkdir(parents=True,exist_ok=True)
    report={'timestamp_utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
            'baseline':'v0.6.2','source_sha256':{},'host':{},'qnx_logs':{},'overall':{}}
    for p in sorted([ROOT/'src/evg_plant.c',ROOT/'app/evg_qnx_rt_main.c',ROOT/'common/evg_guardian_time.h',ROOT/'common/evg_schedule.h']):
        report['source_sha256'][str(p.relative_to(ROOT))]=sha256(p)
    if args.host:
        report['host']=run_host()
        for name,r in report['host'].items():
            ok=r['compile_exit']==0 and r.get('run_exit')==0
            report['overall']['host_'+name]='PASS' if ok else 'FAIL'
            print('HOST',name,report['overall']['host_'+name])
    if args.logs:
        files=sorted(args.logs.glob('v062_run*.txt'))
        if not files:print('ERROR: no v062_run*.txt files',file=sys.stderr);return 3
        for f in files:
            try:
                r=parse_report(f);r['sha256']=sha256(f)
                report['qnx_logs'][f.name]=r
                for k,ok in r['checks'].items():
                    print(f.name,k,'PASS' if ok else 'FAIL')
                for w in r['warnings']:print(f.name,'WARNING',w)
            except Exception as e:
                report['qnx_logs'][f.name]={'error':str(e)}
                print(f.name,'PARSE ERROR',e)
        report['overall']['qnx_runtime_evidence']='PASS' if all('checks' in r for r in report['qnx_logs'].values()) else 'FAIL'
        report['overall']['qnx_timing_acceptance']='PASS' if len(files)>=3 and all(r.get('checks',{}).get('VM-SYS-002-timing-acceptance',False) for r in report['qnx_logs'].values()) else 'FAIL'
        if len(files)<3:report['overall']['qnx_trial_count']='INCOMPLETE: require >=3 independent runs'
    outfile=EVIDENCE/'vmodel_results.json'
    outfile.write_text(json.dumps(report,indent=2)+'\n')
    print('Evidence:',outfile)
    if any(v=='FAIL' for v in report['overall'].values()):return 2
    return 0
if __name__=='__main__':sys.exit(main())
