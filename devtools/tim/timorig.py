#!/usr/bin/env python3
"""Run a puzzle in the original DOS game under QEMU and record what happens.

See README.md next to this file for the set-up and how it works.
"""
import argparse, collections, json, os, re, shutil, socket, struct
import subprocess, sys, tempfile, time

# --- Level and archive files -------------------------------------------------

PART_SIZE = 48
EXTRA = {7: 8, 8: 4, 10: 6, 76: 6, 87: 12}   # part type -> extra bytes
FLIP_H = 0x10
TEETER = 3


def link_fields(part):
    """Where in a part's record other parts are named by number."""
    kind = struct.unpack_from('<H', part)[0]
    fields = list(range(len(part) - 8, len(part), 2))   # joined to, plugged into
    if kind == 8:                                       # belt
        fields += [32, 34]
    elif kind in (10, 76):                              # rope, steel cable
        fields += [36, 38]
    elif kind == 7:                                     # pulley: the rope's next stop
        fields += [46]
    return fields


def map_entries(raw):
    """Yield (volume name, position of the offset field in the map, offset)."""
    pos = 6
    for _ in range(struct.unpack_from('<H', raw, 4)[0]):
        volume = raw[pos:pos + 13].split(b'\0')[0].decode()
        count = struct.unpack_from('<H', raw, pos + 13)[0]
        pos += 15
        for _ in range(count):
            yield volume, pos + 4, struct.unpack_from('<I', raw, pos + 4)[0]
            pos += 8


def find_entry(game, name):
    raw = open(os.path.join(game, 'RESOURCE.MAP'), 'rb').read()
    for volume, where, offset in map_entries(raw):
        with open(os.path.join(game, volume), 'rb') as f:
            f.seek(offset)
            header = f.read(17)
            if header[:13].split(b'\0')[0].decode('latin1').upper() == name:
                return volume, where, header, f.read(struct.unpack_from('<I', header, 13)[0])
    sys.exit(f'{name} is not in the archive')


class Level:
    """A TIM1 .LEV file: a header, then the fixed, moving and drawer parts."""

    def __init__(self, data):
        pos = 4
        for _ in range(2):                    # title and goal
            pos = data.index(b'\0', pos) + 1
        pos += 14
        self.header = data[:pos]
        counts = struct.unpack_from('<3H', data, pos)
        pos += 6
        self.sections = []
        for count in counts:
            section = []
            for _ in range(count):
                size = PART_SIZE + EXTRA.get(struct.unpack_from('<H', data, pos)[0], 0)
                section.append(bytearray(data[pos:pos + size]))
                pos += size
            self.sections.append(section)
        self.tail = data[pos:]

    def parts(self):
        return [p for s in self.sections for p in s]

    def place_drawer(self):
        """Put the drawer's pieces on the board where the file records them.

        A piece that stays put has 0x4000 set and has to join the fixed
        section, as the game drops anything in the moving one. That changes
        the numbers belts, ropes and plugs name parts by, so those follow.
        The numbers given on the command line are the ones before the move.
        A piece with nowhere to go stays in the drawer.
        """
        fixed, moving, drawer = self.sections
        before = self.parts()
        left = []
        for part in drawer:
            kind = struct.unpack_from('<H', part)[0]
            link = {8: 32, 10: 36, 76: 36}.get(kind)
            placed = (max(struct.unpack_from('<2h', part, 20)) > 0 if link is None
                      else struct.unpack_from('<2h', part, link) not in ((0, 0), (-1, -1)))
            if not placed:
                left.append(part)
                continue
            flags = struct.unpack_from('<H', part, 2)[0]
            stays = flags & 0x4000
            struct.pack_into('<H', part, 2, (flags & ~0x0800) | (0xa000 if stays else 0x9000))
            (fixed if stays else moving).append(part)
        self.sections = [fixed, moving, left]
        after = {id(part): i for i, part in enumerate(self.parts())}
        for part in before:
            for offset in link_fields(part):
                old = struct.unpack_from('<h', part, offset)[0]
                if 0 <= old < len(before):
                    struct.pack_into('<h', part, offset, after[id(before[old])])

    def pack(self):
        return (self.header + struct.pack('<3H', *map(len, self.sections))
                + b''.join(map(bytes, self.parts())) + self.tail)


