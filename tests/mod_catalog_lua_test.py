"""A Lua mod's settings on its mod catalog page: runtime/mod_catalog_lua.h's states, its texts in every
language, and that F1 > Mods no longer draws a "Lua mod settings" section.

    python tests/mod_catalog_lua_test.py -v      (the state check needs clang: MSYS2 UCRT64, or XCX_CLANG=<path>)

Builds tests/mod_catalog_lua_check.c, which includes runtime/mod_catalog_lua.c.
"""
import re
import subprocess
import tempfile
import unittest
from pathlib import Path

from menu_text_test import tables
from mod_catalog_test import ROOT, clang


class ModCatalogLuaTextTest(unittest.TestCase):
    def test_every_language_has_the_texts(self):
        texts = {name: {k: v for k, v in entries.items() if k.startswith('UI_CAT_LUA_')}
                 for name, entries in tables().items() if name in ('text_en', 'text_zh_hans')}
        english = texts['text_en']
        self.assertEqual(len(english), 9)
        for name in ('text_zh_hans',):
            self.assertEqual(sorted(texts[name]), sorted(english), name)
            for key, value in english.items():
                self.assertTrue(texts[name][key], f'{name} {key}')
                self.assertEqual(re.findall(rb'%.', texts[name][key]), re.findall(rb'%.', value), f'{name} {key}')


@unittest.skipUnless(clang(), 'needs clang (MSYS2 UCRT64, or XCX_CLANG)')
class ModCatalogLuaStateTest(unittest.TestCase):
    def test_states(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / 'mod_catalog_lua_check.exe'
            subprocess.run([clang(), '-O1', '-Wall', '-Wextra', '-Werror', str(ROOT / 'tests/mod_catalog_lua_check.c'),
                            '-o', str(exe)], check=True)
            r = subprocess.run([str(exe)], capture_output=True, text=True, timeout=30)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            self.assertIn('ok', r.stdout)


if __name__ == '__main__':
    unittest.main()
