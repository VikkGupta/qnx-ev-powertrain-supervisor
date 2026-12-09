"""Verify exact release files in Git index, including original manifest and target evidence."""
import hashlib,json,pathlib,subprocess,sys
r=pathlib.Path(__file__).resolve().parents[1]
def git(*args):return subprocess.check_output(['git',*args],cwd=r)
root=pathlib.Path(git('rev-parse','--show-toplevel').decode().strip()).resolve()
prefix=r.relative_to(root).as_posix()+'/'
manifest=r/'GIT_RELEASE_SHA256.json'
m=json.loads(manifest.read_text());m[manifest.name]=hashlib.sha256(manifest.read_bytes()).hexdigest()
expected={prefix+k for k in m}
indexed=set(git('ls-files','-z','--','.').decode().rstrip('\0').split('\0'))
# ls-files from subdirectory is relative; use full-name.
indexed=set(git('ls-files','--full-name','-z','--','.').decode().rstrip('\0').split('\0'))
staged=set(filter(None,git('diff','--cached','--name-only','--no-renames','-z','--',':/').decode().split('\0')))
bad=[]
for path,digest in m.items():
 try:
  if hashlib.sha256(git('show',':'+prefix+path)).hexdigest()!=digest:bad.append(path)
 except subprocess.CalledProcessError:bad.append(path)
if indexed!=expected:bad.append('Index missing/extra: '+str(sorted(expected-indexed))+ ' / '+str(sorted(indexed-expected)))
if staged!=expected:bad.append('Staged missing/extra: '+str(sorted(expected-staged))+' / '+str(sorted(staged-expected)))
print(f'Expected {len(expected)} release files; staged {len(staged)} files; discrepancies {len(bad)}')
for x in bad:print(x)
raise SystemExit(bool(bad))
