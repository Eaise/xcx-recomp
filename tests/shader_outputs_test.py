"""Exercise the optional shader snapshot with invented pairs only."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import pack_shader_cache as cache


class ShaderOutputs(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        build = tempfile.TemporaryDirectory()
        cls.addClassCleanup(build.cleanup)
        cls.exe = Path(build.name) / ('reader.exe' if os.name == 'nt' else 'reader')
        rt = ROOT / 'runtime'
        plat = 'win32' if os.name == 'nt' else 'linux'
        libs = ['-lwinmm', '-lbcrypt'] if os.name == 'nt' else ['-lpthread', '-lm', '-ldl']
        cc = os.environ.get('XCX_CLANG') or shutil.which('clang') or 'C:/msys64/ucrt64/bin/clang.exe'
        subprocess.run([cc, '-O2', '-Wall', '-Werror=implicit-function-declaration', f'-I{rt}', f'-I{rt / "platform"}',
                        str(ROOT / 'tests/shader_outputs_check.c'), str(rt / 'sha256.c'),
                        str(rt / f'platform/{plat}.c'), str(rt / 'platform/common.c'), *libs, '-o', str(cls.exe)],
                       check=True)

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.path = self.root / cache.NAME
        for n in (7, 2, 19):
            base = self.root / (bytes([n]) + bytes(31)).hex()
            base.with_suffix('.spv').write_bytes(bytes([n]) * 20)
            base.with_suffix('.res.json').write_text(f'[{n}]')

    def read(self, n):
        return subprocess.check_output([self.exe, self.path, str(n)], text=True)

    def test_pairs_and_miss(self):
        self.assertEqual(self.read(2), 'miss')
        self.assertEqual(cache.pack(self.root), 3)
        for n in (2, 7, 19):
            self.assertEqual(self.read(n), f'20 {len(str(n)) + 2} {n} [{n}]')
        self.assertEqual(self.read(4), 'miss')

    def test_rebuild_keeps_loose_files_and_skips_partial_pairs(self):
        cache.pack(self.root)
        text = self.root / ('07' + '00' * 31 + '.res.json')
        text.unlink()
        self.assertEqual(cache.pack(self.root), 2)
        self.assertEqual(self.read(7), 'miss')
        self.assertEqual(len(list(self.root.glob('*.spv'))), 3)

    def test_reject_damage(self):
        cache.pack(self.root)
        data = self.path.read_bytes()
        for pos in (0, 8, 12, 16, 16 + 32, 16 + 40, 16 + 44, 16 + 48, 16 + 3 * cache.STRIDE):
            with self.subTest(pos=pos):
                bad = bytearray(data)
                bad[pos] ^= 1
                self.path.write_bytes(bad)
                self.assertEqual(self.read(2), 'miss')
        for size in (0, 15, 16, len(data) - 1):
            self.path.write_bytes(data[:size])
            self.assertEqual(self.read(19), 'miss')

    def test_foreign_destination(self):
        self.path.write_bytes(b'unrelated')
        with self.assertRaises(ValueError):
            cache.pack(self.root)
        self.assertEqual(self.path.read_bytes(), b'unrelated')


if __name__ == '__main__':
    unittest.main()
