# Save generator

`tools/savegen/savegen.py` makes a test save for the end of any chapter, a point inside one, or with a mission in
progress at any of its steps: who has joined, their level and gear, money, Skells, flight. You need no save from that
point. It works for the 2.0.0 game and refuses any other version.

It reads the game's data tables from your own install at run time and writes text files of ids and values. The game then
puts them into a save it has loaded, and its own Save writes the result. No save file is edited.

It needs Python 3.14 (the game's files are zstd-packed), or Python 3.11 to 3.13 with the `zstandard` package. `--game`
is the game folder that holds `romfs/romfs.bin`.

## Quick start

    python tools/savegen/savegen.py --game <game folder> chapters
    python tools/savegen/savegen.py --game <game folder> state --after 8 --out ch08.txt --report ch08.json
    python tools/savegen/savegen.py --game <game folder> state --recipe tools/savegen/recipes/after-ch05.json \
        --out ch05.txt

`chapters` lists the chapters with the story value each ends at. `state` writes the state for one. A recipe holds the
options of one state in a file.

## From a state to a save

`state` writes up to three files:

| file | what it holds | read by |
|---|---|---|
| `<out>` | story, flags, mission states, accepted missions, data fields | `XCX_DEV_STATE` |
| `<out>.grant.txt` | items, gear, Skells, fuel | `XCX_DEV_GRANT` |
| `<out>.rewind.txt` | with `--at` only: that chapter and the later ones not taken | `XCX_DEV_STATE`, in a boot before |

The grant file is written only when there is something to grant, and `savegen.py` names the files it wrote. A rerun
without grants removes the grant file of the run before; any other file there stops it, unless it is empty. A state
without a rewind file removes only one this tool wrote.
`--grant-out` puts it elsewhere. Without `--out`, the state is printed, with any grants as comments. The two variables
and their line formats are described in [testing.md](testing.md#game-state).

To make a save:

1. Start the game with `XCX_DEV_STATE` set to the state file, and `XCX_DEV_GRANT` to the grant file if there is one, for
   that run only. `XCX_DEV_GRANT` turns the test hooks on; `XCX_DEV_STATE` doesn't need them.
2. Load a base save, such as a new game at its first field.
3. Wait for `dev_state: applied` in the log, and with a grant file for `dev_grant: <n> grants of <file> done`.
4. Save in the game's main menu (Data, then Save).

The state is put in at each load, so start the game without the variables before you play the made save.

## Options

`savegen.py` takes `--game <game folder>`, or `--bdat <common.bdat>` for the 2.0.0 table file on its own, before the
command. The commands are `state`, `chapters`, `points`, `skells` and `mission`. What can't be used, such as an unknown
id or a number out of range, is an error on stderr and exit code 2, and no file is written.

These are the options of `state`. An option given on the command line wins over the recipe, and `--at` there replaces
its `after` and `mission`, as they replace its `at`; `--no-flight` and `--no-all-tips` turn off what the recipe turns on
(once mission 1564 is done, Skells fly either way).

| option | recipe key | what |
|---|---|---|
| `--after` | `after` | chapter finished: 1-12, 13.1-13.3 (0: none) |
| `--at` | `at` | a point inside a chapter instead of `--after` ([below](#points-inside-a-chapter)) |
| `--members` | `members` | `natural` (default: who the story has recruited by then), `all`, ids or names |
| `--missions` | `missions` | further missions done, by id; `1415:b` sets the choices at its branches. Not a later chapter's |
| `--mission` | `mission` | one mission in progress, by id or name ([below](#missions-in-progress)) |
| `--step`, `--choices`, `--objectives` | `step`, `choices`, `objectives` | where that mission stands |
| `--lang` | | the language of mission names (default: `lang` in `xcx.ini`, else English) |
| `--flight` | `flight` | Skells can fly, with the missions that lead to it done |
| `--level` | `level` | `rec` (default: the recommended level of the next chapter, or of the mission in progress), 1 to 99, `keep` (the base save's) |
| `--next` | `next` | `ready` (default: the missions the next chapter asks for are done too) or `off` |
| `--gates` | `gates` | `on` (default: the probes and survey shares the story asks for, [below](#what-the-story-asks-of-the-map)) or `off` |
| `--all-tips` | `all_tips` | every tutorial tip seen, so none opens over a test |
| `--funds`, `--miranium`, `--tickets` | `funds`, `miranium`, `tickets` | amounts |
| `--division` | `division` | 1-8, in the game's menu order |
| `--affinity` | `affinity` | hearts per member, 0 to 5 in tenths, `Elma=3,Lin=2.5` |
| `--party` | `party` | up to three after Cross, or `solo` |
| `--class` | `class` | `cross=<1-16>`, `cross_rank=<n>`, `Lin=20`; what the class teaches by that rank is learned |
| `--links` | `links` | Affinity Chart link rows, or `all` |
| `--skell`, `--skells` | `skell`, `skells` | `license`, `formula` or preset ids; the last is Cross's |
| `--items` | `items` | `<kind or type>:<id>[x<count>]` |
| `--key-items` | `key_items` | Important Items ids |
| `--probes` | `probes` | data probe ids |
| `--gear` | `gear` | `<who>:<kind>:<id>` |
| `--fuel` | `fuel` | `full` or a number; no more than the smallest maximum of the Skells granted |
| `--landmarks` | `landmarks` | places found ([The map](#the-map)) |
| `--fn-sites` | `fn_sites` | FrontierNav probes |
| `--tyrants` | `tyrants` | tyrants beaten, for the survey |
| `--survey` | `survey` | survey rate per zone in percent |
| `--collectopedia` | `collectopedia` | collectibles registered |
| `--recipe` | | a recipe file |
| `--out`, `--grant-out`, `--report` | | the state file, the grant file, a JSON report |

Item kinds are `material`, `collectible`, `probe`, `key` (or `important`), `precious` and `battle`, or a type number
from 26 to 31. Gear kinds are `armor`, `weapon`, `skell-armor` and `skell-weapon`; `who` is `cross`, a member's name or
pc id (granted and equipped) or `bag` (granted only). Skell gear is equipped through a Skell preset; `savegen.py skells`
lists the presets with frame, level and fuel maximum. A Skell also brings the Skell License item.

    python tools/savegen/savegen.py --game <game folder> state --after 10 --flight --skells license --fuel full \
        --items material:516x10 --probes 2x5 --gear cross:armor:40,Elma:armor:45 --funds 500000 --miranium 30000 \
        --tickets 1000 --division 4 --affinity Elma=3,Lin=2.5 --party Elma,Lin,Irina --class cross=7,cross_rank=5 \
        --out ch10.txt

## Points inside a chapter

`--at` puts a chapter in progress. The points come from the game's own scripts, and `points` lists them with their story
value, step row and region, for one chapter or for all.

    python tools/savegen/savegen.py --game <game folder> points 5
    python tools/savegen/savegen.py --game <game folder> state --at ch5-before-boss --out ch05-boss.txt

| point | where the story stands |
|---|---|
| `ch5-step03` | at the start of the chapter's third step |
| `ch5-before-fight-<step row>` | before a step's first scripted fight: at the scene that leads to it, or right at the fight |
| `ch5-before-boss` | the last of those |
| `ch5-before-xs<scene>` | before that cutscene: walk into its place, or win the fight in front of it |

A point stands where a player's save can: something in the game waits there. Some fights only start again after a lost
try, and their points carry the script flags of one (`point.flags` in the report). A cutscene that only follows another
one has no point: use the first one's.

The chapters before are done as with `--after`, and the steps before the point are left the way the game leaves them.
`point.place` in the report is the step's marker on the map. The party stands where the base save has it. `--next` does
nothing with `--at`.

The chapter shows once the game has saved and loaded the state. A new game needs nothing else. A base save that has
taken the chapter needs a boot before: steps 1 to 4 above with `<out>.rewind.txt` as the state and no grants, then
again with `<out>` on the save that made. Without it the game finishes the chapter a second time, with its rewards.

## Missions in progress

`--mission` puts one mission in progress. Its name is looked up in your own game's text, and a close match is enough
when only one is close. The report names missions by id.

    python tools/savegen/savegen.py --game <game folder> mission find <words of the name>
    python tools/savegen/savegen.py --game <game folder> mission show 250
    python tools/savegen/savegen.py --game <game folder> state --mission 250 --step r258 --out m.txt

`mission show` lists when the mission is offered, its steps with their objectives, and the steps where a choice picks
the way on.

- **Story**: `--after`, or else the earliest chapter end the mission is offered from; an earlier `--after` is an error.
  The missions the offer asks for are done, and the report lists under `bypassed` what of the offer isn't met. Some
  missions, such as the small ones another mission's step hands out, have no offer condition: `mission show` says so,
  and `--after` picks their story.
- **Conflicts**: a mission that something else in the state needs done, such as the License for `--skells`, is an error.
- **`--step`**: a number on the route, `r<row>`, `first` (default), `last`, `first talk` or `last talk`.
- **`--choices`**: `a` or `b` for each step with a choice, in the order they come up (`a,b`). A choice left out is `a`,
  and the notes say so.
- **`--objectives`**: `done` (default) meets the earlier steps' and leaves the active step's to the player. `full` meets
  the active step's too. Numbers set the kill counts of its fights, one per objective; `,3` skips the first, and
  `full` works for a single one too. `none` also
  leaves out the small missions earlier steps asked for.
- **Talks**: when a talk of the active step looks for an item, that item is granted (not with `none`).
- **Place**: `mission.place` in the report is the active step's marker on the map.

The mission shows in the game once the game has saved and loaded the state. `--next` does nothing with `--mission`.

## The map

Without these options the map is the base save's, plus [what the story asks for](#what-the-story-asks-of-the-map). Each
takes a comma list.

    python tools/savegen/savegen.py --game <game folder> state --after 8 --landmarks primordia,noctilum \
        --fn-sites primordia=12,203=2 --survey primordia=60,noctilum=30 --tyrants primordia --collectopedia primordia \
        --out map.txt --report map.json

| option | what the list holds |
|---|---|
| `--landmarks` | `all`, zones, or kinds: `landmark`, `unexplored`, `viewpoint`, `area`. With both, those kinds in those zones |
| `--fn-sites` | `all`, `<zone>` (every site), `<zone>=<count>` (its first sites), a site number, `<site>=<probe id>`, `<site>=0` (stays empty), `only` |
| `--tyrants` | `all`, continents, or enemy rows (`CHR_EnList`, counted from 0) of tyrants with a segment on the map |
| `--survey` | `<zone>=<percent>` |
| `--collectopedia` | `all`, continents, or collectible ids |

A zone is `primordia`, `noctilum`, `oblivia`, `sylvalum`, `cauldros`, `nla` (all six New LA districts) or a zone number.
Sites have the numbers the FrontierNav screen shows (101 to 516), and a site without a probe id gets the basic one.

- **Hexes follow the probes**: a site's probe shows its own hex and the ones around it, as in the game. New LA's
  districts have no sites and show from the end of chapter 2 on; `--survey` refuses them before that.
- **A zone named by `--fn-sites`, `--tyrants` or `--survey` is written whole**: probes, hexes, tyrants and boxes the
  base save has there and the state doesn't are gone. Segments of missions the state doesn't have, segments of
  events and survey rewards already claimed stay as they are, so on a played base save the game can show a higher rate
  than the report.
- **`--tyrants`** places a basic probe beside a tyrant's segment where none shows it, since the game never has a hidden
  one beaten.
- **Further probes** from `--survey` and `--tyrants` never replace one you asked for, and never go to a site with `=0`.
  With `only` in the `--fn-sites` list there are none: exactly the sites of the list have a probe, and all five
  continents are written. The rate may then stop short, and tyrants no probe shows aren't beaten; the notes say so. The
  report lists added sites as `probes_added`.
- **`--survey`** raises the rate until it is reached. It opens the treasure boxes on shown hexes, beats the tyrants up
  to the party's level (`--level`; the recommended one with `keep`), places further basic probes, then beats the harder
  tyrants. The report's `map` lists the rate and the counts.
- **A zone has a highest rate**, and a note says where it stopped. Segments of missions and events are cleared only by
  finishing them (`--missions`). Boxes that need a field skill at level 5 and segments with a further condition stay as
  they are. After chapter 12, without further missions, that leaves about 72% to 82% on the continents and up to 12% in
  New LA's districts.
- **Rewards** of the survey and the Collectopedia are marked claimed but not granted, and neither are the contents of
  the boxes. The report lists them under `bypassed`.

### What the story asks of the map

Some chapters start only with a probe at a certain FrontierNav site or with a survey rate, and so do some missions. A
state has what its finished chapters and missions asked for, and with `--next ready` what the next chapter asks for.

- **From the game's tables**: chapter 5 needs a probe at site 301 and chapter 9 one at 403. Chapters 4, 6, 7, 10 and 11
  need 15% of Primordia, 20% of Noctilum, 25% of Oblivia, 15% of Sylvalum and 10% of Cauldros, and chapter 8 needs 10%
  of all of Mira, the average of its eleven zones.
- **Our choice**: the game doesn't say which hexes make up a rate. The generator beats the tyrants on shown hexes up to
  the party's level (the recommended one with `--level keep`), then puts a basic probe at the next free site by number,
  and repeats that until the rate is there. For all of Mira it works on the continent with the lowest rate. It opens no
  treasure boxes, so what is in them can still be found. A rate out of reach that way changes nothing (`--survey` opens
  boxes too, and can get further). Chapter 8's average raises continents that later chapters ask about, sometimes past
  what those need.
- **Seen in saves**: every save we compared has a probe at site 116 from the end of chapter 2 on, though nothing we
  know of asks for it. A state has one too.
- **The base save loses nothing**: probes go only to sites without one, and what the save has beyond that stays. Its
  rate can be higher than the report's. Survey rewards stay there to collect. The state lines for the probes
  (`data:<offset>:u8?=`) need a game that knows them. An older one logs them as not understood and writes the rest:
  hexes shown and tyrants beaten, but no probes. Use `--gates off` there.
- **The options win**: a zone that `--fn-sites`, `--tyrants` or `--survey` names is exactly as they say.
- **The report** has the sites and rates under `map.gates`, each with who asked for it. What can't be reached is under
  `bypassed`, and so are conditions about FrontierNav totals.
- **`--gates off`** leaves all of it out.

## Recipe files

A recipe is a JSON object in `tools/savegen/recipes` or anywhere else. Its keys are those of the options table, plus
`name` and `about` for people. An unknown key is an error that names the closest known ones.
`flight` and `all_tips` are `true` or `false`. A list can also be one string with commas.

```json
{"name": "flight-ch10", "after": "10", "skells": ["license"], "flight": true, "party": ["Elma", "Lin", "Irina"]}
```

## What a state holds

- **Story**: the story value at the chapter's end or the point, and every chapter up to it done with the steps on each
  main chain.
- **Prerequisites**: the missions each chapter's map hex requires, and the ones needed to offer those.
- **Mission log**: every done mission is in the accepted list, in the order a player takes them.
- **Members**: recruit flags and recruit missions.
- **Finished missions**: their steps, objectives, kill counters and check flags, by the route the choices give.
- **Skells**: the License Skell once its mission is done; flight once mission 1564 is done.
- **Map**: the probes and survey rates its chapters and missions asked for.
- **Outside the flag store**: the game clock running, and past chapter 3 the online tip seen and Offline chosen.

## Limits

- A state is for testing at that point of the story, not for playing on: the next chapter can ask for more than its
  missions (next item).
- What a condition asks for besides missions, the story, probes and survey shares is not written: the party's level and
  members, affinity, FrontierNav totals. The report lists those under `bypassed`, and the choices the generator made
  under `notes`.
- After chapter 2 the story value is 3002, because a save made at that chapter's own end never finishes loading. The
  game starts chapter 3 by itself, so it is taken there, at its first step. Use a base save that hasn't taken it.
- The map (beyond the options and what the story asks for), side missions, people met and the values the chapter
  scripts leave are the base save's. That includes the few small missions the story's scenes start and finish by
  themselves.
- Characters wear the base save's gear unless `--gear` says otherwise. Gear comes as new pieces, without augments or
  upgrades, and Skells with their preset's parts and name.

## Modules

All are in `tools/savegen/`.

- `savegen.py`: the command line, recipes, and putting a state together.
- `gamefiles.py`: reads the game's archive and data tables.
- `gameconst.py`: chapters, offsets, columns and flag indexes.
- `conditions.py`: the game's condition rows and mission chains.
- `rules.py`: what finished missions store.
- `points.py`: the points inside a chapter.
- `missions.py`: mission names, offers and routes, and a mission in progress.
- `sbv2dis.py`: lists the game's event scripts.
- `fields.py`: money, division, affinity, party, class and links.
- `classes.py`: what a class teaches by rank.
- `places.py`: the places of the map and their regions.
- `world.py`: places found, probes, tyrants, the survey rate and the Collectopedia.
- `grants.py`: the grant lines for items, gear, Skells and fuel.
- `didyoumean.py`: errors that suggest the closest name.
