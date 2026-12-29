"""What the mod catalog says and asks about saves that need a mod (runtime/mod_catalog_saves.h): the count, when turning
mods on or off asks, and the words in every menu language.

    python tests/mod_catalog_saves_test.py -v      (needs clang: MSYS2 UCRT64, or XCX_CLANG=<path to clang>)

Builds tests/mod_catalog_saves_check.c with the texts of runtime/ui_text.c.
"""
import os
import re
import subprocess
import tempfile
import unittest
from pathlib import Path

from menu_text_test import tables
from mod_catalog_test import ROOT, clang

LANGS = {'en': 'text_en', 'zh-Hans': 'text_zh_hans'}


def block():
    return {name: {k: v for k, v in entries.items() if k.startswith(('UI_CAT_SN_', 'UI_CAT_NEED_', 'UI_CAT_CONFLICT', 'UI_CAT_VERSION_'))}
            for name, entries in tables().items() if name in LANGS.values()}


class ModCatalogSavesTextTest(unittest.TestCase):
    def test_every_language_takes_the_same_arguments(self):
        texts = block()
        for key, value in texts['text_en'].items():
            self.assertEqual(re.findall(rb'%.', texts['text_zh_hans'].get(key, b'?')), re.findall(rb'%.', value), key)


@unittest.skipUnless(clang(), 'needs clang (MSYS2 UCRT64, or XCX_CLANG)')
class ModCatalogSavesTest(unittest.TestCase):
    def test_rules(self):
        with tempfile.TemporaryDirectory() as tmp:
            lines = ['const char *menu_text(UiTextId id) {']
            for lang, table in LANGS.items():
                lines += [f'    if (!strcmp(lang, "{lang}")) switch (id) {{']
                for key, value in block()[table].items():
                    lines.append('    case %s: return "%s";' % (key, ''.join('\\%03o' % b for b in value)))
                lines += ['    default: break;', '    }']
            lines += ['    return "?";', '}', '']
            Path(tmp, 'mod_catalog_saves_texts.h').write_text('\n'.join(lines), encoding='ascii')
            exe = Path(tmp) / ('mod_catalog_saves_check' + ('.exe' if os.name == 'nt' else ''))
            subprocess.run([clang(), '-O1', '-Wall', '-Wextra', '-Werror', '-I', tmp,
                            str(ROOT / 'tests/mod_catalog_saves_check.c'), '-o', str(exe)], check=True)
            r = subprocess.run([str(exe)], capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=30)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            self.assertIn('ok', r.stdout)


if __name__ == '__main__':
    unittest.main()
