"""Compile and execute C tests; reproduce baseline red tests and selected mutants."""
import pathlib,subprocess,tempfile,os,sys,zipfile,shutil,json
ROOT=pathlib.Path(__file__).resolve().parents[1]
TESTS=['test_schedule_math','test_guardian_time','test_guardian','test_plant_vmodel','test_v071_regression']
MUTANTS=[('bidirectional_slew','evg_guardian.c','if (fabs(requested) > fabs(previous) + EVG_GUARDIAN_RISE_PER_EXECUTED_BATCH_NM)','if (fabs(requested) > fabs(previous) + EVG_GUARDIAN_RISE_PER_EXECUTED_BATCH_NM || fabs(requested) < fabs(previous) - EVG_GUARDIAN_RISE_PER_EXECUTED_BATCH_NM)','G-R01-positive-drop FAIL'),('remove_candidate_validation','evg_plant.c','if (!evg_plant_validate_state(next_state,plant->parameter))','if (0)','P-R01-domain-exit-status FAIL'),('remove_parameter_validation','evg_plant.c','if (!evg_plant_validate_parameters(plant->parameter))','if (0)','P-R04-invalid-parameter FAIL'),('conflate_input_time','evg_guardian.c','result->flags=EVG_GUARD_BAD_BASE;\n  if (g)','result->flags=EVG_GUARD_BAD_BASE | EVG_GUARD_BAD_TIME;\n  if (g)','G-R07-input-not-time FAIL'),('remove_sign_interlock','evg_guardian.c','(requested > 0.0 && previous < 0.0)) return 0.0;','(requested > 0.0 && previous < 0.0)) return requested;','G-R03-sign-reversal FAIL')]
def compile_run(src, test, work):
    exe=work/'test.exe';cmd=[os.environ.get('CC','gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror','-pedantic','-I'+str(src/'common'),str(src/'src/evg_guardian.c'),str(src/'src/evg_plant.c'),str(ROOT/'tests'/f'{test}.c'),'-lm','-o',str(exe)]
    subprocess.run(cmd,check=True);return subprocess.run([str(exe)],capture_output=True,text=True)
def main():
    out=ROOT/'evidence/host_recheck';out.mkdir(parents=True,exist_ok=True);results={}
    with tempfile.TemporaryDirectory() as tmp:
        work=pathlib.Path(tmp)
        for test in TESTS:
            r=compile_run(ROOT,test,work);(out/f'{test}.txt').write_text(r.stdout+r.stderr);results[test]=r.returncode==0;print(test,r.stdout.splitlines()[-1])
        with zipfile.ZipFile(ROOT/'baseline/EVG_QNX_RT_Application_v0.7_guardian_candidate.zip') as z:z.extractall(work/'baseline')
        base=work/'baseline/EVG_QNX_RT_Application_v0.7';r=compile_run(base,'test_v071_regression',work);(out/'baseline_red.txt').write_text(r.stdout+r.stderr)
        results['baseline_red']=r.returncode==1 and all(x in r.stdout for x in ['G-R01-positive-drop FAIL','G-R02-negative-drop FAIL','P-R01-domain-exit-status FAIL','P-R02-atomic-reject FAIL','P-R04-invalid-parameter FAIL','G-R07-input-not-time FAIL']);print('baseline red',results['baseline_red'])
        for name,file,old,new,expected in MUTANTS:
            mutant=work/name;shutil.copytree(ROOT/'src',mutant/'src');shutil.copytree(ROOT/'common',mutant/'common');p=mutant/'src'/file;s=p.read_text();assert s.count(old)==1,(name,s.count(old));p.write_text(s.replace(old,new));r=compile_run(mutant,'test_v071_regression',work);(out/f'mutant_{name}.txt').write_text(r.stdout+r.stderr);results[name]=r.returncode==1 and expected in r.stdout;print('mutation',name,'KILLED' if results[name] else 'SURVIVED')
    (out/'results.json').write_text(json.dumps(results,indent=2));return 0 if all(results.values()) else 1
if __name__=='__main__':sys.exit(main())
