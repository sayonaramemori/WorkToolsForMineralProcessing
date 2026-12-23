"""Enforce the direct include graph declared in xmake.lua before compilation."""
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parent
config = (root / 'xmake.lua').read_text()
layers = {}
for row in re.findall(r'^    \{("[^}]+)\},$', config, re.M):
    name, *deps = re.findall(r'"(\w+)"', row)
    if name in layers or not set(deps) <= layers.keys():
        sys.exit(f'{name}: duplicate or forward dependency in xmake.lua')
    layers[name] = set(deps)
if 'app' not in layers:
    sys.exit('Layer manifest missing')
headers = {}
sources = []
for path in root.glob('*/**/*'):
    if path.suffix not in ('.h', '.cpp', '.hpp', '.cc'):
        continue
    layer, section, *parts = path.relative_to(root).parts
    if layer in ('build', '.xmake', 'tests'):
        continue
    if layer not in layers or section not in ('include', 'private') or path.is_symlink():
        sys.exit(f'Invalid source path: {path}')
    sources.append((path, layer, section))
    key = '/'.join(parts)
    if path.suffix in ('.h', '.hpp'):
        if key in headers:
            sys.exit(f'Duplicate header: {key}')
        headers[key] = (layer, section)
errors = []
for path, layer, section in sources:
    for number, line in enumerate(path.read_text().splitlines(), 1):
        match = re.match(r'\s*#\s*include\s*([<"])([^>"]+)', line)
        if not match:
            continue
        delimiter, key = match.groups()
        invalid = '..' in key or key.startswith('/') or key.endswith('.cpp')
        if key in headers:
            other, scope = headers[key]
            if other != layer:
                invalid |= other not in layers[layer] or scope != 'include'
            invalid |= section == 'include' and scope == 'private'
        elif delimiter == '"' or key.startswith('src/'):
            invalid = True
        if invalid:
            errors.append(f'{path.relative_to(root)}:{number}: forbidden include {key}')
if errors:
    sys.exit('\n'.join(errors))
print(f'{len(layers)} layers, {len(sources)} files: direct includes OK')
