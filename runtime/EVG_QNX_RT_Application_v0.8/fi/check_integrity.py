"""Check archive content against the campaign's SHA-256 inventory before offline re-analysis.
Hashes detect inadvertent changes, not malicious fabrication; no signature or attestation.
"""
import pathlib,hashlib,json,sys
ROOT=pathlib.Path(__file__).resolve().parents[1]
def sha(path):
 h=hashlib.sha256()
 with path.open('rb') as f:
  for c in iter(lambda:f.read(1024*1024),b''):h.update(c)
 return h.hexdigest()
def main():
 if len(sys.argv)!=2:print('Usage: python fi/check_integrity.py <campaign directory>');return 1
 d=pathlib.Path(sys.argv[1]).resolve();err=[]
 try:
  hashes=json.loads((d/'evidence_sha256.json').read_text());m=json.loads((d/'campaign.json').read_text())
  actual={str(x.relative_to(d)).replace('\\','/') for x in (d/'results').rglob('*') if x.is_file()}
  expected={x.replace('\\','/') for x in hashes}
  if actual!=expected:err.append('evidence file inventory mismatch')
  for key,digest in hashes.items():
   p=d/key.replace('\\','/')
   if not p.is_file() or sha(p)!=digest:err.append('evidence digest mismatch '+key)
  if (d/'results/campaign.json').read_text()!=(d/'campaign.json').read_text():err.append('campaign manifest copies differ')
  if sha(d/'run.sh')!=m['script_sha256']:err.append('script digest mismatch')
  for key,digest in m['source_sha256'].items():
   p=ROOT/key.replace('\\','/')
   if not p.is_file() or sha(p)!=digest:err.append('source digest mismatch '+key)
  for key,digest in m['binary_sha256'].items():
   if sha(d/'results'/key)!=digest:err.append('binary digest mismatch '+key)
 except (OSError,ValueError,KeyError,TypeError) as e:err.append(str(e))
 print('INTEGRITY', 'FAIL' if err else 'PASS',f'({len(err)} mismatches)');print('\n'.join(err));return int(bool(err))
if __name__=='__main__':sys.exit(main())
