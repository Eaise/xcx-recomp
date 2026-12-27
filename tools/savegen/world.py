"""The map of a made save: places found, FrontierNav probes, tyrants, the survey rate, the Collectopedia
(docs/save-generator.md, "The map").

What the game's tables say, checked against 54 real saves of 7 players:
- SEG_Terminal<map> holds a zone's hexes with their column and row, odd columns half a row further down. `seg_type` 1 is
  a FrontierNav site, 2 a segment (SEG_NormalList row `seg_id`), 3 the story missions, 4 a few others. `flg_open` is the
  1-bit flag that shows the hex.
- On the five continents a site's hex is shown exactly when it has a probe, and a segment's exactly when a site beside
  it has one. Every segment has a site beside it. New LA's districts have no sites: they show all their hexes from the
  end of chapter 2 on. No save shows a hex of type 4.
- `flg_evt_stat` is a segment's 2-bit flag, 3 when it is cleared. What clears it is `evt_clear_type`: 2 a mission or
  step (`evt_clear_value1`, a FLD_questlist row), 3 a treasure box (FLD_TboxPopList row), 4 a tyrant (CHR_EnList row
  from 0), 5 an event. The first two go both ways: cleared exactly when the mission is finished or the box is open. A
  tyrant's is only ever cleared on a shown hex.
- The hex of the story missions, in the barracks, counts as cleared once no story mission is left (set when
  the tables load, main+0x3fd9e0, and when the story moves, main+0x3ff060; added up at main+0x3ffe50).
- A zone's survey rate is earned / possible points (SEG_ScorePoint per seg_type): a hex earns its Open points when shown
  and its Clear points when cleared, a site when it has a probe. The game works it out, but keeps which of the rewards
  (SEG_ExploreReward) it has paid.
- A site's place (places.py) is found when it gets a probe. A player can also find it without one.
"""
import places
from didyoumean import fail, is_number, number, unknown
from fields import pairs
from gameconst import (BOX_OPENED, COLLECT_REGISTERED, COLLECT_REWARDED, FN_SITES, MISSION_INDEX, REWARD_CLAIMED,
                       STEP_INDEX, ZONES)

KEYS = {'landmarks': 'places found: comma list of all, zones, and kinds (landmark, unexplored, viewpoint, area)',
        'fn_sites': 'FrontierNav probes: comma list of all, <zone>, <zone>=<how many>, <site>, <site>=<probe id> (0: '
                    'stays empty), only (no probe elsewhere)',
        'tyrants': 'tyrants beaten: comma list of all, continents, and enemy rows',
        'survey': 'survey rate per zone in percent: primordia=50,noctilum=20',
        'collectopedia': 'collectibles registered: comma list of all, continents, and collectible ids'}

CONTINENTS = {ZONES[z].lower(): z for z in (2, 4, 5, 7, 6)}
NLA = (3, 10, 13, 14, 15, 16)       # New LA's districts
ZONE_NAMES = {**{name: (zone,) for name, zone in CONTINENTS.items()}, 'nla': NLA}
HEX_TABLES = {2: 'SEG_Terminal1501', 4: 'SEG_Terminal1601', 5: 'SEG_Terminal1701', 6: 'SEG_Terminal2001',
              7: 'SEG_Terminal2201', 3: 'SEG_Terminal1101', 10: 'SEG_Terminal5000', 13: 'SEG_Terminal1001',
              14: 'SEG_Terminal1201', 15: 'SEG_Terminal1301', 16: 'SEG_Terminal1401'}
COLUMN, ROW = '82E1292F', '66A25620'
SITE, SEGMENT, STORY, UNUSED = 1, 2, 3, 4                       # seg_type
STORY_OVER, STORY_OVER_FLAG = 15026, 41200      # no story mission is left: from this story value on, or the 1-bit flag
MISSION_CLEARS, BOX_CLEARS, TYRANT_CLEARS = 2, 3, 4             # evt_clear_type
CLEARED = 3
CLEAR_CONDITION = '655C886D'    # SEG_NormalList: a further condition (FLD_GameCondition row)
BOXES, DIFFICULTY = 'CEBFF88D', '719B907D'      # FLD_TboxPopList; difficulty 5 needs a field skill at level 5

KINDS = {'landmark': 1, 'unexplored': 2, 'viewpoint': 3, 'area': 4}         # 5 is a FrontierNav site

