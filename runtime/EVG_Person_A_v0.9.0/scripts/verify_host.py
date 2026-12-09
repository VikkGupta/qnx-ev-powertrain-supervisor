"""Run fresh host checks. Runtime launch not included: requires RT scheduler privileges."""
import pathlib,subprocess,sys
r=pathlib.Path(__file__).resolve().parents[1];e=r/'evidence';e.mkdir(exist_ok=True)
def run(args,log):
 p=subprocess.run(args,cwd=r,capture_output=True,text=True);(e/log).write_text(p.stdout+p.stderr);print(log,p.returncode,flush=True)
 if p.returncode:raise SystemExit(p.returncode)
run([sys.executable,'scripts/build.py'],'build_host.txt')
for n in ['test_energy_v090','test_reference_vectors','test_guardian','test_guardian_time','test_dispatch','test_schedule_math']:run([str(r/'build/host'/n)],n+'.txt')
run([sys.executable,'scripts/verify_numeric.py'],'quadratic_oracle.json')
run([sys.executable,'scripts/verify_mutations.py'],'mutations.json')
run([sys.executable,'scripts/export_shared_points.py'],'shared_points_export.txt')
run([str(r/'build/host/evg_energy_compare'),'evidence/paired_synthetic.csv'],'paired_synthetic_summary.txt')