def install_level(game, data, slot=1):
    """Make data a puzzle of a copy of the game. The first needs no password."""
    volume, where, header, _ = find_entry(game, f'L{slot}.LEV')
    path = os.path.join(game, volume)
    offset = os.path.getsize(path)
    with open(path, 'ab') as f:
        f.write(header[:13] + struct.pack('<I', len(data)) + data)
    with open(os.path.join(game, 'RESOURCE.MAP'), 'r+b') as f:
        f.seek(where)
        f.write(struct.pack('<I', offset))


# --- QEMU --------------------------------------------------------------------

# Words in the game's data segment.
POINTER_X, POINTER_Y = 0x2e32, 0x2e4a
MOUSE_PRESENT = 0x2d42
PUZZLE_NUMBER = 0x4ebd


class Machine:
    def __init__(self, work, floppy, game):
        self.work = work
        self.out = work
        qmp, self.gdb = os.path.join(work, 'qmp'), os.path.join(work, 'gdb')
        # Neither -daemonize nor -cpu 486 was in use when this was made to
        # work; the display never came up in the attempts that had them.
        self.process = subprocess.Popen(
            ['qemu-system-i386', '-M', 'pc', '-m', '16', '-display', 'none',
             '-qmp', f'unix:{qmp},server=on,wait=off', '-gdb', f'unix:{self.gdb},server=on,wait=off',
             '-drive', f'file={floppy},if=floppy,format=raw,snapshot=on',
             '-drive', f'file=fat:{game},format=raw,if=ide,snapshot=on', '-boot', 'a'],
            stdin=subprocess.DEVNULL, stdout=open(os.path.join(work, 'qemu.log'), 'w'),
            stderr=subprocess.STDOUT)
        for _ in range(100):
            if os.path.exists(qmp):
                break
            time.sleep(.1)
        self.sock = socket.socket(socket.AF_UNIX)
        self.sock.connect(qmp)
        self.file = self.sock.makefile('rw')
        self.file.readline()
        self.command('qmp_capabilities')
        self.ds = None

    def close(self):
        self.process.kill()
        self.process.wait()

    def command(self, name, **arguments):
        self.file.write(json.dumps({'execute': name, 'arguments': arguments}) + '\n')
        self.file.flush()
        while True:
            reply = json.loads(self.file.readline())
            if 'return' in reply:
                return reply['return']
            if 'error' in reply:
                raise RuntimeError(reply['error'])

    def monitor(self, line):
        return self.command('human-monitor-command', **{'command-line': line})

    def key(self, key, down):
        self.command('input-send-event', events=[
            {'type': 'key', 'data': {'down': down, 'key': {'type': 'qcode', 'data': key}}}])

    def press(self, key, hold=.12):
        self.key(key, True)
        time.sleep(hold)
        self.key(key, False)

    def screenshot(self, name):
        """The game leaves the display switched off as QEMU sees it: switch it on first."""
        self.command('stop')
        self.monitor('i /b 0x3da')
        self.monitor('o /b 0x3c0 0x20')
        path = os.path.join(self.out, name + '.png')
        self.command('screendump', filename=path, format='png')
        self.command('cont')
        return path

    def find_data_segment(self):
        """The game keeps DS and SS the same; take the commonest of a few looks."""
        seen = collections.Counter()
        for _ in range(15):
            registers = self.monitor('info registers')
            seen[re.search(r'SS =(\w+)', registers)[1]] += 1
            time.sleep(.01)
        self.ds = int(seen.most_common(1)[0][0], 16) * 16

    def word(self, address):
        path = os.path.join(self.work, 'word')
        self.command('pmemsave', val=self.ds + address, size=2, filename=path)
        return struct.unpack('<h', open(path, 'rb').read())[0]

    def poke(self, address, data):
        """Write guest memory, which only the debugger port can do."""
        with socket.socket(socket.AF_UNIX) as s:
            s.settimeout(5)
            s.connect(self.gdb)
            for text in ('?', f'M{self.ds + address:x},{len(data):x}:{data.hex()}', 'D'):
                s.sendall(f'${text}#{sum(text.encode()) & 255:02x}'.encode())
                reply = b''
                while not re.search(rb'#..', reply):
                    reply += s.recv(4096)
                s.sendall(b'+')

    def steer(self, address, low, high, less, more):
        held, start = None, time.time()
        try:
            while time.time() - start < 15:
                value = self.word(address)
                want = more if value < low else less if value > high else None
                if want != held:
                    if held:
                        self.key(held, False)
                    if want:
                        self.key(want, True)
                    held = want
                if not want:
                    time.sleep(.3)
                    if low <= self.word(address) <= high:
                        return
                time.sleep(.02)
        finally:
            if held:
                self.key(held, False)
        raise RuntimeError('could not steer the pointer')

    def start_puzzle(self, number):
        time.sleep(5)                         # DOS, then the title
        self.press('ret')
        time.sleep(2.5)                       # the control panel
        self.press('tab')
        time.sleep(.5)
        self.press('ret')                     # Play
        time.sleep(1.5)
        self.find_data_segment()
        # The game takes a mouse to be there and asks it where a click was.
        # There is no driver, so have it go by the keyboard's pointer.
        self.poke(MOUSE_PRESENT, b'\0\0')
        # It believes this is the first puzzle and goes by that one's goal, which
        # hangs looking for a basketball on a board without one.
        self.poke(PUZZLE_NUMBER, struct.pack('<H', number))
        self.steer(POINTER_X, 590, 622, 'left', 'right')
        self.steer(POINTER_Y, 15, 50, 'up', 'down')


