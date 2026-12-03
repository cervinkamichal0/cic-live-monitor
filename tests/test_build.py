import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
import zipfile

ROOT=Path(__file__).resolve().parents[1]

class BuildTests(unittest.TestCase):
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