# FnetVeinList rows in the order of the numbers the FrontierNav screen shows; the table's differs in two spots.
# Rows 47, 48 and 71 to 73 repeat other sites; no save has a probe there.
SITE_ROWS = {first + n: row for first, rows in (
    (101, (1, 2, 3, 4, 21, 5, 7, 6, *range(8, 21))), (201, range(22, 47)), (301, (*range(49, 67), 69, 67, 68, 70)),
    (401, range(74, 94)), (501, range(94, 110))) for n, row in enumerate(rows)}
BASIC, NO_PROBE = 1, 0xFE       # a site's byte: the probe's ITM_BeaconList row, or -2 for a site not found


def zones_of(word, known):
    """The zones a word names (a continent, nla or a zone number), or None."""
    if word in ZONE_NAMES:
        return [z for z in ZONE_NAMES[word] if z in known]
    if is_number(word) and int(word) in known:
        return [int(word)]
    return None


def beside(hex_):
    """The (column, row) of the six hexes around one."""
    c, r = hex_[COLUMN], hex_[ROW]
    down = c % 2
    return [(c, r - 1), (c, r + 1)] + [(c + side, r + k + down) for side in (-1, 1) for k in (-1, 0)]


class Zone:
    """One zone's hexes: what is probed and cleared, and what follows from it. A zone is always written whole."""

    def __init__(self, world, number_):
        self.w, self.number = world, number_
        hexes = world.t.rows(HEX_TABLES[number_], ['flg_open', 'seg_type', 'seg_id', 'fieldLoc_id'])
        self.hexes = [h for h in hexes if h['seg_type'] != UNUSED]
        self.unused = [h for h in hexes if h['seg_type'] == UNUSED]
        self.site_of = {h['_id']: world.site_at[h['fieldLoc_id']] for h in self.hexes if h['seg_type'] == SITE}
        self.sites = sorted(self.site_of.values())
        site_at = {(h[COLUMN], h[ROW]): self.site_of[h['_id']] for h in self.hexes if h['_id'] in self.site_of}
        self.near = {h['_id']: [site_at[p] for p in beside(h) if p in site_at]
                     for h in self.hexes if h['seg_type'] == SEGMENT}
        self.probes = {}            # site number -> probe
        self.empty = set()          # sites asked to stay without one
        self.added = []             # the sites `survey` and `tyrants` had to add
        self.unbeaten = set()       # segments of tyrants asked for that no probe may show
        self.segments = {h['_id']: world.segments[h['seg_id']] for h in self.hexes if h['seg_type'] == SEGMENT}
        self.cleared = {i for i, s in self.segments.items() if s['evt_clear_type'] == MISSION_CLEARS
                        and world.finished(s['evt_clear_value1'])}
        self.story_over = world.st.story >= STORY_OVER or bool(world.st.flags.get((1, STORY_OVER_FLAG)))

    def shown(self, h):
        if not self.sites:
            return True
        if h['_id'] in self.site_of:
            return self.site_of[h['_id']] in self.probes
        return any(s in self.probes for s in self.near[h['_id']])

    def rate(self):
        """The survey rate in percent, cut to two decimals as the game does."""
        earned = possible = 0
        for h in self.hexes:
            open_, clear = self.w.points(self.number, h['seg_type'])
            possible += open_ + clear
            earned += open_ * self.shown(h)
            earned += clear * (h['_id'] in self.cleared or self.site_of.get(h['_id']) in self.probes
                               or h['seg_type'] == STORY and self.story_over)
        return earned * 10000 // possible / 100 if possible else 0.0

    def open_segments(self, hard):
        """Shown segments a player could clear without a mission, the easiest first. hard: also tyrants above the
        party's level."""
        out = []
        for h in self.hexes:
            s = self.segments.get(h['_id'])
            if not s or h['_id'] in self.cleared or s[CLEAR_CONDITION] or not self.shown(h):
                continue
            kind, what = s['evt_clear_type'], s['evt_clear_value1']
            if kind == BOX_CLEARS and self.w.difficulty(what) < 5:
                out.append((0, self.w.difficulty(what), h['_id']))
            elif kind == TYRANT_CLEARS and (hard or self.w.level(what) <= self.w.st.party_level):
                out.append((1, self.w.level(what), h['_id']))
        return [i for *_, i in sorted(out)]

    def free(self, sites):
        """Those of the sites where a further probe may go."""
        return [] if self.w.only else [s for s in sites if s not in self.probes and s not in self.empty]

    def add(self, site):
        self.added.append(site)
        self.probes[site] = BASIC

    def raise_to(self, percent):
        """Clear segments, then place further basic probes, one site at a time, until the rate is there."""
        for hard in (False, True):
            left = self.free(self.sites)
            while True:
                for i in self.open_segments(hard):
                    if self.rate() >= percent:
                        return
                    self.cleared.add(i)
                if self.rate() >= percent or not left:
                    break
                self.add(left.pop(0))

    def beat(self, enemy=None):
        """Clear the segments of the zone's tyrants (or of one). A segment no probe shows gets one beside it, or stays
        unbeaten where none may go."""
        for i, s in self.segments.items():
            if s['evt_clear_type'] == TYRANT_CLEARS and enemy in (None, s['evt_clear_value1']):
                if not any(p in self.probes for p in self.near[i]):
                    free = self.free(sorted(self.near[i]))
                    if not free:
                        self.unbeaten.add(i)
                        continue
                    self.add(free[0])
                self.cleared.add(i)

    def write(self):
        flags, boxes = self.w.st.flags, 0
        for h in self.hexes:
            flags[(1, h['flg_open'])] = int(self.shown(h))
        flags.update({(1, h['flg_open']): 0 for h in self.unused})
        for i, s in self.segments.items():
            kind, done = s['evt_clear_type'], i in self.cleared
            # an event's is the base save's, and so is that of a mission the state says nothing of
            if done or kind in (BOX_CLEARS, TYRANT_CLEARS) or (
                    kind == MISSION_CLEARS and self.w.finished(s['evt_clear_value1']) is False):
                flags[(2, s['flg_evt_stat'])] = CLEARED if done else 0
            if kind == BOX_CLEARS:
                flags[(1, BOX_OPENED + s['evt_clear_value1'])] = int(done)
                boxes += done
        for site in self.sites:
            self.w.st.data[FN_SITES + 3 * SITE_ROWS[site]] = ('u8', self.probes.get(site, NO_PROBE))
            self.w.find(self.w.site_place[site], site in self.probes)
        return boxes


