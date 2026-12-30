# Checking against the original game

`timorig.py` runs a puzzle in the original DOS game (version 1.0, 1993) under
QEMU, with nobody at the keyboard, and saves a picture of each frame. It exists
to settle questions about the `tim` engine by measuring the original.

## What you need

- `qemu-system-i386`, `mcopy` (mtools), `ffmpeg` and Python 3
- the original game folder, the one with `TIM.EXE` and `RESOURCE.MAP`
- a bootable DOS floppy image with some free space (MS-DOS 6.22 was used)

Neither the game nor DOS is in this repository. Say where yours are:

```bash
export TIM_GAME=/path/to/incredible-machine
export TIM_FLOPPY=/path/to/dos-boot.img
```

Everything runs on temporary copies, so neither is ever written to.

## Using it

From the top of the ScummVM source:

```bash
# what is in a puzzle, and the number of each part
python3 devtools/tim/timorig.py parts 3

# run it untouched, or with pieces placed
python3 devtools/tim/timorig.py run 3 --out /tmp/alone
python3 devtools/tim/timorig.py run 3 --out /tmp/solved \
    --solution --flip 15 --flip 16 --move 15,0,-12

# follow the red of the balloon by the cog, then look at a few frames together
python3 devtools/tim/timorig.py track /tmp/solved --box 290,78,75,50
python3 devtools/tim/timorig.py sheet /tmp/sheet.png /tmp/solved/f0{00,20,40}.png
```

| Option | What it does |
|---|---|
| `--solution` | places the drawer pieces that have somewhere to go; the rest stay in the drawer |
| `--put N,X,Y` | sets where part N goes, in the file's coordinates (8 less than on screen) |
| `--move N,DX,DY` | moves part N from where it is |
| `--flip N` | turns part N to face the other way; a see-saw gets its other end down |
| `--belt N,A,B` | strings belt N between parts A and B |
| `--wait S` | runs for S seconds before the first picture |
| `--gap S` | runs for S seconds between pictures; `0.004` catches every tick |

A drawer piece only goes on the board with `--solution`. Part numbers are always
the ones `parts` prints.

The answers in the level files are not reliable: some positions are wrong or
missing, and which way a piece faces is not recorded. Level 1 in full is:

```bash
python3 devtools/tim/timorig.py run 1 --out /tmp/level1 --solution \
    --put 17,168,264 --belt 14,19,8 --belt 15,17,9 --belt 16,18,2
```

And level 4, whose three lower see-saws are recorded too high:

```bash
python3 devtools/tim/timorig.py run 4 --out /tmp/level4 --solution \
    --put 31,72,264 --put 32,184,264 --put 33,296,264 \
    --flip 31 --flip 32 --flip 33
```

## Running the same thing in the ScummVM engine

`export` takes the same options and writes a copy of the game with the puzzle
edited, so both run exactly the same board. `engine-test.patch` makes the engine
play one puzzle flat out, saving pictures and the position of every moving part.
It is for a test build only; do not commit it to the engine.

Build it apart from your usual one, with ScummVM's `null` backend. That opens no
window, so it does not take the focus while you work, and gives the same results.

```bash
python3 devtools/tim/timorig.py export 1 --out /tmp/edited --solution ...

git worktree add --detach /tmp/tim-test
cd /tmp/tim-test
git apply devtools/tim/engine-test.patch
./configure --backend=null --disable-all-engines --enable-engine=tim && make -j6

mkdir -p /tmp/ours
printf '[scummvm]\nenable_unsupported_game_warning=false\n' > /tmp/ours/settings.ini
TT_LEVEL=1 TT_TICKS=700 TT_EVERY=10 TT_OUT=/tmp/ours \
    ./scummvm -c /tmp/ours/settings.ini -p /tmp/edited tim 2> /tmp/ours/log
```

The worktree has the last commit, not uncommitted changes. When `tim.cpp` changes
enough that the patch no longer applies, update the patch in the same commit. Always give each run
its own `-c` file: runs at the same time that share your normal settings can wipe
them, and without the warning turned off a run waits for a click for ever.

The log has a `BODY` line per moving part per tick (tick, part, type, x, y, vx,
vy), and `WON` with the tick it was solved, or -1.

## How it works

- **Any puzzle without a password.** The first puzzle needs none, so the one
  wanted is added to the end of a resource file and `RESOURCE.MAP` is pointed at
  it in place of `L1.LEV`. The game is then told the puzzle's real number, at
  `DS:4ebd`, so that it goes by the right goal. Left at the first puzzle's it
  looks for a basketball, and hangs on a board that has none.
- **Fixed and moving parts.** Flag `0x4000` marks a piece that stays put. It has
  to go in the fixed section, as the game drops anything in the moving one.
- **Black pictures.** The game leaves the VGA output switched off as QEMU sees
  it, so each picture is taken with the machine stopped and the output turned on
  (read port `0x3da`, write `0x20` to `0x3c0`).
- **Clicks.** The game takes a mouse to be there and asks it where a click was.
  There is no driver, so the word at `DS:2d42` is cleared through QEMU's debugger
  port and the game goes by the pointer the arrow keys move. That pointer is at
  `DS:2e32` and `DS:2e4a`.
- **QEMU options.** The display never came up in the attempts made with
  `-cpu 486` or `-daemonize`, so neither is used.

These addresses belong to this version of the game.

## Measured so far

The original runs at about 30 ticks a second; the engine at about 60.

| | Original | Engine |
|---|---|---|
| Gravity | 0.5 px/tick², about 450 px/s² | 0.12 px/tick², about 460 px/s² |
| Conveyor | 7.5 px/tick, about 230 px/s | was 1.6 px/tick, now 3.8 |
| Level 3, bellows under the balloon by the cog | reaches it raised 12 px from the recorded spot, not 6 | about 12, from the code |
| Level 3, balloon and cog | bursts after moving at least 8 px | after about 4 px: too soon |
| Bellows going off | nozzle stays put, handles move back | nozzle moves forward: wrong |
