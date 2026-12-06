from pathlib import Path
import hashlib
base=Path(__file__).resolve().parent
manifest=base/'SHA256SUMS.txt'
seen=set()
for line in manifest.read_text(encoding='utf8').splitlines():
    expected,relative=line.split('  ',1)
    path=(base/relative).resolve()
    if not path.is_relative_to(base) or path in seen:
        raise ValueError(f'Invalid or duplicate member {relative}')
    with path.open('rb') as stream:
        observed=hashlib.file_digest(stream,'sha256').hexdigest()
    if observed!=expected:
        raise ValueError(f'Hash mismatch for {relative}')
    seen.add(path)
actual={p.resolve() for p in base.rglob('*') if p.is_file() and p!=manifest}
if seen!=actual:
    raise ValueError('Manifest and folder inventory differ')
print(f'Verified {len(seen)} files')
