"""Raw UDS backend contract; deterministic host transport, no vehicle I/O."""
import os
from pathlib import Path
import subprocess
import unittest

ROOT = Path(__file__).resolve().parents[1]


class TransportBackendTests(unittest.TestCase):
    def test_raw_backend_contract(self):
        out = ROOT / 'out/host/test_transport_backend.exe'
        out.parent.mkdir(parents=True, exist_ok=True)
        cmd = ['gcc', '-std=c99', '-Wall', '-Wextra', '-Werror', '-Iinclude',
               'src/transport.c', 'src/profile.c', 'src/core.c',
               'tests/test_transport_backend.c', '-lm', '-o', str(out)]
        if os.name == 'nt':
            cmd += ['-lws2_32']
        subprocess.run(cmd, cwd=ROOT, check=True)
        subprocess.run([str(out)], cwd=ROOT, check=True, timeout=5)


if __name__ == '__main__':
    unittest.main()
