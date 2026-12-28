"""The pad and the keyboard in turns in the F1 menu: a key after the pad's Y ended the game (runtime/ui/menu_nav.h).

    python tests/menu_nav_test.py        (needs clang: MSYS2 UCRT64, or XCX_CLANG=<path to clang>)

Builds tests/menu_nav_check.cpp with Dear ImGui, as the game does. No game or window.
"""
import os
import subprocess
import tempfile
import unittest
from pathlib import Path

from mods_priority_test import ROOT, clangxx


@unittest.skipUnless(clangxx(), 'needs clang (MSYS2 UCRT64, or XCX_CLANG)')
class MenuNavTest(unittest.TestCase):
    def test_a_key_after_a_button(self):
        rt = ROOT / 'runtime'
        im = rt / 'third_party' / 'imgui'
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / ('menu_nav_check' + ('.exe' if os.name == 'nt' else ''))
            subprocess.run([clangxx(), '-std=gnu++17', '-O0', '-w', f'-I{rt}', f'-I{im}', str(ROOT / 'tests/menu_nav_check.cpp'),
                            *[str(im / f'{n}.cpp') for n in ('imgui', 'imgui_draw', 'imgui_tables', 'imgui_widgets')],
                            '-o', str(exe)] + (['-static'] if os.name == 'nt' else []), check=True)
            r = subprocess.run([str(exe)], capture_output=True, text=True, encoding='utf-8', timeout=120)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)

    def test_the_menu_uses_it(self):
        text = (ROOT / 'runtime/ui/menu.cpp').read_text(encoding='utf-8')
        self.assertEqual(text.count('menu_nav_setup();'), text.count('ImGui::CreateContext();'))


if __name__ == '__main__':
    unittest.main()
