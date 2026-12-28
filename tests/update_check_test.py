"""runtime/update_check.c: the in-game update check's data layer (JSON reader, version compare, release filtering,
skip, critical marker, digests, launcher refusal, due logic, state file, the last check's outcome and its reason, the
one-minute limit on Check now and its hour after the rate limit), and runtime/mod_fetch.c's reading of response headers
(tests/mod_fetch_check.c).

tests/update_check_check.c includes the runtime file, stubs the settings and the download, and reads the hand-written
release list in tests/update_check/feed.json. Needs clang (MSYS2 UCRT64, or XCX_CLANG=<path>, or Setup's llvm).
"""
import os
import shutil
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def clang():
    found = os.environ.get('XCX_CLANG') or shutil.which('clang') or ('C:/msys64/ucrt64/bin/clang.exe' if os.name == 'nt' else None)
    return found if found and Path(found).is_file() else None


@unittest.skipUnless(clang(), 'needs clang (MSYS2 UCRT64)')
class UpdateCheck(unittest.TestCase):
    def test_update_check(self):
        rt = ROOT / 'runtime'
        plat = 'win32' if os.name == 'nt' else 'linux'
        libs = ['-lwinmm', '-lbcrypt'] if os.name == 'nt' else ['-lpthread', '-lm', '-ldl']
        with tempfile.TemporaryDirectory() as td:
            t = Path(td)
            exe = t / ('update_check_check' + ('.exe' if os.name == 'nt' else ''))
            subprocess.run([clang(), '-O1', '-Wall', '-Wextra', '-Werror=implicit-function-declaration', f'-I{rt}',
                            f'-I{rt / "platform"}', str(ROOT / 'tests/update_check_check.c'),
                            str(rt / f'platform/{plat}.c'), str(rt / 'platform/common.c'), *libs, '-o', str(exe)], check=True)
            work = t / 'work'
            work.mkdir()
            shutil.copy(ROOT / 'tests/update_check/feed.json', work / 'feed.json')
            r = subprocess.run([str(exe), str(work), str(work)], capture_output=True, text=True, timeout=120)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            self.assertIn('ok ', r.stdout)
            print(r.stdout.strip())

    def fetch_exe(self, t):
        """tests/mod_fetch_check.c built in t."""
        rt = ROOT / 'runtime'
        plat = 'win32' if os.name == 'nt' else 'linux'
        libs = ['-lwinmm', '-lbcrypt', '-lwinhttp'] if os.name == 'nt' else ['-lpthread', '-lm', '-ldl']
        stub = []
        if os.name != 'nt':
            sdl = t / 'sdl'
            (sdl / 'SDL3').mkdir(parents=True)
            (sdl / 'SDL3' / 'SDL_clipboard.h').write_text('#include <stdbool.h>\nbool SDL_SetClipboardText(const char *t);\n')
            (sdl / 'sdl_stub.c').write_text('#include <SDL3/SDL_clipboard.h>\nbool SDL_SetClipboardText(const char *t) { (void)t; return false; }\n')
            stub = [f'-I{sdl}', str(sdl / 'sdl_stub.c')]
        exe = t / ('mod_fetch_check' + ('.exe' if os.name == 'nt' else ''))
        subprocess.run([clang(), '-O1', '-Wall', '-Wextra', '-Werror=implicit-function-declaration', f'-I{rt}',
                        f'-I{rt / "platform"}', *stub, str(ROOT / 'tests/mod_fetch_check.c'),
                        str(rt / f'platform/{plat}.c'), str(rt / 'platform/common.c'), *libs, '-o', str(exe)], check=True)
        return exe

    def test_fetch_headers(self):
        # runtime/mod_fetch.c's reading of response headers (status, rate limit) for the status window's reasons
        with tempfile.TemporaryDirectory() as td:
            r = subprocess.run([str(self.fetch_exe(Path(td)))], capture_output=True, text=True, timeout=60)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            self.assertIn('ok ', r.stdout)
            print(r.stdout.strip())

    def fetch(self, curl, max_, url='https://x.test/a.zip'):
        """A download through curl, a shell script whose $out is the file to write and whose $@ are its arguments: what
        mod_fetch says, the file (None: gone) and the arguments."""
        with tempfile.TemporaryDirectory() as td:
            t = Path(td)
            exe = self.fetch_exe(t)
            (t / 'bin').mkdir()
            fake = t / 'bin' / 'curl'
            fake.write_text('#!/bin/sh\nprintf \'%s\\n\' "$@" > "' + str(t / 'args') + '"\nfor a; do [ "$last" = -o ] && out=$a; last=$a; done\n' + curl)
            fake.chmod(0o755)
            env = dict(os.environ, PATH=f'{t / "bin"}:{os.environ["PATH"]}')
            r = subprocess.run([str(exe), url, str(t / 'got'), str(max_)], capture_output=True, text=True, timeout=60, env=env)
            got = (t / 'got').read_bytes() if (t / 'got').exists() else None
            return r.stdout.strip(), got, (t / 'args').read_text().splitlines()

    @unittest.skipIf(os.name == 'nt', 'Windows downloads without curl')
    def test_a_link_is_one_address(self):
        """curl takes [1-3] and {a,b} in an address as a pattern, and one mod's link as several downloads."""
        said, got, args = self.fetch('printf abc > "$out"\n', 3, 'https://x.test/mod[1-3]{a,b}.zip')
        self.assertEqual((said, got), ('saved', b'abc'))
        self.assertEqual((args[0], args[-1]), ('-q', 'https://x.test/mod[1-3]{a,b}.zip'))
        self.assertIn('--globoff', args)

    @unittest.skipIf(os.name == 'nt', 'Windows counts the bytes itself')
    def test_no_more_than_the_library_says(self):
        """A curl that takes a server's word for the length lets a longer file through: what arrived counts, while it still
        comes in and at its end."""
        big = 'the file is larger than the library says'
        self.assertEqual(self.fetch('printf abc > "$out"\n', 3)[:2], ('saved', b'abc'))
        self.assertEqual(self.fetch('printf abcd > "$out"\n', 3)[:2], (big, None))
        endless = 'n=0; while [ $n -lt 300 ]; do printf %01000d 0 >> "$out"; n=$((n + 1)); sleep 0.1; done\n'   # 30 s of it
        start = time.monotonic()
        self.assertEqual(self.fetch(endless, 5000)[:2], (big, None))
        self.assertLess(time.monotonic() - start, 25)


if __name__ == '__main__':
    unittest.main()