class World:
    def __init__(self, st, tables):
        self.st, self.t = st, tables
        self.places = places.places(tables)
        self._place = {p['_id']: p for p in self.places}
        veins = tables.by_id('FnetVeinList', ['name'])
        self.site_place = {site: veins[row]['name'] for site, row in SITE_ROWS.items()}
        self.site_at = {place: site for site, place in self.site_place.items()}
        self.segments = tables.by_id('SEG_NormalList', ['flg_evt_stat', 'evt_clear_type', 'evt_clear_value1', 'zone'])
        self.tyrant_zone = {s['evt_clear_value1']: s['zone'] for s in self.segments.values()
                            if s['evt_clear_type'] == TYRANT_CLEARS}
        # A site's zone is the one whose map has its hex: one site near a border has its place in the neighbor's list
        self.site_zone = {self.site_at[h['fieldLoc_id']]: z for z in CONTINENTS.values()
                          for h in tables.rows(HEX_TABLES[z], ['seg_type', 'fieldLoc_id']) if h['seg_type'] == SITE}
        self.score = {r['type']: r for r in tables.rows('SEG_ScorePoint', ['type', 'fld_Open', 'fld_Clear', 'nla_Open',
                                                                          'nla_Clear'])}
        self._boxes, self._enemies = tables.by_id(BOXES), tables.rows('CHR_EnList', ['LvMax'])
        self.zones = {}             # the zones this state writes
        self.only = False           # fn_sites `only`: no probe goes anywhere else

    def zone(self, z):
        if z not in self.zones:
            self.zones[z] = Zone(self, z)
        return self.zones[z]

    def points(self, zone, kind):
        r, pre = self.score.get(kind), 'nla_' if zone in NLA else 'fld_'
        return (r[pre + 'Open'], r[pre + 'Clear']) if r else (0, 0)

    def finished(self, row):
        """Whether a mission, or a step of one, is finished in the state; None where the state doesn't say."""
        r = self.st.g.q.get(row)
        index = r and r[STEP_INDEX if r['prt_quest_id'] else MISSION_INDEX]
        value = self.st.flags.get((2, index)) if index else None
        return None if value is None else value >= 2

    def difficulty(self, box):
        return self._boxes[box][DIFFICULTY]

    def level(self, enemy):
        return self._enemies[enemy]['LvMax']

    def find(self, place, found=True):
        self.st.flags[(1, self._place[place]['flg'])] = int(found)

    def landmarks(self, text):
        known, zones, kinds = {p['zone'] for p in self.places}, set(), set()
        asked = words(text, 'landmarks')
        for word, _ in asked:
            if word in KINDS:
                kinds.add(KINDS[word])
            elif word == 'all':
                zones |= known
            else:
                zones.update(zones_of(word, known) or unknown(
                    'zone or kind of place', word, ['all', *ZONE_NAMES, *KINDS], 'or a zone number'))
        picked = [p for p in self.places if asked
                  and p['zone'] in (zones or known) and p[places.KIND] in (kinds or KINDS.values())]
        for p in picked:
            self.find(p['_id'])
        self.st.notes.append('map: %d places found' % len(picked))

    def fn_sites(self, text):
        beacons, named = self.t.by_id('ITM_BeaconList'), set()
        for word, value in pairs(text):
            word = word.lower()
            if word == 'only':
                if value:
                    fail('fn_sites only=%s: only takes no number' % value)
                self.only = True
                for z in CONTINENTS.values():       # none on the other continents either
                    self.zone(z)
                continue
            zones = list(CONTINENTS.values()) if word == 'all' else zones_of(word, CONTINENTS.values())
            if zones and word == 'all' and value:
                fail('fn_sites all=%s: a number goes with one zone' % value)
            if zones:
                for z in zones:
                    once(named, 'zone %d' % z, 'fn_sites')
                    zone = self.zone(z)
                    count = number('fn_sites %s' % word, value, 0, len(zone.sites)) if value else len(zone.sites)
                    for site in zone.sites[:count]:
                        if site not in zone.empty:
                            zone.probes.setdefault(site, BASIC)
            elif is_number(word) and int(word) in SITE_ROWS:
                site, probe = int(word), number('fn_sites %s: probe' % word, value, 0, max(beacons)) if value else BASIC
                once(named, 'site %d' % site, 'fn_sites')
                zone = self.zone(self.site_zone[site])
                if probe:
                    zone.probes[site] = probe
                else:
                    zone.empty.add(site)
                    zone.probes.pop(site, None)
            else:
                unknown('zone or FrontierNav site', word, ['all', 'only', *CONTINENTS],
                        'or a site number: 101-121, 201-225, 301-322, 401-420, 501-516')

    def tyrants(self, text):
        for word, _ in words(text, 'tyrants'):          # a number is an enemy row here, never a zone
            if word == 'all' or word in CONTINENTS:
                for z in CONTINENTS.values() if word == 'all' else [CONTINENTS[word]]:
                    self.zone(z).beat()
            elif is_number(word):
                if int(word) not in self.tyrant_zone:
                    fail('tyrants: enemy row %s has no segment on the map, so a save does not keep whether it is '
                         'beaten' % word)
                self.zone(self.tyrant_zone[int(word)]).beat(int(word))
            else:
                unknown('zone', word, ['all', *CONTINENTS], 'or an enemy row')
        unbeaten = sum(len(z.unbeaten) for z in self.zones.values())
        if unbeaten:
            self.st.notes.append('map: tyrant segments not cleared, since no probe shows them and fn_sites keeps the '
                                 'sites beside them empty: %d' % unbeaten)

    def survey(self, text):
        asked, named = {}, set()
        for word, value in pairs(text):
            for z in zones_of(word.lower(), HEX_TABLES) or unknown('zone', word, ZONE_NAMES, 'or a zone number'):
                once(named, 'zone %d' % z, 'survey')
                asked[z] = number('survey %s' % word, value, 0, 100)
                if z in NLA and self.st.story < places.NEW_LA_SHOWN:
                    fail("survey %s: New LA's districts are on the map from the end of chapter 2 on" % word)
        for z, percent in asked.items():
            zone = self.zone(z)
            if zone.rate() > percent:
                self.st.notes.append('map: zone %d is at %.2f%% (%d%% asked) without the survey: missions, probes and '
                                     'tyrants of the state' % (z, zone.rate(), percent))
            zone.raise_to(percent)
        return asked

    def collectopedia(self, text):
        """Collectibles registered as the menu does it, and the rewards a full set brings marked claimed."""
        rows = self.t.rows('ITM_CollectList', ['zoneID', 'category', 'panel'])
        ids, want = {r['_id'] for r in rows}, set()
        for word, _ in words(text, 'collectopedia'):
            if word == 'all':
                want |= ids
            elif word in CONTINENTS:
                want |= {r['_id'] for r in rows if r['zoneID'] == CONTINENTS[word]}
            elif is_number(word):
                want.add(number('collectible', word, min(ids), max(ids)))
            else:
                unknown('continent', word, ['all', *CONTINENTS], 'or a collectible id')
        paid = 0
        for r in self.t.rows('collepediareward', ['zoneID', 'category', 'group']):
            # group 0: the lucky collectible of a continent's category; 1: that whole category; 2: a category on every
            # continent; 3: a whole continent (the zone or category not asked for is 0)
            need = {c['_id'] for c in rows if r['zoneID'] in (0, c['zoneID']) and r['category'] in (0, c['category'])
                    and (r['group'] or c['panel'] == 1)}
            if need and need <= want:
                self.st.flags[(1, COLLECT_REWARDED + r['_id'])] = 1
                paid += 1
        self.st.flags.update({(1, COLLECT_REGISTERED + i): 1 for i in want})
        self.st.notes.append('map: %d collectibles registered' % len(want))
        if paid:
            self.st.bypassed.append(('collectopedia', 'rewards marked claimed, not granted: %d' % paid))

    def finish(self, asked):
        """Write the zones, the regions discovered and the survey rewards already claimed."""
        report, claimed, beaten = {}, 0, 0
        for z, zone in sorted(self.zones.items()):
            boxes, rate = zone.write(), zone.rate()
            beaten += sum(zone.segments[i]['evt_clear_type'] == TYRANT_CLEARS for i in zone.cleared)
            report[z] = {'rate': rate, 'probes': {str(s): zone.probes[s] for s in sorted(zone.probes)},
                         'probes_added': sorted(zone.added), 'segments_cleared': len(zone.cleared),
                         'boxes_opened': boxes}
            if z in asked:
                report[z]['asked'] = asked[z]
            if zone.added:
                self.st.notes.append('map: zone %d has further basic probes, to show the hexes it needs, at %s' % (
                    z, ', '.join(map(str, sorted(zone.added)))))
            if rate < asked.get(z, 0):
                kept = ', or probes at sites kept empty' if set(zone.sites) - set(zone.probes) else ''
                self.st.notes.append('map: zone %d stops at %.2f%% (%d%% asked): the rest needs missions, events or a '
                                     'field skill at level 5%s' % (z, rate, asked[z], kept))
            if boxes:
                self.st.bypassed.append(('map zone %d' % z, 'treasure boxes opened, contents not granted: %d' % boxes))
        if beaten:
            self.st.notes.append('map: tyrant segments cleared: %d' % beaten)
        for r in self.t.rows('SEG_ExploreReward', ['zone', 'need_rate', 'flag_index']):
            if r['flag_index'] and r['zone'] in report and report[r['zone']]['rate'] >= r['need_rate']:
                at, bit = REWARD_CLAIMED + (r['flag_index'] >> 3), 1 << (r['flag_index'] & 7)
                self.st.data_or[at] = self.st.data_or.get(at, 0) | bit
                claimed += 1
        if claimed:
            self.st.bypassed.append(('survey', 'rewards marked claimed, not granted: %d' % claimed))
        places.mark_regions(self.st, self.places)
        return report


def once(named, what, key):
    """Refuse a zone or site named twice, also in two spellings (primordia and 2, nla and one of its districts)."""
    if what in named:
        fail('%s: %s is named twice' % (key, what))
    named.add(what)


def words(text, key):
    """The words of a comma list, small; a number after = is an error."""
    out = [(k.lower(), v) for k, v in pairs(text)]
    for k, v in out:
        if v:
            fail('%s: %s=%s takes no number' % (key, k, v))
    return out


def apply(st, opts, tables):
    """Write the map the options ask for into the state; opts = {key: command-line string}. After the missions are
    written: a segment a mission clears follows them. Returns the report's `map`."""
    opts = {k: str(v) for k, v in opts.items() if v}
    if not opts:
        return {}
    w = World(st, tables)
    for key in ('landmarks', 'fn_sites', 'tyrants', 'collectopedia'):
        if key in opts:
            getattr(w, key)(opts[key])
    return w.finish(w.survey(opts['survey']) if 'survey' in opts else {})
