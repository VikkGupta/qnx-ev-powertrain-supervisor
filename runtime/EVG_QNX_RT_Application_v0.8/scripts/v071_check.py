"""Independent log accounting and guardian integration checks; not physics validation."""
import pathlib, re, sys
root=pathlib.Path(sys.argv[1] if len(sys.argv)>1 else 'evidence/v071')
files=sorted(root.glob('v071_run*.txt'))
if len(files)!=3:
 print('FAIL expected exactly three v071_runNN.txt files, found',len(files));sys.exit(1)
failed=False
for file in files:
 s=file.read_text(errors='replace')
 def number(label):
  m=re.search(r'^\s*'+re.escape(label)+r'\s*:\s*(\d+)',s,re.M)
  if not m: raise ValueError('missing '+label)
  return int(m.group(1))
 try:
  slots=number('Scheduled release slots');batches=number('Completed OS cycles')
  substeps=number('Completed plant substeps');misses=number('missed release slots')
  decisions=number('guardian decisions');fallback=number('no-advice fallbacks')
  late=number('late-wake torque inhibits');hard=number('hard-input/plant inhibits')
  samples=number('valid batch timing samples');invalid=number('invalid batch timing obs.')
  exit_codes=re.findall(r'^RUN\d+_EXIT=(\d+)\s*$',s,re.M)
  timing_ok='TIMING ACCEPTANCE PASSED:' in s
  checks={'slot accounting':slots==batches+misses,
          'substep accounting':substeps==10*batches,
          'guardian called per batch':decisions==batches,
          'no advice fallback per batch':fallback==batches,
          'late inhibit count':late==number('full-period-late wakes'),
          'no unexpected hard inhibits':hard==0,
          'timing sample accounting':samples+invalid==batches,
          'single exit marker':len(exit_codes)==1,
          'exit consistent':len(exit_codes)==1 and int(exit_codes[0])==(0 if timing_ok else 2)}
  for name,ok in checks.items():
   print(file.name,name,'PASS' if ok else 'FAIL');failed |= not ok
  print(file.name,'TIMING', 'PASS' if timing_ok else 'FAIL',f'({misses} skipped)')
  failed |= not timing_ok
 except ValueError as exc:
  print(file.name,'PARSE FAIL:',exc);failed=True
sys.exit(2 if failed else 0)
