"""Reproducible POSIX host build of the exact normal and FI runtime, plus component tests."""
import os,pathlib,subprocess
root=pathlib.Path(__file__).resolve().parents[1];b=root/'build/host';b.mkdir(parents=True,exist_ok=True)
if os.name!='posix':raise SystemExit('POSIX host only. On Windows run QNX build_v08.cmd; host_verify.py supports native Windows component tests.')
cc=os.environ.get('CC','gcc');common=[cc,'-std=c99','-O2','-Wall','-Wextra','-Werror','-pedantic','-Icommon'];core=['src/evg_plant.c','src/evg_guardian.c']
for name,source,defines in [('evg_qnx_rt_app','app/evg_qnx_rt_main.c',[]),('evg_qnx_rt_fi','app/evg_qnx_rt_main.c',['-DEVG_FI'])]+[(name,'tests/'+name+'.c',[]) for name in ['test_schedule_math','test_guardian_time','test_guardian','test_plant_vmodel','test_v071_regression']]:
    subprocess.run(common+defines+core+[source,'-lm','-pthread','-o',str(b/name)],cwd=root,check=True)
    print('Host build:',name,flush=True)
