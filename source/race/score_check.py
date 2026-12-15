"""Focused differential tests for the stunt scoring path. Arguments as in check.py."""
from itertools import product
from collections import Counter
from check import Race, calls, event, root, verify

addresses = {row.split('\t')[2]: int(row.split('\t')[0],16)
             for row in (root/'map.tsv').read_text().splitlines()[1:]}
counts = Counter()


def step(s, name, *args):
    routine = 'race_' + name
    verify(addresses[routine], routine, counts[name], s, args)
    counts[name] += 1


def initial():
    s = Race()
    s.event = event
    s.ticks = 12345
    s.sound = 77
    s.top = 22528
    s.speed = 15000
    s.thrust = 200
    s.ramp_scale = 100
    s.track[:] = [0,0,640,0,0,336,0,0,0]
    s.lateral = 320*256
    s.lane = 40
    s.width = 1536
    s.left, s.right = 0, 640
    s.clock_ms = 12345
    s.y = 336*256
    s.target_ms = 60000
    return s


def masks():
    # The yaw case checks each mark individually when the sum isn't three.
    for flags in ((1,2,0,0), (1,-1,0,1), (0,2,0,1), (1,0,9,7)):
        s = initial()
        s.spin[:] = flags
        step(s, 'score')
    for m in range(4096):
        s = initial()
        for i, bank in enumerate((s.spin, s.flip, s.barrel)):
            bank[:] = [(m >> (4*i+j)) & 1 for j in range(4)]
        step(s, 'score')


def thresholds():
    for points, combo, options in product(range(15), (0, 3, 4, 8, 9), range(16)):
        s = initial()
        s.points, s.combo = points, combo
        s.spins, s.rolls, s.flips = points % 2, 1, points % 3
        s.timed, s.mode = options & 1, options & 2
        s.award_busy, s.inhibit4 = options & 4, options & 8
        step(s, 'score')
        assert s.combo == points + combo
        assert calls == ([(1,min(17,points+7))] if points else [])
    for delta in (-9000,-6000,-3000,0,5000,10000,15000):
        for eps in (-1,0,1):
            s = initial()
            s.elapsed_ms = s.target_ms + delta + eps
            step(s, 'results')


def landing():
    for frames, y, roll, pitch, backward in product(
            (2,3,4,5,8,9), (102399,102400),
            (528,529,640,641,3455,3456,3567,3568),
            (640,641,3454,3455,3839,3840), (0,1)):
        s = initial()
        s.air_frames, s.y, s.roll, s.pitch, s.backwards = frames,y,roll,pitch,backward
        s.points = 13
        step(s, 'land')
        assert (s.points == 0) == (frames > 8 and y < 102400)
    for code, clearance, ground in product((0,1), (-26,-25), (440,441)):
        s = initial()
        s.air_frames, s.jump_fault, s.clearance = 9, code, clearance
        s.track[5] = ground
        s.spin[:] = (1,0,1,0)
        step(s, 'land')
        assert s.missed == bool(code or clearance < -25 or ground > 440)


def sequences():
    # Cross quadrant boundaries in either direction. A midpoint can catch
    # a quadrant that neither endpoint occupies. Simultaneous spins,
    # flips and rolls accumulate bonuses in the original's axis order.
    for axes, amount, direction in product(range(1,8), (512,1024,2048), (-1,1)):
        s = initial()
        step(s, 'reset')
        for angle in range(0,8193,amount):
            s.yaw = direction*angle if axes & 1 else 0
            s.pitch = direction*angle if axes & 2 else 0
            s.roll = direction*angle if axes & 4 else 0
            step(s, 'sample')
        s.air_frames = 17
        step(s, 'land')
        assert s.combo > 0
        total = s.combo
        s.grace = 2
        # The first conversion occurs after two grace frames. Each trail
        # insertion resets grace to five even when the pool has filled.
        for i in range(3 + 6*(total-1)):
            s.frame = i
            step(s, 'control')
            assert s.tricks == (i + 4) // 6
        step(s, 'results')
        assert s.result_tricks == total and s.combo == 0, (axes, amount, direction)


def sample_edges():
    # Sweep the complete yaw circle with all nonzero quadrants marked.
    # The alignment test admits two separate 256-unit windows.
    for angle in range(-2048,2048):
        s = initial()
        s.spin[:] = (0,1,1,1)
        s.yaw, s.prev_yaw = angle, angle + 524288
        step(s, 'sample')
        assert s.spins == int(-128 <= angle < 128 or 384 <= angle < 640)
    for quadrant, bias, eps, direction in product(range(4), (256,512), (-1,0,1), (-1,1)):
        s = initial()
        angle = quadrant*1024 - bias + eps
        s.pitch = s.yaw = s.roll = angle
        s.prev_pitch = s.prev_yaw = s.prev_roll = 524288 + angle + direction*2049
        step(s, 'sample')


def boost_edges():
    for speed, delta, timed in product(
            (0,1280,1281,15360,15361,22528,23296,28160,300000,-2147483648,2147483647),
            (-1280,-1,0,768,1280,1536,7680), (0,1)):
        s = initial()
        s.speed, s.timed, s.remaining = speed, timed, 0
        step(s, 'adjust_speed', delta)
        step(s, 'speed_band')


def limits():
    for n in (-2147483648, -1, 0, 1, 2147483647):
        s = initial()
        s.speed = s.combo = s.points = n
        step(s, 'add', n)
        step(s, 'score')
        s.elapsed_ms, s.target_ms = n, -2147483648
        step(s, 'results')
        s.pitch = s.roll = s.yaw = n
        step(s, 'reset')
        step(s, 'sample')


if __name__ == '__main__':
    masks()
    thresholds()
    landing()
    sequences()
    sample_edges()
    boost_edges()
    limits()
    print(dict(counts),sum(counts.values()),'scoring comparisons passed')
