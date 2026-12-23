"""Build only this tree, then test with isolated application settings."""
from pathlib import Path
import os
import subprocess
import sys
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parent
extension = '.exe' if os.name == 'nt' else ''
fixtures = [str(Path(f).resolve(strict=True)) for f in sys.argv[1:]]
with TemporaryDirectory() as sandbox:
    env = dict(os.environ, QT_QPA_PLATFORM='offscreen', XDG_CONFIG_HOME=sandbox,
               XDG_DATA_HOME=sandbox)

    def run(*args):
        subprocess.run(args, cwd=root, check=True, timeout=120, env=env)

    run(sys.executable, 'check_layers.py')
    subprocess.run(['xmake', 'build', '-P', '.', '-a'], cwd=root, check=True)
    run(root / 'build/tests' / ('headless_test' + extension))
    run(root / 'build/tests' / ('connection_commands_test' + extension))
    run(root / 'build/tests' / ('project_session_test' + extension))
    run(root / 'build/tests' / ('canvas_controller_test' + extension))
    run(root / 'build/tests' / ('result_metrics_test' + extension))
    run(root / 'build/tests' / ('process_graph_test' + extension), *fixtures)
    run(root / 'build/tests' / ('equipment_test' + extension), *fixtures)
    app = root / 'build/bin' / ('AutoFlotationSheetRefactor' + extension)
    run(app, '--smoke-test')
    for path in fixtures:
        run(app, '--open-project', path, '--smoke-test')
    print('Validation passed')