# --- Pictures ----------------------------------------------------------------

def pixels(path, box):
    x, y, w, h = box
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', path, '-vf', f'crop={w}:{h}:{x}:{y}',
                          '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'],
                         capture_output=True, check=True).stdout
    return [raw[i:i + 3] for i in range(0, len(raw), 3)]


def track(directory, box, colour):
    """Print where a colour is in each frame, whenever that changes."""
    x, y, w, _ = box
    last = None
    for name in sorted(n for n in os.listdir(directory) if re.fullmatch(r'f\d+\.png', n)):
        hits = [(x + i % w, y + i // w) for i, p in enumerate(pixels(os.path.join(directory, name), box))
                if all(abs(a - b) < 40 for a, b in zip(p, colour))]
        now = (len(hits),) + ((min(a for a, _ in hits), max(a for a, _ in hits),
                               min(b for _, b in hits), max(b for _, b in hits)) if hits else ())
        if now != last:
            print(name[:-4], 'pixels %d' % now[0],
                  'x %d-%d y %d-%d' % now[1:] if hits else '', flush=True)
        last = now


def sheet(output, pictures):
    if len(pictures) == 1:
        shutil.copy(pictures[0], output)
        return
    inputs = [a for p in pictures for a in ('-i', p)]
    layout = '|'.join(f'{i % 3 * 640}_{i // 3 * 480}' for i in range(len(pictures)))
    streams = ''.join(f'[{i}]' for i in range(len(pictures)))
    subprocess.run(['ffmpeg', '-v', 'error', '-y', *inputs, '-filter_complex',
                    f'{streams}xstack=inputs={len(pictures)}:layout={layout}:fill=gray',
                    '-frames:v', '1', output], check=True)


# --- Commands ----------------------------------------------------------------

def load(args):
    return Level(find_entry(args.game, f'L{args.level}.LEV')[3])


def edit(level, args):
    parts = level.parts()
    for spec in args.put:
        number, x, y = map(int, spec.split(','))
        struct.pack_into('<2h', parts[number], 20, x, y)
    for spec in args.belt:
        number, a, b = map(int, spec.split(','))
        struct.pack_into('<2h', parts[number], 32, a, b)
    if args.solution:
        level.place_drawer()
    for number in args.flip:
        # A see-saw is not mirrored: the game keeps which end is down, 0 or 2.
        teeter = struct.unpack_from('<H', parts[number])[0] == TEETER
        offset, change = (8, 2) if teeter else (4, FLIP_H)
        struct.pack_into('<H', parts[number], offset, struct.unpack_from('<H', parts[number], offset)[0] ^ change)
    for spec in args.move:
        number, dx, dy = map(int, spec.split(','))
        x, y = struct.unpack_from('<2h', parts[number], 20)
        struct.pack_into('<2h', parts[number], 20, x + dx, y + dy)


def command_parts(args):
    level, number = load(args), 0
    for name, section in zip(('fixed', 'moving', 'drawer'), level.sections):
        for part in section:
            kind, flags1, flags2 = struct.unpack_from('<3H', part)
            print(f'{number:3} {name:7} type {kind:3} at %d,%d flags {flags1:04x} {flags2:04x}'
                  % struct.unpack_from('<2h', part, 20))
            number += 1


def command_export(args):
    shutil.copytree(args.game, args.out)
    level = load(args)
    edit(level, args)
    install_level(args.out, level.pack(), args.level)


def command_run(args):
    if not args.floppy:
        sys.exit('give a bootable DOS floppy image with --floppy or TIM_FLOPPY')
    # Socket paths have to be short, so the work goes in /tmp rather than TMPDIR.
    work = tempfile.mkdtemp(prefix='tim-', dir='/tmp')
    machine = None
    try:
        game = os.path.join(work, 'disk', 'TIM')
        shutil.copytree(args.game, game)
        level = load(args)
        edit(level, args)
        install_level(game, level.pack())
        floppy = os.path.join(work, 'boot.img')
        shutil.copy(args.floppy, floppy)
        for name, text in (('AUTOEXEC.BAT', '@ECHO OFF\r\nC:\r\nCD \\TIM\r\nTIM\r\n'),
                           ('CONFIG.SYS', 'FILES=30\r\nBUFFERS=20\r\n')):
            path = os.path.join(work, name)
            open(path, 'w', newline='').write(text)
            subprocess.run(['mcopy', '-o', '-i', floppy, path, '::'], check=True)
        os.makedirs(args.out, exist_ok=True)
        for name in os.listdir(args.out):     # frames of an earlier, longer run
            if re.fullmatch(r'(f\d+|before)\.png', name):
                os.unlink(os.path.join(args.out, name))
        machine = Machine(work, floppy, os.path.dirname(game))
        machine.out = os.path.abspath(args.out)
        machine.start_puzzle(args.level)
        before = machine.screenshot('before')
        machine.press('ret')
        time.sleep(args.wait)
        for i in range(args.frames):
            last = machine.screenshot(f'f{i:03d}')
            time.sleep(args.gap)
        board = (8, 8, 556, 350)
        if pixels(before, board) == pixels(last, board):
            sys.exit('the board never changed: the machine probably did not start')
        print(f'{args.frames} frames in {args.out}')
    finally:
        if machine:
            machine.close()
        shutil.rmtree(work, ignore_errors=True)


def add_edits(p):
    p.add_argument('--solution', action='store_true', help='place the drawer pieces that have somewhere to go')
    p.add_argument('--flip', type=int, action='append', default=[], metavar='N', help='flip part N left to right')
    p.add_argument('--move', action='append', default=[], metavar='N,DX,DY', help='move part N')
    p.add_argument('--put', action='append', default=[], metavar='N,X,Y', help='set where part N goes')
    p.add_argument('--belt', action='append', default=[], metavar='N,A,B', help='string belt N between parts A and B')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--game', default=os.environ.get('TIM_GAME'), help='folder with TIM.EXE (or TIM_GAME)')
    commands = parser.add_subparsers(dest='command', required=True)

    p = commands.add_parser('parts', help='list the parts of a puzzle with their numbers')
    p.add_argument('level', type=int)

    p = commands.add_parser('run', help='run a puzzle and save a picture of each frame')
    p.add_argument('level', type=int)
    p.add_argument('--out', required=True, help='folder for the pictures')
    p.add_argument('--floppy', default=os.environ.get('TIM_FLOPPY'), help='bootable DOS image (or TIM_FLOPPY)')
    add_edits(p)
    p.add_argument('--frames', type=int, default=70)
    p.add_argument('--wait', type=float, default=0, help='seconds to run before the first picture')
    p.add_argument('--gap', type=float, default=.025, help='seconds the game runs between pictures')

    p = commands.add_parser('export', help='write a copy of the game with the puzzle edited, to run elsewhere')
    p.add_argument('level', type=int)
    p.add_argument('--out', required=True, help='folder to create')
    add_edits(p)

    p = commands.add_parser('track', help='follow a colour through the frames of a run')
    p.add_argument('directory')
    p.add_argument('--box', required=True, metavar='X,Y,W,H')
    p.add_argument('--colour', default='255,0,0', metavar='R,G,B')

    p = commands.add_parser('sheet', help='tile pictures three across into one')
    p.add_argument('output')
    p.add_argument('pictures', nargs='+')

    args = parser.parse_args()
    if args.command in ('parts', 'run', 'export') and not args.game:
        sys.exit('give the game folder with --game or TIM_GAME')
    if args.command == 'parts':
        command_parts(args)
    elif args.command == 'run':
        command_run(args)
    elif args.command == 'export':
        command_export(args)
    elif args.command == 'track':
        track(args.directory, tuple(map(int, args.box.split(','))), tuple(map(int, args.colour.split(','))))
    else:
        sheet(args.output, args.pictures)


if __name__ == '__main__':
    main()
