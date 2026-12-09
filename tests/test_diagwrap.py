"""The car logging launcher must preserve the supervisor/child relationship."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(sys.platform.startswith('linux'), 'POSIX process test')
class DiagwrapTests(unittest.TestCase):
    def test_logging_preserves_parent_pid_arguments_output_and_exit_status(self):
        with tempfile.TemporaryDirectory(prefix='n57-diagwrap-') as tmp:
            folder = Path(tmp)
            # QNX's spawnv shim lets the original wrapper run on the Linux stand.
            (folder/'process.h').write_text('''#include <spawn.h>
extern char **environ;
#define P_NOWAIT 1
static int spawnv(int mode, const char *path, char *const argv[]) {
    pid_t pid; (void)mode;
    return posix_spawn(&pid, path, 0, 0, argv, environ) ? -1 : (int)pid;
}
''')
            wrapper = folder/'n57-render'
            # Redirect the fixed car log path into the temporary test directory.
            source = (ROOT/'tools/diagwrap.c').read_text().replace(
                '/mnt/hbdebug/cicfw/logs', str(folder/'logs'))
            (folder/'wrapper.c').write_text(source)
            subprocess.run(['gcc', '-std=gnu99', '-include', 'sys/stat.h',
                            '-I'+str(folder), str(folder/'wrapper.c'),
                            '-o', str(wrapper)], check=True)
            child = folder/'child.c'
            child.write_text('''#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv) {
    if (argc != 6 || (long)getppid() != strtol(argv[5], 0, 10)) {
        fprintf(stderr, "wrong supervisor parent\\n"); return 91;
    }
    printf("parent preserved; mode=%s\\n", argv[4]);
    fprintf(stderr, "diagnostic stderr preserved\\n");
    return 23;
}
''')
            subprocess.run(['gcc', str(child), '-o', str(wrapper)+'.real'], check=True)
            result = subprocess.run([str(wrapper), '/tmp/session', '/tmp/data',
                                     '/tmp/gfx', '--demo', str(os.getpid())],
                                    capture_output=True, text=True, timeout=5)
            log = (folder/'logs/n57-render.log').read_text()
            self.assertEqual(result.returncode, 23, log)
            self.assertIn('parent preserved; mode=--demo', log)
            self.assertIn('diagnostic stderr preserved', log)


if __name__ == '__main__':
    unittest.main()
