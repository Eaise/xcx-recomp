"""The texts and the tutorial of a mod's folder (runtime/folder_text.c, folder_json.c, tutorials_mod.c; docs/mod-folders.md)
through tests/folder_text_check.c:

- every fallback, broken and oversized files, a word's percent sign in a format, a tutorial with missing parts;
- two threads reading while the language changes.

    python tests/folder_text_test.py    (needs clang: MSYS2 UCRT64, or XCX_CLANG=<path to clang>; it skips without one,
                                         unless XCX_REQUIRE_CLANG=1, as on CI, makes that a failure)
"""
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def clang():
    # XCX_CLANG may be a path or a name on PATH (CI's Linux job gives just 'clang')
    found = shutil.which(os.environ.get('XCX_CLANG', '')) or os.environ.get('XCX_CLANG') or shutil.which('clang') or \
        ('C:/msys64/ucrt64/bin/clang.exe' if os.name == 'nt' else None)
    return found if found and Path(found).is_file() else None


class FolderText(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cc = clang()
        if not cc:
            if os.environ.get('XCX_REQUIRE_CLANG'):   # CI: a skip would be a pass that tested nothing
                raise AssertionError('no clang (XCX_CLANG)')
            raise unittest.SkipTest('no clang')
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        tmp, rt = Path(cls.tmp.name), ROOT / 'runtime'
        flags = ['-O1', '-std=gnu17', '-D_GNU_SOURCE', f'-I{rt}', f'-I{rt / "platform"}']
        stub = []
        if os.name != 'nt':   # linux.c's one SDL call, as tests/mod_page_test.py does it
            (tmp / 'sdl' / 'SDL3').mkdir(parents=True)
            (tmp / 'sdl' / 'SDL3' / 'SDL_clipboard.h').write_text('#include <stdbool.h>\nbool SDL_SetClipboardText(const char *t);\n')
            (tmp / 'sdl' / 'sdl_stub.c').write_text('#include <SDL3/SDL_clipboard.h>\n'
                                                    'bool SDL_SetClipboardText(const char *t) { (void)t; return false; }\n')
            stub = [f'-I{tmp / "sdl"}', str(tmp / 'sdl' / 'sdl_stub.c')]
        libs = ['-lwinmm', '-lbcrypt'] if os.name == 'nt' else ['-lpthread', '-lm', '-ldl']
        cls.env = dict(os.environ, PATH=str(Path(cc).parent) + os.pathsep + os.environ.get('PATH', ''))
        check, text = tmp / 'check.o', tmp / 'ui_text.o'
        # our files warning-free; the runtime files they link with keep their own build's flags. The menu's language is the
        # check's own, not the one of the PC's fonts.
        subprocess.run([cc, *flags, '-Wall', '-Wextra', '-Werror', '-Wno-bitwise-instead-of-logical', '-c',
                        str(ROOT / 'tests' / 'folder_text_check.c'), '-o', str(check)], check=True, env=cls.env)
        subprocess.run([cc, *flags, '-Dmenu_lang=ui_text_menu_lang', '-c', str(rt / 'ui_text.c'), '-o', str(text)], check=True, env=cls.env)
        cls.exe = tmp / ('check.exe' if os.name == 'nt' else 'check')
        plat = 'win32' if os.name == 'nt' else 'linux'
        subprocess.run([cc, *flags, *stub, str(check), str(text), str(rt / 'platform' / f'{plat}.c'), str(rt / 'platform' / 'common.c'), *libs, '-o', str(cls.exe)],
                       check=True, env=cls.env)

    def run_check(self, *args):
        r = subprocess.run([str(self.exe), *args], capture_output=True, encoding='utf-8', errors='replace', timeout=60, env=self.env)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)

        return r.stdout

    def test_the_rest(self):
        with tempfile.TemporaryDirectory() as t:
            self.run_check('rest', Path(t).as_posix())


if __name__ == '__main__':
    unittest.main()
