"""Run the standalone suites with fixed inputs. Extra project paths are startup checks only."""
import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parent
extension = '.exe' if os.name == 'nt' else ''
samples = [Path(path).resolve(strict=True) for path in sys.argv[1:]]
manifest = root / 'tests/fixtures/projects.qrc'
fixtures = [(manifest.parent / node.text).resolve(strict=True)
            for node in ET.parse(manifest).iter('file')]
if not fixtures:
    sys.exit('Missing regression fixtures')

# Discover only registered targets, never stale binaries in build/tests.
config = (root / 'xmake.lua').read_text(encoding='utf-8')
targets = re.findall(r'^(?:target|regression)\("([a-z0-9_]+_test)"', config, re.MULTILINE)
suites = {path.name for path in (root / 'tests/regression').glob('*_test') if path.is_dir()}
if not suites or not suites.issubset(targets) or len(targets) != len(set(targets)):
    sys.exit('Check regression target declarations in xmake.lua')

with TemporaryDirectory() as sandbox:
    env = dict(os.environ, QT_QPA_PLATFORM='offscreen', XDG_CONFIG_HOME=sandbox,
               XDG_DATA_HOME=sandbox)

    def run(*args):
        subprocess.run(args, cwd=root, check=True, timeout=120, env=env)

    run(sys.executable, 'check_layers.py')
    subprocess.run(['xmake', 'build', '-P', '.', '-a'], cwd=root, check=True)
    for name in targets:
        inputs = fixtures if name in ('process_graph_test', 'equipment_test', 'project_codec_test') else []
        run(root / 'build/tests' / (name + extension), *inputs)
        print(f'{name}: PASS', flush=True)

    app = root / 'build/bin' / ('AutoFlotationSheetRefactor' + extension)
    run(app, '--smoke-test')
    for path in dict.fromkeys(fixtures + samples):
        run(app, '--open-project', path, '--smoke-test')
        print(f'Startup {path.name}: PASS', flush=True)
    print(f'Validation passed ({len(targets)} tests)')
