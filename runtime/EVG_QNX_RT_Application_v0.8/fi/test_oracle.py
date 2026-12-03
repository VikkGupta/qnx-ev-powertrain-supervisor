"""Negative controls for the offline checker. Run on completed HOST evidence.
The executable mutant is built in a temporary directory, never in build/qnx.
"""
import argparse,csv,json,pathlib,shutil,tempfile,subprocess,sys,os
from verify import check_run
from plan import PLAN
ROOT=pathlib.Path(__file__).resolve().parents[1]
SUFFIXES=['_release.csv','_steps.csv','_meta.csv','.log','.exit']
def change_csv(path,fn):
    with path.open(newline='') as f:r=csv.DictReader(f);fields=r.fieldnames;rows=list(r)
    fn(rows)
    with path.open('w',newline='') as f:w=csv.DictWriter(f,fieldnames=fields);w.writeheader();w.writerows(rows)
def run_check(prefix,scenario,seed):
    p=PLAN[scenario];return check_run(prefix,scenario,seed,p['seconds'],p['mode'])
def main():
    p=argparse.ArgumentParser();p.add_argument('fixtures',type=pathlib.Path,help='directory containing <scenario>_release.csv etc from one host run');p.add_argument('--seed',type=int,default=1);p.add_argument('--out',type=pathlib.Path,default=ROOT/'evidence/oracle_negative_controls.json');a=p.parse_args();results=[]
    specs=[
      ('corrupt_actual_torque','nominal','_steps.csv',lambda rows:rows[0].update(plant_f='900'),'I-actual-torque-path'),
      ('corrupt_guardian_flags','nominal','_release.csv',lambda rows:rows[0].update(flags='0'),'G-exact-flags'),
      ('missing_substep','nominal','_steps.csv',lambda rows:rows.pop(),'D-record-count'),
      ('corrupt_plant_tick','nominal','_steps.csv',lambda rows:rows[0].update(tick_after='999'),'P-valid-commit'),
      ('corrupt_electrical_power','nominal','_steps.csv',lambda rows:rows[0].update(d20=str(float(rows[0]['d20'])+5000)),'PHY-terminal_power'),
      ('corrupt_skip_accounting','late_diag','_release.csv',lambda rows:next(r for r in rows if r['delay']=='1').update(skipped_after='999'),'R-skip-count'),
      ('hide_partial_failure','partial_fault','_steps.csv',lambda rows:rows[-1].update(status='0',output_status='0'),'P-invalid-accepted'),
      ('corrupt_scenario_stimulus','nominal','_release.csv',lambda rows:rows[0].update(request_f='500'),'F-mandatory-stimulus'),
    ]
    with tempfile.TemporaryDirectory() as d:
      work=pathlib.Path(d)
      for name,sc,suffix,mutation,expected in specs:
        base=a.fixtures/sc;result=run_check(base,sc,a.seed)
        if result['functional']!='PASS':raise SystemExit(f'fixture not clean: {sc}: {result}')
        dst=work/name
        for x in SUFFIXES:shutil.copy2(str(base)+x,str(dst)+x)
        change_csv(pathlib.Path(str(dst)+suffix),mutation);r=run_check(dst,sc,a.seed)
        killed=r['functional']=='FAIL' and expected in r['errors'];results.append({'name':name,'killed':killed,'required_detection':expected,'errors':r['errors']});print(name,'KILLED' if killed else 'SURVIVED',flush=True)
      if os.name=='posix':
        (work/'app').mkdir();(work/'fi').mkdir();shutil.copy2(ROOT/'fi/evg_fi.h',work/'fi/evg_fi.h')
        source=(ROOT/'app/evg_qnx_rt_main.c').read_text();old='input.front_motor_torque_request_nm = guardian_result.front_nm;';assert source.count(old)==1
        (work/'app/mutant.c').write_text(source.replace(old,'input.front_motor_torque_request_nm = fi_row->rf;'))
        exe=work/'mutant';subprocess.run([os.environ.get('CC','gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror','-pedantic','-DEVG_FI','-I'+str(ROOT/'common'),str(ROOT/'src/evg_plant.c'),str(ROOT/'src/evg_guardian.c'),str(work/'app/mutant.c'),'-lm','-pthread','-o',str(exe)],check=True)
        sc='advice_cap_drop';dst=work/'bypass';p=PLAN[sc]
        with open(str(dst)+'.log','w') as f:rc=subprocess.run([str(exe),'--scenario',sc,'--duration-sec',str(p['seconds']),'--mode',p['mode'],'--trace-prefix',str(dst),'--seed',str(a.seed)],stdout=f,stderr=subprocess.STDOUT).returncode
        pathlib.Path(str(dst)+'.exit').write_text(str(rc));r=run_check(dst,sc,a.seed);killed=r['functional']=='FAIL' and 'I-actual-torque-path' in r['errors'];results.append({'name':'compiled_arbitration_bypass','killed':killed,'required_detection':'I-actual-torque-path','errors':r['errors']});print('compiled_arbitration_bypass','KILLED' if killed else 'SURVIVED',flush=True)
      else:print('Compiled POSIX runtime mutant not run on this OS.')
    a.out.parent.mkdir(parents=True,exist_ok=True);a.out.write_text(json.dumps({'negative_controls':results,'killed':sum(x['killed'] for x in results),'total':len(results)},indent=2));return 0 if all(x['killed'] for x in results) else 1
if __name__=='__main__':sys.exit(main())
