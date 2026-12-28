"""A mod folder is never lost to an install, an update or a failure half way (runtime/mod_library.c):
which version is newer, whose files a folder holds, the question before one is replaced, and a list the library has moved
on from. The game's code runs in tests/mod_library_scan.c.

    python tests/mod_library_keep_test.py
"""
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path[:0] = [str(ROOT), str(ROOT / 'tests')]

import mods_manager_test as base  # noqa: E402

# (the library's version, the installed copy's, whether the library's is newer)
VERSIONS = [
    ('1.10', '1.9', 1), ('1.9', '1.10', 0), ('2', '1.99.99', 1), ('1.0', '1.0.0', 0), ('1.0.0', '1', 0), ('1.0.1', '1', 1),
    ('v1.2', '1.1', 1), ('V1.2', 'v1.2', 0), (' 1.2 ', '1.2', 0), ('01.02', '1.2', 0), ('1.2', '1.3', 0),
    ('20261222', '20261221', 1), ('2026-12-22', '2026-12-3', 1), ('2026.1.1', '2026-01-01', 0), ('1.0-2', '1.0', 1),
    ('99999999999999999999.1', '99999999999999999999.0', 1), ('99999999999999999998', '99999999999999999999', 0),
    # before a release
    ('1.0', '1.0-beta', 1), ('1.0-beta', '1.0', 0), ('1.0-beta2', '1.0-beta', 1), ('1.0 beta 10', '1.0-beta9', 1),
    ('1.0-rc1', '1.0-beta9', 1), ('1.0-beta', '1.0-alpha', 1), ('1.0a1', '1.0-alpha.1', 0), ('1.0b2', '1.0a9', 1),
    ('1.0-alpha', '1.0-dev', 1), ('1.0-rc', '1.0-preview', 1), ('1.1-beta', '1.0', 1), ('1.0', '1.1-beta', 0),
    # a letter after the number is a revision of it
    ('1.2a', '1.2', 1), ('1.2b', '1.2a', 1), ('1.2', '1.2a', 0), ('1.3', '1.2z', 1), ('1.2B', '1.2b', 0),
    ('1.0+build7', '1.0+build5', 0), ('1.1+x', '1.0', 1),
    # words nobody can order: the numbers decide when they differ
    ('1.0-hotfix', '1.0', 0), ('1.0', '1.0-hotfix', 0), ('1.1-hotfix', '1.0', 1), ('1.0 final', '1.0-final', 0),
    # unreadable: never newer
    ('', '1.0', 0), ('1.0', '', 0), ('', '', 0), ('newest', '1.0', 0), ('2.0', 'old', 0), ('.5', '0.1', 0), ('vv2', '1', 0),
    ('\u0662', '1', 0), ('1' * 40, '1' * 31, 0),   # the 31 bytes a row holds
]
INI = b'id=%s\nname=A mod\nversion=1.0.0\napi=2\nlanguage=lua55-basic-v1\n'
WORK = {'mod.json': b'{"name": "Shelf", "author": "a", "version": "0.9", "logic": {}}', 'notes/todo.txt': b'my work',
        'pictures/cover.jpg': b'not saved anywhere else'}


def tree(folder):
    """{path below folder: bytes}, without the library.ini an install writes."""
    folder = Path(folder)
    return {p.relative_to(folder).as_posix(): p.read_bytes() for p in folder.rglob('*') if p.is_file() and p.name != 'library.ini'}


def put(folder, files):
    for name, data in files.items():
        p = Path(folder) / name
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(data)


def hosted(id_, version, files=None, **more):
    # what the game took in stays in place while it runs
    files = files or {'mod.json': b'{"logic": {}, "applies": "restart", "version": "%s"}' % version.encode(), 'README.md': b'read me ' + version.encode()}
    entry, at = base.ModsTest.hosted(id_, files, kind='romfs', **more)
    return dict(entry, version=version), at


