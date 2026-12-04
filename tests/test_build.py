import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
import zipfile
import subprocess
from unittest.mock import patch

ROOT=Path(__file__).resolve().parents[1]

class BuildTests(unittest.TestCase):
    def test_reference_revision_matches_dependency_lock(self):
        spec=importlib.util.spec_from_file_location('reference_prepare',ROOT/'tools/prepare_reference.py')
        prepare=importlib.util.module_from_spec(spec);spec.loader.exec_module(prepare)
        lock=json.loads((ROOT/'dependencies.lock.json').read_text())
        self.assertEqual(prepare.REVISION,lock['ediabaslib_reference']['revision'])
    def test_hung_legacy_toolchain_is_bounded_and_retried(self):
        spec=importlib.util.spec_from_file_location('n57_build',ROOT/'tools/build.py')
        build=importlib.util.module_from_spec(spec);spec.loader.exec_module(build)
        compiler=build.Compiler();compiler.sh4=True
        with patch.object(build.subprocess,'run',side_effect=[subprocess.TimeoutExpired('gcc',45),
                         subprocess.CompletedProcess('gcc',0,'ok','')]) as run:
            self.assertEqual(compiler.run(['-v']),'ok')
            self.assertEqual(run.call_count,2)
            self.assertEqual(run.call_args.kwargs['timeout'],45)
    def test_incomplete_package_is_rejected(self):
        spec=importlib.util.spec_from_file_location('n57_verify',ROOT/'tools/verify_package.py')
        verify=importlib.util.module_from_spec(spec);spec.loader.exec_module(verify)
        with tempfile.TemporaryDirectory() as t:
            path=Path(t)/'bad.zip'
            with zipfile.ZipFile(path,'w') as z:z.writestr('plugins/n57-monitor/plugin.ini','[plugin]\nid=n57-monitor\n')
            with self.assertRaises(ValueError):verify.verify_package(path)

    def test_dependency_hash_is_enforced(self):
        spec=importlib.util.spec_from_file_location('n57_build',ROOT/'tools/build.py')
        build=importlib.util.module_from_spec(spec);spec.loader.exec_module(build)
        with tempfile.TemporaryDirectory() as t:
            path=Path(t)/'fake.tar.gz';path.write_bytes(b'wrong')
            with self.assertRaisesRegex(ValueError,'SHA256'):
                build.prepare_lvgl(path)

if __name__=='__main__':unittest.main()