class Both:
    """The routes, for the game (Game): self.library(entries, files) is what the library has now,
    self.install(id, answer) an install with the player's answer (None: not asked, or asked and left open)."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.dest = Path(self.tmp.name) / 'XCX'
        self.root = self.dest / 'mods'
        self.root.mkdir(parents=True)
        self.lib = Path(self.tmp.name) / 'lib'
        self.lib.mkdir()

    def library(self, *entries, name='index-4.json'):
        for _, files in entries:
            put(self.lib, files)
        (self.lib / name).write_text(json.dumps({'format': 4, 'mods': [e for e, _ in entries]}), encoding='utf-8')

    def kept(self):
        """The trees in mods/.previous."""
        at = self.root / '.previous'
        return [tree(p) for p in sorted(at.iterdir())] if at.is_dir() else []

    def leftovers(self):
        return sorted(p.name for p in self.root.iterdir() if p.name.startswith('.') and p.name != '.previous')

    def everywhere(self, files):
        """Whether these files are whole somewhere the next start does not delete."""
        return files in [tree(p) for p in self.root.iterdir() if p.is_dir()] + self.kept()

    # ---- versions

    def test_which_version_is_newer(self):
        got = self.newer([(a, b) for a, b, _ in VERSIONS])
        self.assertEqual([(a, b, g) for (a, b, _), g in zip(VERSIONS, got)], VERSIONS)

    def test_update_is_offered_only_for_a_newer_version(self):
        self.library(hosted('shelf', '1.9'))
        self.assertEqual(self.install('shelf'), '')
        for version, offered in (('1.10', True), ('1.9', False), ('1.8', False), ('', False), ('soon', False)):
            self.library(hosted('shelf', version))
            self.assertEqual(self.updates(), ['shelf'] if offered else [], version)

    def test_a_folder_by_hand_says_its_version_in_mod_json(self):
        put(self.root / 'shelf', WORK)
        self.library(hosted('shelf', '1.0'))
        self.assertEqual(self.updates(), ['shelf'])
        self.library(hosted('shelf', '0.9'))
        self.assertEqual(self.updates(), [])

    # ---- the question

    def test_a_folder_by_hand_is_replaced_only_on_a_yes_and_kept(self):
        put(self.root / 'shelf', WORK)
        self.library(hosted('shelf', '1.0'))
        self.assertEqual(self.install('shelf'), 'hand')
        self.assertEqual((tree(self.root / 'shelf'), self.kept(), self.leftovers()), (WORK, [], []))
        self.assertEqual(self.install('shelf', False), 'hand')
        self.assertEqual((tree(self.root / 'shelf'), self.kept(), self.leftovers()), (WORK, [], []))
        self.assertEqual(self.install('shelf', True), 'hand')
        self.assertEqual(tree(self.root / 'shelf')['README.md'], b'read me 1.0')
        self.assertEqual((self.kept(), self.leftovers()), ([WORK], []))
        # the new copy is the library's: the next update asks nothing and keeps nothing more
        self.library(hosted('shelf', '1.1'))
        self.assertEqual(self.install('shelf'), '')
        self.assertEqual(tree(self.root / 'shelf')['README.md'], b'read me 1.1')
        self.assertEqual((self.kept(), self.leftovers()), ([WORK], []))

    def test_a_copy_changed_after_its_install_is_asked_about(self):
        change = {'an edit': lambda f: (f / 'README.md').write_bytes(b'read me 9.9'),
                  'a file more': lambda f: put(f, {'pictures/new.png': b'mine'}),
                  'a file less': lambda f: (f / 'README.md').unlink(),
                  'a name': lambda f: (f / 'README.md').rename(f / 'README2.md')}
        for what, edit in change.items():
            with self.subTest(what):
                shutil.rmtree(self.root)
                self.root.mkdir()
                self.library(hosted('shelf', '1.0'))
                self.assertEqual(self.install('shelf'), '')
                edit(self.root / 'shelf')
                mine = tree(self.root / 'shelf')
                self.library(hosted('shelf', '1.1'))
                self.assertEqual(self.install('shelf'), 'changed')
                self.assertEqual(tree(self.root / 'shelf'), mine)
                self.assertEqual(self.install('shelf', True), 'changed')
                self.assertEqual(self.kept(), [mine])

    def test_files_the_desktop_leaves_are_no_change(self):
        self.library(hosted('shelf', '1.0'))
        self.install('shelf')
        put(self.root / 'shelf', {'Thumbs.db': b'x', 'pictures/.DS_Store': b'x', 'desktop.ini': b'x'})
        self.library(hosted('shelf', '1.1'))
        self.assertEqual(self.install('shelf'), '')
        self.assertEqual(self.kept(), [])

    def test_a_copy_from_an_older_build_is_asked_about_once(self):
        # installed by a manager that kept no record of the files: nobody can tell whether they were changed
        put(self.root / 'shelf', dict(WORK, **{'library.ini': b'name = Shelf\nauthor = a\nversion = 0.9\nkind = romfs\nsource = library\n'}))
        self.library(hosted('shelf', '1.0'))
        self.assertEqual(self.install('shelf'), 'unknown')
        self.assertEqual(self.install('shelf', True), 'unknown')
        self.assertEqual(self.kept(), [WORK])
        self.library(hosted('shelf', '1.1'))
        self.assertEqual(self.install('shelf'), '')

    def test_another_mod_with_the_same_id(self):
        old = b'name = %s\nauthor = %s\nversion = 1.0\nkind = romfs\nsource = %s\n'
        cases = [   # the folder's library.ini, the entry's more, the question
            (old % (b'Rock Garden', b'bob', b'folder'), {}, 'other'),
            (old % (b'Shelf', b'bob', b'folder'), {}, 'other'),            # another author
            (old % (b'SHELF!', b'A', b'folder'), {}, 'hand'),              # the same but for case and punctuation
            (old % (b'shelf', b'', b'folder'), {}, 'hand'),                # only the id: no name to compare
            (old % (b'Rock Garden', b'a', b'library'), {}, 'unknown'),     # the library's own id: a new name of one mod
            (old % (b'Rock Garden', b'a', b'https://example.invalid/1'), {'homepage': 'https://example.invalid/1'}, 'unknown'),
            (old % (b'Shelf', b'a', b'https://example.invalid/1'), {'homepage': 'https://example.invalid/2'}, 'unknown'),   # moved
            (old % (b'Shelf', b'', b'https://example.invalid/1'), {'homepage': 'https://example.invalid/2'}, 'other'),   # two listings
        ]
        for ini, more, asks in cases:
            with self.subTest(ini):
                shutil.rmtree(self.root)
                put(self.root / 'shelf', {'mod.json': b'{"logic": {}}', 'library.ini': ini})
                self.library(hosted('shelf', '2.0', **more))
                self.assertEqual(self.install('shelf'), asks)
                self.assertEqual((self.root / 'shelf' / 'library.ini').read_bytes(), ini)
        shutil.rmtree(self.root)
        put(self.root / 'shelf', {'mod.json': b'{"logic": {}, "name": "Rock Garden", "card": {"author": "bob"}}'})
        self.library(hosted('shelf', '2.0'))
        self.assertEqual(self.install('shelf'), 'other')   # said by its mod.json
        self.assertIn('Rock Garden', self.said)
        self.assertIn('bob', self.said)

    def test_another_mod_is_kept_even_when_nobody_changed_it(self):
        self.library(hosted('shelf', '1.0', homepage='https://example.invalid/1'))
        self.install('shelf')
        mine = tree(self.root / 'shelf')
        new = hosted('shelf', '2.0', homepage='https://example.invalid/2')
        new[0]['name'] = 'Rock Garden'
        self.library(new)
        self.assertEqual(self.install('shelf'), 'other')
        self.assertEqual(self.install('shelf', True), 'other')
        self.assertEqual(self.kept(), [mine])

    def test_a_linked_working_copy(self):
        work = Path(self.tmp.name) / 'work'
        put(work, WORK)
        try:
            if os.name == 'nt':
                subprocess.run(['cmd', '/c', 'mklink', '/J', str(self.root / 'shelf'), str(work)], check=True, capture_output=True)
            else:
                (self.root / 'shelf').symlink_to(work, target_is_directory=True)
        except (OSError, subprocess.CalledProcessError):
            self.skipTest('no links here')
        self.library(hosted('shelf', '1.0'))
        self.assertEqual(self.install('shelf'), 'hand')
        self.assertEqual(self.install('shelf', True), 'hand')
        self.assertEqual(tree(work), WORK)
        self.assertEqual(tree(self.root / 'shelf')['README.md'], b'read me 1.0')

    # ---- failures half way

    def test_a_bad_download_leaves_the_copy(self):
        self.library(hosted('shelf', '1.0'))
        self.install('shelf')
        before = tree(self.root / 'shelf')
        self.library(hosted('shelf', '1.1'))
        put(self.lib, {'mods/shelf/README.md': b'read me x.x'})
        self.assertEqual(self.install('shelf'), 'failed')
        self.assertEqual((tree(self.root / 'shelf'), self.leftovers()), (before, []))

    def test_the_managers_own_file_is_no_change(self):
        self.library(hosted('shelf', '1.0'))
        self.install('shelf')
        ini = self.root / 'shelf' / 'library.ini'
        ini.write_bytes(b'description = d\r\n' + ini.read_bytes() + b'later = 1\n')
        self.library(hosted('shelf', '1.1'))
        self.assertEqual(self.install('shelf'), '')

    def test_one_checksum_for_a_folder_in_both(self):
        # what the record says of a folder with names that sort differently by case, by letter and by folder
        mine = {'Zeta.txt': b'1', 'alpha.txt': b'2', 'Alpha2.txt': b'3', '\u00c9t\u00e9.txt': b'4', 'a-b.png': b'5', 'a/b.png': b'6',
                'a/B2.png': b'7', 'a.png': b'', 'in/library.ini': b'the mod\'s own', 'mod.json': b'{}'}
        put(self.root / 'shelf', mine)
        digest = hashlib.sha256(b''.join(n.encode() + b'\0' + hashlib.sha256(mine[n]).hexdigest().encode() + b'\n'
                                         for n in sorted(mine, key=str.encode))).hexdigest()
        put(self.root / 'shelf', {'library.ini': b'name = Shelf\nauthor = a\nversion = 0.9\nkind = romfs\nsource = library\ncontent = '
                                                 + digest.encode() + b'\n'})
        self.library(hosted('shelf', '1.0'))
        self.assertEqual(self.install('shelf'), '')

    def test_an_update_that_stopped_halfway(self):
        old = {'README.md': b'the old version', 'mod.json': b'{}'}
        half = {'README.md': b'the old version'}
        ini = b'name = Shelf\nauthor = a\nversion = 0.9\nkind = romfs\nsource = library\n'
        on = self.root / 'romfs-enabled.txt'

        def left(*folders, enabled=True, there=False):
            shutil.rmtree(self.root)
            for name, files in folders:
                put(self.root / name, dict(files, **{'library.ini': ini}))
            if there:
                put(self.root / 'shelf', {'mod.json': b'{"version": "1.0"}'})
            on.write_text('shelf\n' if enabled else '', encoding='utf-8')
            self.start()
            self.assertEqual((self.leftovers(), on.read_text().split()), ([], ['shelf'] if enabled else []))
            kept = self.root / '.previous'
            return tree(self.root / 'shelf'), sorted(p.name.split('~')[0] + '~' * ('~' in p.name) for p in kept.iterdir()) if kept.is_dir() else []
        # after the first rename: the old version is back, on or off as it was; the newest one of two
        for enabled in (True, False):
            self.assertEqual(left(('.was-shelf-1700000000001', old), enabled=enabled), (old, []))
        self.assertEqual(left(('.was-shelf-1700000000001', half), ('.keep-shelf-1700000000002', old)), (old, ['shelf']))
        # after the second: the new version stays, and what was somebody's is kept
        new = {'mod.json': b'{"version": "1.0"}'}
        self.assertEqual(left(('.keep-shelf-1700000000001', old), there=True), (new, ['shelf']))
        # a removal: gone stays gone, whatever is left of it
        self.assertEqual(left(('.gone-shelf-1700000000001', half), enabled=False), ({}, []))
        # an older build's name for both: a removal takes the mod off the lists first
        self.assertEqual(left(('.old-shelf-1700000000001', old)), (old, []))
        self.assertEqual(left(('.old-shelf-1700000000001', half), enabled=False), ({}, ['shelf~']))
        self.assertEqual(left(('.old-shelf-1700000000001', half), there=True), (new, ['shelf~']))

    def test_a_kept_folder_is_never_replaced(self):
        for i, mine in enumerate((WORK, {'mod.json': b'{}', 'a.txt': b'2'}, {'mod.json': b'{}', 'a.txt': b'3'})):
            shutil.rmtree(self.root / 'shelf', ignore_errors=True)
            put(self.root / 'shelf', mine)
            self.library(hosted('shelf', f'1.{i}'))
            self.assertEqual(self.install('shelf', True), 'hand')
            self.start()
        self.assertEqual(tree(self.root / '.previous' / 'shelf'), WORK)   # the first has the plain name
        self.assertEqual(len(self.kept()), 3)
        self.library(hosted('shelf', '2.0'))
        self.assertEqual(self.install('shelf'), '')   # an update of the library's copy leaves them all
        self.assertEqual((len(self.kept()), tree(self.root / '.previous' / 'shelf')), (3, WORK))

    def test_a_removed_mod_stays_gone(self):
        self.library(hosted('shelf', '1.0'))
        self.install('shelf')
        self.remove('shelf')
        self.start()
        self.assertEqual((tree(self.root / 'shelf'), self.kept(), self.leftovers()), ({}, [], []))

    def test_every_rename_that_fails_or_never_returns(self):
        for hand in (False, True):
            for how in ('fail', 'crash'):
                for nth in range(1, 5):
                    with self.subTest(hand=hand, how=how, nth=nth):
                        shutil.rmtree(self.root)
                        self.root.mkdir()
                        self.library(hosted('shelf', '1.0'))
                        put(self.root / 'shelf', WORK) if hand else self.install('shelf')
                        mine = tree(self.root / 'shelf')
                        self.library(hosted('shelf', '1.1'))
                        self.install('shelf', True, broken=(how, nth))
                        self.start()   # the next start tidies up
                        now = tree(self.root / 'shelf')
                        self.assertTrue(now == mine or now.get('README.md') == b'read me 1.1', now)
                        if hand:
                            self.assertTrue(self.everywhere(mine), (now, self.kept(), self.leftovers()))
                        self.assertEqual(self.leftovers(), [])

    def test_a_full_disk_leaves_the_copy(self):
        put(self.root / 'shelf', WORK)
        self.library(hosted('shelf', '1.0'))
        for name in ('library.ini', 'README.md'):
            self.assertEqual(self.install('shelf', True, broken=('full', name)), 'failed')
            self.assertEqual((tree(self.root / 'shelf'), self.kept(), self.leftovers()), (WORK, [], []))

    # ---- a list the library has moved on from

    def test_a_stale_list_is_read_again_once(self):
        old = hosted('shelf', '1.0')
        self.library(old, name='index-4.old.json')
        self.library(hosted('shelf', '1.1'))   # and its files
        self.assertEqual(self.install('shelf', stale=True), '')
        self.assertEqual(tree(self.root / 'shelf')['README.md'], b'read me 1.1')
        self.assertIn('version = 1.1\n', (self.root / 'shelf' / 'library.ini').read_text())
        self.assertEqual(self.fetched, 2)

    def test_a_wrong_file_on_the_fresh_list_is_refused(self):
        self.library(hosted('shelf', '1.0'), name='index-4.old.json')
        self.library(hosted('shelf', '1.1'))
        put(self.lib, {'mods/shelf/README.md': b'evil me 1.1'})
        self.assertEqual(self.install('shelf', stale=True), 'failed')
        self.assertFalse((self.root / 'shelf').exists())
        self.assertEqual((self.fetched, self.leftovers()), (2, []))

    def test_a_mod_gone_from_the_fresh_list(self):
        self.library(hosted('shelf', '1.0'), name='index-4.old.json')
        shutil.rmtree(self.lib / 'mods')
        self.library()
        self.assertEqual(self.install('shelf', stale=True), 'failed')
        self.assertEqual((self.fetched, self.leftovers()), (2, []))


@unittest.skipUnless(base.clang(), 'clang is not installed')
class Game(Both, unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.build = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.build.cleanup)
        cls.tmp = cls.build
        cls.exe = base.ModsTest.scan_exe(cls)

    def run_game(self, script=' ', stale=False, **env):
        env = dict({k: v for k, v in os.environ.items() if not k.startswith('XCX_')}, XCX_MOD_DIR=str(self.root),
                   XCX_TEST_SERVE=str(self.lib), XCX_MODLIB_SCRIPT=script, **env)
        if stale:
            env['XCX_TEST_STALE'] = '1'
        r = subprocess.run([str(self.exe)], env=env, capture_output=True, text=True, encoding='utf-8')
        self.assertIn(r.returncode, (0, 77), r.stdout + r.stderr)   # 77: the crash asked for
        return r.stdout.splitlines()

    def newer(self, pairs):
        text = ''.join(f'{a}\t{b}\n' for a, b in pairs)
        f = Path(self.tmp.name) / 'versions.txt'
        f.write_bytes(text.encode('utf-8'))
        return [int(line[6:]) for line in self.run_game(XCX_TEST_VERSIONS=str(f)) if line.startswith('newer ')]

    def updates(self):
        return [line.split()[1] for line in self.run_game() if line.startswith('update ')]

    def start(self):
        self.run_game(XCX_TEST_CLEANUP='1')

    def remove(self, mid):
        self.run_game(f'remove {mid}')

    def install(self, mid, answer=None, broken=None, stale=False):
        steps = f'install {mid}' + ('' if answer is None else f';replace {mid}' if answer else f';cancel {mid}')
        env = {'XCX_TEST_BREAK': '%s:%s' % broken} if broken else {}
        out = self.run_game(steps, stale, **env)
        self.fetched = sum(line == 'fetched index-4.json' for line in out)
        asks = [line for line in out if line.startswith('ask ')]
        self.said = '\n'.join(asks)
        messages = [line for line in out if line.startswith('message ')]
        if messages and messages[-1].startswith('message 1'):
            return 'failed'
        return asks[0].split()[1] if asks else ''

    def lists(self):
        """{list: its ids} of the lists that have any."""
        got = {name: (self.root / f'{name}.txt') for name in ('enabled', 'romfs-enabled', 'catalog')}
        got = {name: p.read_text(encoding='utf-8').split() for name, p in got.items() if p.is_file()}
        return {name: ids for name, ids in got.items() if ids}

    def test_a_file_held_for_a_moment(self):
        # a virus scanner reads what was just written: the install waits for it
        for name in ('README.md', 'library.ini'):
            for version in ('1.0', '1.1', '1.2'):
                with self.subTest(name, version=version):
                    self.library(hosted('shelf', version))
                    self.assertEqual(self.install('shelf', broken=('scan', name)), '')
                    self.assertEqual(tree(self.root / 'shelf')['README.md'], b'read me ' + version.encode())
                    self.assertEqual((self.kept(), self.leftovers()), ([], []))
            shutil.rmtree(self.root / 'shelf')

    def test_a_removed_mod_stays_gone_with_an_older_copy_there(self):
        # the old copy could not be moved after the update, nor when the mod was removed
        self.library(hosted('shelf', '1.0'))
        self.install('shelf')
        self.library(hosted('shelf', '1.1'))
        for steps in (['install shelf;remove shelf'], ['install shelf', 'remove shelf']):
            with self.subTest(steps):
                for s in steps:
                    self.run_game(s, XCX_TEST_BREAK='stuck:.was-')
                self.assertEqual([p.split('-')[0] for p in self.leftovers()], ['.gone', '.was'])
                self.run_game(XCX_TEST_PUT_BACK='1')
                self.run_game(XCX_TEST_CLEANUP='1', XCX_TEST_BREAK='stuck:.was-')
                self.assertEqual(tree(self.root / 'shelf'), {})
                self.start()
                self.assertEqual((tree(self.root / 'shelf'), self.kept(), self.leftovers()), ({}, [], []))
                self.install('shelf')

    def test_a_removed_mod_stays_gone_with_an_older_versions_copy_there(self):
        put(self.root / 'tweaks-20240518', {'mod.json': b'{}'})
        put(self.root / '.old-tweaks-20240518', {'mod.json': b'{}'})
        (self.root / 'library.json').write_text(json.dumps({'tweaks-20240518': {'kind': 'romfs'}}))
        self.run_game('remove tweaks-20240518', XCX_TEST_BREAK='stuck:.old-')
        self.start()
        self.assertEqual((tree(self.root / 'tweaks-20240518'), len(self.kept()), self.leftovers()), ({}, 1, []))

    def test_a_copy_older_than_the_removal_does_not_come_back(self):
        cases = [([('was', 1)], {}, 1), ([('keep', 1)], {}, 1), ([('was', 2)], {}, 1),
                 ([('was', 3)], WORK, 0), ([('was', 1), ('keep', 3)], WORK, 1)]   # installed again since, and that update was cut off
        for aside, holds, kept in cases:
            with self.subTest(aside=aside):
                shutil.rmtree(self.root)
                for kind, at in aside:
                    put(self.root / f'.{kind}-shelf-170000000000{at}', WORK)
                put(self.root / '.gone-shelf-1700000000002', {'mod.json': b'{}'})
                put(self.root / '.gone-other-1700000000009', {'mod.json': b'{}'})   # another mod's says nothing
                self.start()
                self.assertEqual((tree(self.root / 'shelf'), len(self.kept()), self.leftovers()), (holds, kept, []))

    def test_a_removal_that_is_refused_changes_nothing(self):
        put(self.root / 'shelf', {'mod.json': b'{"script": "main.lua"}', 'main.lua': b''})
        was = {'enabled.txt': b'# mine\nshelf\nlast\n', 'romfs-enabled.txt': b'first\r\nshelf\r\nlast\r\n', 'catalog.txt': b'shelf\n'}
        put(self.root, was)
        self.assertIn('last shelf 4 4', self.run_game('remove shelf', XCX_TEST_BREAK='busy:shelf'))
        self.assertEqual({n: (self.root / n).read_bytes() for n in was}, was)
        self.remove('shelf')
        self.assertEqual(self.lists(), {'enabled': ['#', 'mine', 'last'], 'romfs-enabled': ['first', 'last']})

    def test_an_older_managers_folder_whose_name_ends_in_digits(self):
        # .old-<id>-<ms> of an older game or .old-<id> of an older Setup, whose id may end in digits: only what somebody has a
        # record of goes back, and nothing is deleted
        a, b = 'tweaks', 'tweaks-20240518'
        cases = [   # on in enabled.txt, on in romfs-enabled.txt, in library.json, there already; the id it gets (None: kept)
            ([], [b], [], [], b), ([b], [], [], [], b), ([], [], [b], [], b),
            ([], [b], [], [a], b), ([], [a, b], [], [a], b), ([], [a, b], [], [], b),
            ([], [a], [], [], a), ([a], [], [], [], a), ([], [a, b], [], [b], a), ([], [a], [b], [b], a),
            ([], [], [a], [], None),   # the older game's, of a mod that was off: a removal's or an update's
            ([], [], [], [], None), ([], [], [], [a], None), ([], [a], [], [a], None), ([], [b], [], [b], None),
            ([], [a, b], [a, b], [a, b], None),
        ]
        there = {'mod.json': b'{"version": "2"}'}
        for lua, on, record, have, goes in cases:
            with self.subTest(lua=lua, on=on, record=record, have=have):
                shutil.rmtree(self.root)
                put(self.root / f'.old-{b}', WORK)
                for mid in have:
                    put(self.root / mid, there)
                for name, ids in (('enabled.txt', lua), ('romfs-enabled.txt', on)):
                    (self.root / name).write_text(''.join(i + '\n' for i in ids), encoding='utf-8')
                (self.root / 'library.json').write_text(json.dumps({i: {'kind': 'romfs'} for i in record}), encoding='utf-8')
                self.start()
                self.assertEqual(self.leftovers(), [])
                self.assertEqual({i: tree(self.root / i) for i in (a, b) if (self.root / i).is_dir()},
                                 {**dict.fromkeys(have, there), **({goes: WORK} if goes else {})})
                self.assertEqual(self.kept(), [] if goes else [WORK])
        put(self.root / '.old-mod-romfs-2', WORK)   # a short number, as a second romfs.zip has
        (self.root / 'library.json').write_text('{"mod-romfs-2": {"kind": "romfs"}}', encoding='utf-8')
        self.start()
        self.assertEqual(tree(self.root / 'mod-romfs-2'), WORK)

    def test_a_removal_with_a_list_that_cannot_be_written(self):
        put(self.root / 'shelf', {'mod.json': b'{"script": "main.lua"}', 'main.lua': b''})
        lists = {'enabled.txt': b'shelf\nlast\n', 'romfs-enabled.txt': b'first\nshelf\nlast\n', 'catalog.txt': b'shelf\n'}
        for name in lists:
            with self.subTest(name):
                put(self.root, lists)
                self.assertIn('last shelf 4 12', self.run_game('remove shelf', XCX_TEST_BREAK='full:' + name))
                self.assertEqual({n: (self.root / n).read_bytes() for n in lists}, lists)
                self.assertEqual(len(tree(self.root / 'shelf')), 2)
        for name in ('enabled.txt', 'romfs-enabled.txt'):   # refused, and the list is held when it is put back
            with self.subTest(again=name):
                put(self.root, lists)
                self.assertIn('last shelf 4 12', self.run_game('remove shelf', XCX_TEST_BREAK='again:' + name))
                self.assertEqual({n: (self.root / n).read_bytes() for n in lists}, lists)
        self.run_game('remove shelf', XCX_TEST_BREAK='late:enabled.txt')
        self.assertEqual((self.lists(), tree(self.root / 'shelf')), ({'enabled': ['last'], 'romfs-enabled': ['first', 'last']}, {}))

    def test_a_folder_an_update_could_not_delete_is_no_removal(self):
        # the game holds a file of the first version, so what is left of it stays; the next update stops between its renames
        self.library(hosted('shelf', '1.0'))
        self.install('shelf')
        self.library(hosted('shelf', '1.1'))
        self.run_game('install shelf', XCX_TEST_BREAK='kept:README.md')
        self.assertEqual([p.split('-')[0] for p in self.leftovers()], ['.del'])
        mine = tree(self.root / 'shelf')
        (self.root / 'shelf').rename(self.root / '.was-shelf-1700000000001')
        self.start()
        self.assertEqual((tree(self.root / 'shelf'), self.leftovers(), self.kept()), (mine, [], []))

    def test_an_older_managers_folder_beside_one_whose_name_ends_in_digits(self):
        # .old-<id> is that id's copy: .old-<id>-<digits>, maybe what a removal of another mod left, doesn't go in its place
        half, there = {'README.md': b'half of another mod'}, {'mod.json': b'{"version": "2"}'}
        for on, have, back, kept in (   # on, there already; what goes back, what is kept
                (['tweaks'], ['tweaks-2'], {'tweaks': WORK}, [half]), (['tweaks'], [], {'tweaks': WORK}, [half]),
                (['tweaks', 'tweaks-2'], ['tweaks-2'], {'tweaks': WORK}, [half]),
                (['tweaks', 'tweaks-2'], [], {'tweaks': WORK, 'tweaks-2': half}, []),
                (['tweaks-2'], [], {'tweaks-2': half}, [WORK]), ([], ['tweaks-2'], {}, [WORK, half])):
            with self.subTest(on=on, have=have):
                shutil.rmtree(self.root)
                put(self.root / '.old-tweaks', WORK)
                put(self.root / '.old-tweaks-2', half)
                for mid in have:
                    put(self.root / mid, there)
                (self.root / 'romfs-enabled.txt').write_text(''.join(i + '\n' for i in on), encoding='utf-8')
                self.start()
                self.assertEqual(self.leftovers(), [])
                self.assertEqual({i: tree(self.root / i) for i in ('tweaks', 'tweaks-2') if (self.root / i).is_dir()},
                                 {**dict.fromkeys(have, there), **back})
                self.assertEqual(sorted(self.kept(), key=str), sorted(kept, key=str))

    def test_the_start_of_the_game_puts_the_plain_copy_back(self):
        # before the mods are read, when the other one still waits for the library
        put(self.root / '.old-tweaks', WORK)
        put(self.root / '.old-tweaks-2', {'README.md': b'half'})
        put(self.root / 'tweaks-2', {'mod.json': b'{}'})
        (self.root / 'romfs-enabled.txt').write_text('tweaks\n')
        self.run_game(XCX_TEST_PUT_BACK='1')
        self.assertEqual((tree(self.root / 'tweaks'), self.leftovers()), (WORK, ['.old-tweaks-2']))

    def test_a_copy_that_waits_stays_on(self):
        # an update's old copy that can't go back yet, and an install of the same mod that fails: at its own rename, and at another's
        for script, held in (('install shelf', '.was-,.install-shelf'), ('start-set shelf,box', '.was-,.install-box')):
            with self.subTest(script):
                shutil.rmtree(self.root)
                put(self.root / '.was-shelf-1700000000001', WORK)
                (self.root / 'romfs-enabled.txt').write_text('shelf\n')
                self.library(hosted('shelf', '1.0'), hosted('box', '1.0'))
                self.run_game(script, XCX_TEST_BREAK='stuck:' + held)
                self.assertFalse((self.root / 'shelf').exists())
                self.start()
                self.assertEqual((tree(self.root / 'shelf'), self.lists()), (WORK, {'romfs-enabled': ['shelf']}))

    def test_a_removal_settles_an_older_managers_copies(self):
        half = {'README.md': b'half of the old version'}
        for mid, old, others in (('tweaks', '.old-tweaks', []), ('tweaks', '.old-tweaks-20240518', []), ('tweaks', '.old-tweaks-2', []),
                                 ('tweaks-20240518', '.old-tweaks-20240518', []), ('tweaks-2', '.old-tweaks-2', []),
                                 ('tweaks-2', '.old-tweaks-2', ['tweaks'])):
            with self.subTest(mid, old=old, others=others):
                shutil.rmtree(self.root)
                for mod in [mid, *others]:
                    put(self.root / mod, WORK)
                (self.root / 'romfs-enabled.txt').write_text(mid + '\n')
                (self.root / 'library.json').write_text(json.dumps({mid: {'kind': 'romfs'}}))
                put(self.root / old, half)
                self.run_game('remove ' + mid)
                self.assertEqual((self.leftovers(), self.kept()), ([], [half]))
                self.assertEqual(sorted(p.name for p in self.root.iterdir() if p.is_dir() and p.name[0] != '.'), others)
        # another mod's by its whole name, which is on: its update stopped halfway
        shutil.rmtree(self.root)
        put(self.root / 'tweaks', {'mod.json': b'{}'})
        put(self.root / '.old-tweaks-20240518', WORK)
        (self.root / 'romfs-enabled.txt').write_text('tweaks\ntweaks-20240518\n')
        self.run_game('remove tweaks')
        self.assertEqual((tree(self.root / 'tweaks-20240518'), tree(self.root / 'tweaks'), self.kept()), (WORK, {}, []))
        self.assertEqual(self.lists(), {'romfs-enabled': ['tweaks-20240518']})

    def test_an_older_setups_copy_is_never_deleted(self):
        for on, gone, back in ((True, False, True), (True, True, True), (False, False, False), (False, True, False)):
            with self.subTest(on=on, gone=gone):
                shutil.rmtree(self.root)
                put(self.root / '.old-shelf', WORK)
                if gone:
                    put(self.root / '.gone-shelf-1700000000001', {'mod.json': b'{}'})
                (self.root / 'romfs-enabled.txt').write_text('shelf\n' if on else '')
                self.start()
                self.assertEqual((tree(self.root / 'shelf'), self.kept(), self.leftovers()), (WORK, [], []) if back else ({}, [WORK], []))

    def test_a_download_left_behind_beside_a_held_copy(self):
        # what is left of an install says the mod is off only when no copy of it is there
        put(self.root / '.old-shelf-123456', WORK)
        put(self.root / '.install-shelf', {'mod.json': b'{}'})
        (self.root / 'romfs-enabled.txt').write_text('shelf\n')
        self.run_game(XCX_TEST_CLEANUP='1', XCX_TEST_BREAK='stuck:.old-')
        self.assertEqual(self.lists(), {'romfs-enabled': ['shelf']})
        self.start()
        self.assertEqual((tree(self.root / 'shelf'), self.lists()), (WORK, {'romfs-enabled': ['shelf']}))

    def test_the_newest_copy_is_waited_for(self):
        self.library(hosted('shelf', '1.0'))
        self.install('shelf')
        shutil.move(self.root / 'shelf', self.root / '.was-shelf-1700000000001')
        self.library(hosted('shelf', '1.1'))
        self.install('shelf')
        newest = tree(self.root / 'shelf')
        shutil.move(self.root / 'shelf', self.root / '.was-shelf-1700000000002')
        for when in ('XCX_TEST_PUT_BACK', 'XCX_TEST_CLEANUP'):
            self.run_game(XCX_TEST_BREAK='stuck:.was-shelf-1700000000002', **{when: '1'})
            self.assertEqual((tree(self.root / 'shelf'), len(self.leftovers())), ({}, 2))
        self.start()
        self.assertEqual((tree(self.root / 'shelf'), self.leftovers()), (newest, []))

    def test_an_older_managers_folder_that_is_kept(self):
        # under the id without the digits. Without digits it is an update of XCX Setup's: of a mod that is off it may be what a
        # removal left, half deleted
        for name, there, on, kept in (('.old-tweaks-20240518', [], '', ['tweaks~']), ('.old-tweaks-2', ['tweaks'], '', ['tweaks~']),
                                      ('.old-tweaks', [], 'tweaks\n', []), ('.old-tweaks', [], '', ['tweaks~']),
                                      ('.old-tweaks', ['tweaks'], 'tweaks\n', [])):
            with self.subTest(name, there=there, on=on):
                shutil.rmtree(self.root)
                put(self.root / name, WORK)
                for mod in there:
                    put(self.root / mod, {'mod.json': b'{}'})
                (self.root / 'romfs-enabled.txt').write_text(on, encoding='utf-8')
                self.start()
                self.assertEqual(self.leftovers(), [])
                self.assertEqual([p.name.split('~')[0] + '~' for p in self.root.glob('.previous/*')], kept)
                self.assertEqual(tree(self.root / 'tweaks'), {'mod.json': b'{}'} if there else {} if kept else WORK)

    def test_more_entries_than_the_list_holds(self):
        entries = [hosted(f'm{i}', '1.0') for i in range(3)]
        entry = entries[0][0]
        (self.lib / 'index-4.json').write_text(json.dumps({'format': 4, 'mods': [dict(entry, id=f'm{i}', path=f'mods/m{i}') for i in range(515)]}))
        out = self.run_game('off none', XCX_TEST_LOG='1')
        self.assertIn('not listed 3', out)
        self.assertTrue(any('3 mods of the library are not listed' in line for line in out), [line for line in out if line.startswith('log')])

    def test_the_second_player_on_this_pc_leaves_the_folder_alone(self):
        for name in ('.install-shelf', '.was-desk-1700000000001'):
            put(self.root / name, WORK)
        for when in ('XCX_TEST_PUT_BACK', 'XCX_TEST_CLEANUP'):
            self.run_game(XCX_COUCH_DIR='player2', **{when: '1'})
            self.assertEqual(self.leftovers(), ['.install-shelf', '.was-desk-1700000000001'])

    def test_an_id_of_ours_is_refused(self):
        # whosever folder is there: the next start would put ours in its place
        self.library(hosted('target-lines', '9.0'), hosted('shelf', '1.0'))
        for there in (False, True):
            if there:
                put(self.root / 'target-lines', WORK)
            for steps in ('install target-lines', 'start-set shelf,target-lines'):
                with self.subTest(steps, there=there):
                    self.assertIn('last target-lines 4 14', self.run_game(steps))
                    self.assertEqual(tree(self.root / 'target-lines'), WORK if there else {})
                    self.assertFalse((self.root / 'shelf').exists())

    def test_one_part_removed(self):
        for part in ('one', 'two', 'three'):
            put(self.root / f'set.{part}', {'romfs/x.bin': part.encode(), 'library.ini': f'id=set.{part}\nname={part}\nversion=1\nkind=romfs\ngroup=set\n'.encode()})
        names = self.root / 'romfs-enabled.txt'
        names.write_text('set.three\nset.two\nset.one\n')
        self.remove('set.two')
        self.start()
        self.assertEqual(names.read_text().split(), ['set.three', 'set.one'])   # the others: on, in their order
        self.assertEqual([tree(self.root / f'set.{p}') for p in ('one', 'two', 'three')], [{'romfs/x.bin': b'one'}, {}, {'romfs/x.bin': b'three'}])

    def test_a_mod_that_is_not_for_co_op(self):
        # the word `never` for co-op, on the page the list holds and in the mod's own files: listed and installed as any other
        page = {'tagline': 'Alone', 'coop': 'never'}
        self.library(hosted('shelf', '1.0', {'mod.json': b'{"logic": {}, "coop": "never"}'}, about=page), hosted('desk', '1.0'))
        out = self.run_game('install shelf;install desk')
        self.assertIn('index 1 ', out)
        self.assertEqual([line for line in out if line.startswith('page ')], ['page shelf ' + json.dumps(page)])
        self.assertIn('after shelf romfs 1 0', out)
        self.assertIn('after desk romfs 1 0', out)

    def test_what_the_menu_is_told(self):
        # (id, outcome, reason), runtime/mod_library.h: 5 asked, 4 failed, 9 kept yours, 10 same id, 2 updated, 6 not listed, 2 checksum
        last = lambda steps, **env: [line.split()[1:] for line in self.run_game(steps, **env) if line.startswith('last ')]
        put(self.root / 'shelf', WORK)
        self.library(hosted('shelf', '1.0'))
        self.assertEqual(last('install shelf;cancel shelf;install shelf;replace shelf'),
                         [['shelf', '5', '0'], ['shelf', '4', '9'], ['shelf', '5', '0'], ['shelf', '2', '0']])
        (self.root / 'shelf' / 'library.ini').write_text('name = Other\nauthor = b\nversion = 1\nkind = romfs\nsource = folder\n')
        self.assertEqual(last('install shelf;cancel shelf'), [['shelf', '5', '0'], ['shelf', '4', '10']])
        # a list read again: still another file, then a mod that is gone from it
        entry, files = hosted('desk', '1.0')
        self.library((entry, {k: b'x' * len(v) for k, v in files.items()}))
        self.assertEqual(last('install desk'), [['desk', '4', '2']])
        self.library(hosted('desk', '1.0'), name='index-4.old.json')
        self.library()
        for f in self.lib.rglob('README.md'):
            f.unlink()
        self.assertEqual(last('install desk', stale=True), [['desk', '4', '6']])

    def test_why_a_switch_was_refused(self):
        # for the menu, which can say it in the player's language: 12 the list of mods can't be written, 0 not known. Read once.
        ini = b'id=shelf\nname=Shelf\nversion=1.0\napi=2\nenabled=true\n'
        entry, files = base.ModsTest.hosted('shelf', {'mod.ini': ini, 'main.lua': b'return {}'})   # its list is mod_library.c's own
        self.library((dict(entry, version='1.0'), files))
        said = lambda steps, **env: [line for line in self.run_game(steps, **env)
                                     if line.startswith(('switched ', 'refusal ', 'read once '))]
        self.assertEqual(said('install shelf;switch-on shelf;switch-off nobody', XCX_TEST_BREAK='full:enabled.txt'),
                         ['switched shelf 0', 'refusal 12', 'read once 0', 'switched nobody 0', 'refusal 0', 'read once 0'])
        self.assertEqual(said('switch-on shelf')[:2], ['switched shelf 1', 'refusal 0'])

    def test_newer_on_its_own_page(self):
        def entry(id_, version, **more):
            return dict(id=id_, kind='romfs', name=id_, version=version, author='a', homepage='https://example.invalid', download='manual', **more), {}
        self.library(entry('pack', '1.1', parts=[{'id': 'x', 'name': 'X'}, {'id': 'y', 'name': 'Y'}]), entry('alone', '2.0'), entry('same', '1.0'),
                     entry('not-here', '1.0'))
        for id_, group in ('pack.x', 'pack'), ('pack.z', 'pack'), ('alone', ''), ('same', ''):
            put(self.root / id_, {'library.ini': f'id = {id_}\nkind = romfs\nname = {id_}\nversion = {"1.1" if id_ == "pack.z" else "1.0"}\ngroup = {group}\n'.encode(),
                                  f'romfs/{id_}.txt': b'x'})
        out = self.run_game('listed x')
        self.assertEqual(sorted(line[7:] for line in out if line.startswith('listed ')),   # newer on its page, update and manual
                         ['alone 1 00', 'not-here 0 01', 'pack.x 1 00', 'pack.z 0 00', 'same 0 00'], out)

    def test_the_kind_of_job(self):
        # MODLIB_JOB_*: 0 none, 1 install, 2 update, 3 remove. A step's (running, last) while its file downloads, and after it
        def kinds(steps):
            out = [line.split() for line in self.run_game(steps) if line.startswith('kinds ')]
            during = {tuple(line[2:]) for line in out if line[1] == 'during' and line[2] != '0'}
            return sorted(during), [line[2] + line[3] for line in out if line[1] == 'after']
        self.library(hosted('shelf', '1.0'))
        self.assertEqual(kinds('start shelf;switch-on shelf;start-list x'), ([('1', '0')], ['01'] * 3))
        self.assertEqual(kinds('start shelf'), ([('2', '0')], ['02']))   # the same version again
        self.library(hosted('shelf', '1.1'))
        self.assertEqual(kinds('start shelf;start-remove shelf;start shelf'), ([('1', '0'), ('2', '0')], ['02', '03', '01']))
        self.assertEqual(kinds('start-remove desk'), ([], ['03']))   # not there
        # a file that is not the listed one: failed, still an update
        entry, files = hosted('shelf', '1.2')
        self.library((entry, {k: b'x' * len(v) for k, v in files.items()}))
        self.assertEqual(kinds('start shelf'), ([('2', '0')], ['02']))
        # asked, then answered: this mod by hand, and another one with its id
        self.library(hosted('shelf', '1.3'))
        for mine, kind in ((WORK, '2'), (dict(WORK, **{'library.ini': b'name = Other\nauthor = b\nversion = 1\nkind = romfs\nsource = folder\n'}), '1')):
            with self.subTest(kind):
                shutil.rmtree(self.root / 'shelf')
                put(self.root / 'shelf', mine)
                self.assertEqual(kinds('start shelf;start-no x;start shelf;start-yes x'), ([(kind, '0')], ['0' + kind] * 4))


if __name__ == '__main__':
    unittest.main()
