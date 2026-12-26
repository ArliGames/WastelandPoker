"""How people sit at the table while they wait: our own loops of 20 s. Hands lie on the wood and stay there (the arms are worked out anew for every picture), the body breathes and shifts above them,
fingers and head have a little life of their own. The poses' numbers are in POSES below.   python tools/anim/rest.py [name ...]   -> build\\Data\\...\\WastelandPoker\\Rest<name>_<M|F>.hkx
Look at them with tools\\anim\\puppet.py (the game's body, without the game), measure with check_pose.py. From the sitter: x right, y ahead, z up; table's edge y 16, its top 56.5; cards (0, 34), chips (18, 30)."""
import math, os, random, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from moves import *
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'esp'))
from poses import RESTS, EVERY, OWN, TURNS, LOOKS
DOES = {p: (EVERY if p != 'Down' else ()) + OWN[p] + (TURNS if p in LOOKS else ()) for p in RESTS}
F = MAN + 'Animations/Furniture/'; SECONDS, N = 20.0, 241
LAT = {'R': 1, 'L': -1}


def wrap(a): return (a + 180) % 360 - 180
def twist(q): return wrap(math.degrees(2 * math.atan2(q[0], q[3])))
def zturn(deg): return axis((0, 0, 1), deg)


def frame(x, y, z):
    """the turn that has these three directions as its axes"""
    m = [(x[0], y[0], z[0]), (x[1], y[1], z[1]), (x[2], y[2], z[2])]; t = m[0][0] + m[1][1] + m[2][2]
    if t > 0: s = math.sqrt(t + 1) * 2; return qn(((m[2][1] - m[1][2]) / s, (m[0][2] - m[2][0]) / s, (m[1][0] - m[0][1]) / s, s / 4))
    i = max(range(3), key=lambda k: m[k][k]); j, k = (i + 1) % 3, (i + 2) % 3; s = math.sqrt(1 + m[i][i] - m[j][j] - m[k][k]) * 2; q = [0] * 4; q[i] = s / 4; q[j] = (m[j][i] + m[i][j]) / s; q[k] = (m[k][i] + m[i][k]) / s; q[3] = (m[k][j] - m[j][k]) / s; return qn(tuple(q))


# The elbow's angle is followed from picture to picture and smoothed over the whole movement, or it jumps between two places that are as good (steady.py: 900 units a second, 2026-12-20). Every call of put() in a picture has its own way
SWING = math.radians(9)      # at the most from one picture to the next (30 a second)
TRACK = {'last': {}, 'new': {}, 'use': None, 'k': 0, 'made': 0}      # made: how many bodies this picture has: each has elbows of its own (down_first() works with two)
def reached(far, most=36.42):
    """an arm is never stretched straight: a straight one has no place for its elbow, and it snapped as the arm bent again (674 degrees a second, a woman who leans back and shows her cards, 2026-12-22). From 95.5 % on it gives a little: .4 short at 98.5 %, .8 at the end"""
    s, m = .955 * most, .985 * most; return far if far <= s else s + (m - s) * (1 - math.exp(-(far - s) / (m - s)))
def tracked(n, picture, closed=False):
    """picture(k) for k in 0 to n - 1, made twice: the first time to find the elbows' ways, then with these smoothed"""
    TRACK.update(last={}, use=None); ways = {}
    for k in range(n):
        TRACK.update(k=k, new={}, made=0); picture(k); TRACK['last'] = dict(TRACK['new'])
        for key, a in TRACK['new'].items(): ways.setdefault(key, {})[k] = a
    use = {}
    for key, way in ways.items():
        use[key] = {}
        for k in way:
            wide = 3.0 if closed else min(3.0, k / 2.5, (n - 1 - k) / 2.5); total = weight = 0.0
            for j in range(-8, 9):
                i = k + j
                if closed: i %= n - 1
                if i in way:
                    w = math.exp(-.5 * (j / wide) ** 2) if wide > .2 else float(j == 0); a = way[i]; a += 2 * math.pi * round((way[k] - a) / (2 * math.pi)); total += w * a; weight += w
            use[key][k] = total / weight
    TRACK.update(use=use, last={}); out = []
    for k in range(n): TRACK.update(k=k, new={}, made=0); out.append(picture(k))
    TRACK.update(use=None, last={}, k=0); return out


class Sitter(Body):
    """a body with arms and hands that know how a person's work. Places are in the world; the body is drawn at its size"""
    rest = Body(skeletons[MAN], {})
    def __init__(s, pose, woman):
        super().__init__(skeletons[MAN], pose); s.calls = {}; s.no = TRACK['made']; TRACK['made'] += 1; s.woman = woman; s.size = SIZE[woman]; s.ref = {}
        s.own = {}
        for d in 'RL': s.ref[d] = s.turn_of(d + 'Arm_Hand'), frame(*s.hand_axes(d)); ah, _, back = s.hand_axes(d); s.own[d] = ah, (cross(ah, back) if d == 'R' else cross(back, ah)), back
    def where(s, bone): return mul(s.at(bone), s.size)
    def hand_axes(s, d):
        """ahead (along the hand), to the side (from the back of the hand, right-handed), the back of the hand"""
        w, i, m, l = (s.at(d + 'Arm_' + n) for n in ('Hand', 'Finger21', 'Finger31', 'Finger51')); lat = unit(sub(l, i)); ah = unit(sub(m, w)); back = unit(cross(lat, ah) if d == 'R' else cross(ah, lat)); return ah, cross(back, ah), back
    def look(s, yaw, pitch, roll=0.0, neck=.45):
        """the head turned that way, counted from looking straight ahead; the neck goes part of the way"""
        q = qm(axis(UP, -yaw), qm(axis(RIGHT, pitch), axis(AHEAD, roll))); want = qm(q, s.rest.turn_of('Head')); n = s.turn_of('Neck'); part = qm(slerp((0, 0, 0, 1), q, neck), s.rest.turn_of('Neck')); s.set_turn('Neck', slerp(n, part, .7)); s.set_turn('Head', want)
    def arm(s, d, wrist, elbow_z, out=0.0):
        """shoulder, elbow and wrist: the wrist at a place, the elbow at a height (the table carries it), on its own side. Returns how far off the elbow is"""
        S = s.at(d + 'Arm_UpperArm'); W = mul(wrist, 1 / s.size); ez = elbow_z / s.size; a, b = 17.97, 18.45; v = sub(W, S); far = math.sqrt(dot(v, v)); c = min(max(far, abs(a - b) + .05), a + b - .05); v = unit(v); W = add(S, mul(v, c))
        k = (a * a + c * c - b * b) / (2 * c); h = math.sqrt(max(0, a * a - k * k)); m = add(S, mul(v, k)); side = LAT[d]; e1 = cross(v, (0, 0, 1)); e1 = unit(e1) if dot(e1, e1) > 1e-6 else (1, 0, 0); e2 = cross(v, e1); best = None
        for g in range(0, 720):
            an = math.pi * g / 360; E = add(m, add(mul(e1, h * math.cos(an)), mul(e2, h * math.sin(an)))); bad = (E[2] - ez) ** 2 + .02 * max(0, 12 + out - side * E[0]) ** 2 + (30 if side * E[0] < 6 else 0)
            if best is None or bad < best[0]: best = bad, E
        E = best[1]; X, Fo = unit(sub(E, S)), unit(sub(W, E)); Z = unit(cross(X, Fo)); s.set_turn(d + 'Arm_UpperArm', frame(X, cross(Z, X), Z)); bend = math.degrees(math.acos(max(-1, min(1, dot(X, Fo))))); s.L[s.ix[d + 'Arm_ForeArm1']][1] = zturn(bend); s.place()
        r = s.rest.L[s.rest.ix[d + 'Arm_UpperArm']][1]; t = twist(qm(qc(r), s.L[s.ix[d + 'Arm_UpperArm']][1])); s.L[s.ix[d + 'Arm_UpperTwist1']][1] = axis((1, 0, 0), -.8 * t); s.L[s.ix[d + 'Arm_UpperTwist2']][1] = axis((1, 0, 0), .4 * t); s.place(); return E[2] * s.size - elbow_z, far - c
    # A wrist gives about 70 degrees up and 80 down, 20 to the thumb's side and 35 to the other, at the very most; at ease half of that (tools\\anim\\joints.py measures it; the game's own people at tables: up 40, sideways 30).
    # Until 2026-12-20 the elbow was chosen without a look at the hand: near the body it went back along the ribs, and the wrist had to bend sideways for it, by up to 67 degrees (Arli: "the wrist is at too much of an angle", "elbows held inward")
    EASY = {'up': 42.0, 'down': 38.0, 'thumb': 17.0, 'little': 22.0}; STRAIGHT = 5.0      # the skeleton's own straight hand measures 5 to the thumb's side
    def bent(s, fore, q, d):
        """how far a hand turned like q is bent up and to the thumb's side at the end of a forearm in this direction; the forearm seen from the hand"""
        turn, ref = s.ref[d]; f = [dot(qr(qm(q, qc(turn)), x), fore) for x in s.own[d]]; return math.degrees(math.atan2(-f[2], f[0])), math.degrees(math.asin(max(-1, min(1, f[1])))) - s.STRAIGHT, f
    def eased(s, fore, q, d):
        """the same hand, turned as little as it takes to have the wrist at ease"""
        def soft(x, most): k = abs(x) / most; return x if k < .7 else math.copysign(most * (.7 + .3 * math.tanh((k - .7) / .3)), x)
        up, side, f = s.bent(fore, q, d); u, t = soft(up, s.EASY['up' if up > 0 else 'down']), soft(side, s.EASY['thumb' if side > 0 else 'little'])
        if abs(u - up) + abs(t - side) < .01: return q
        a, h = math.radians(u), math.radians(t + s.STRAIGHT); g = (math.cos(a) * math.cos(h), math.sin(h), -math.sin(a) * math.cos(h)); turn = s.ref[d][0]; world = lambda v: tuple(sum(v[k] * s.own[d][k][i] for k in range(3)) for i in range(3))
        return qm(qm(qm(q, qc(turn)), between(world(g), world(f))), turn)
    def elbow(s, S, W, q, d, ez, out, near=None, hold=0.0, was=None, at=None, firm=.03):
        """where the elbow goes: on the wood or at the height asked for, clear of the ribs, and so that the wrist needs little bending"""
        a, b = 17.97, 18.45; v = sub(W, S); far = math.sqrt(dot(v, v)); c = reached(max(far, abs(a - b) + .05)); v = unit(v); k = (a * a + c * c - b * b) / (2 * c); h = math.sqrt(max(0, a * a - k * k)); m = add(S, mul(v, k)); W = add(S, mul(v, c)); side = LAT[d]
        e1 = cross(v, (0, 0, 1)); e1 = unit(e1) if dot(e1, e1) > 1e-6 else (1, 0, 0); e2 = cross(v, e1); top, edge = TOP / s.size, 16.0 / s.size
        turn, ref = s.ref[d]; thick = min(4.6 if s.woman else 5.0, ez - top if firm > .1 else 9); r = qm(q, qc(turn)); ax = [qr(r, x) for x in s.own[d]]; P = []
        def cost(an):
            E = add(m, add(mul(e1, h * math.cos(an)), mul(e2, h * math.sin(an)))); f = mul(sub(W, E), 1 / b); x = side * E[0]; F = [dot(f, y) for y in ax]; up = math.degrees(math.atan2(-F[2], F[0])); t = math.degrees(math.asin(max(-1, min(1, F[1])))) - s.STRAIGHT
            load = math.hypot(up / (70 if up > 0 else 80), t / (20 if t > 0 else 32)); u = 0 if E[1] > edge else 1 if W[1] < edge else (edge - E[1]) / (W[1] - E[1]); at_edge = E[2] + (W[2] - E[2]) * u - thick + (thick - 2.3) * u      # a sleeve is thicker than the arm: 1.1 units of it were in the wood (puppet.py, SKIN)
            return firm * (E[2] - ez) ** 2 + 2.5 * max(0, load - .25) ** 2 + .02 * max(0, side * S[0] + 8 + out - x) ** 2 + 2 * max(0, 7.5 - x) ** 2 + 6 * max(0, top - at_edge) ** 2 + (hold * ((E[0] - near[0]) ** 2 + (E[1] - near[1]) ** 2 + (E[2] - near[2]) ** 2) if near else 0), E
        if at is not None: return cost(at)[1], W, at
        n = 32
        if was is None: C = [cost(2 * math.pi * i / n)[0] for i in range(n)]; i = min(range(n), key=C.__getitem__); lo, hi = 2 * math.pi * (i - 1) / n, 2 * math.pi * (i + 1) / n
        else: C = [cost(was + SWING * i / 4)[0] for i in range(-4, 5)]; i = min(range(9), key=C.__getitem__) - 4; lo, hi = was + SWING * max(-4, i - 1) / 4, was + SWING * min(4, i + 1) / 4      # no further from the last picture than an elbow swings
        for _ in range(15):      # exactly, or the elbow trembles
            x, y = lo + (hi - lo) * .382, lo + (hi - lo) * .618
            if cost(x)[0] < cost(y)[0]: hi = y
            else: lo = x
        return cost((lo + hi) / 2)[1], W, (lo + hi) / 2
    def swing(s, d):
        """the angle of an elbow about the line from shoulder to wrist: 0 to the right, 90 back and down"""
        S, E, W = (s.at(d + 'Arm_' + n) for n in ('UpperArm', 'ForeArm1', 'Hand')); v = unit(sub(W, S)); e1 = unit(cross(v, (0, 0, 1))); e2 = cross(v, e1); m = sub(E, S); return math.atan2(dot(m, e2), dot(m, e1))
    def put(s, d, wrist, q, elbow_z, out=0.0, pivot=None, ease=True, near=None, hold=.5, swing=None, since=None, share=1.0, firm=.03):
        """an arm and its hand: the wrist there, the hand turned like q, the elbow about that high, everything at ease. pivot: a point in the hand (seen from the wrist, in the hand's own space) that must stay where it is,
        when the hand has to turn away from q: the fingertips on a card. near: where the elbow comes from or goes to: often two places are as good, and without it the elbow jumps from one to the other (steady.py).
        firm: how much the height counts beside the rest: an elbow that carries the head stands on the wood (.03 let it hover 2 to 4 units over it).
        since, share: the elbow's angle before the movement, and how much of the way from it to the new one is done: a movement begins and ends exactly where the arm lies"""
        S = s.at(d + 'Arm_UpperArm'); W = W0 = mul(wrist, 1 / s.size); want = q; ez = elbow_z / s.size; near = near and mul(near, 1 / s.size); P = add(W0, qr(q, pivot)) if pivot else None; key = d, s.no, s.calls.get(d, 0); s.calls[d] = key[2] + 1; at = swing if swing is not None else TRACK['use'][key].get(TRACK['k']) if TRACK['use'] else None; was = TRACK['last'].get(key)
        def place(W, q):
            E, W_, an = s.elbow(S, W, q, d, ez, out, near, hold, was, at, firm)
            if since is not None and share < 1: E, W_, _ = s.elbow(S, W, q, d, ez, out, at=since + math.radians(wrap(math.degrees(an - since))) * share)
            return E, W_, an
        for i in range(5 if ease else 1):
            E, W_, _ = place(W, q)
            if not ease: break
            q = s.eased(unit(sub(W_, E)), want, d); W = sub(P, qr(q, pivot)) if pivot else W
        E, W, an = place(W, q); TRACK['new'][key] = an; X, Fo = unit(sub(E, S)), unit(sub(W, E)); Z = unit(cross(X, Fo)); s.set_turn(d + 'Arm_UpperArm', frame(X, cross(Z, X), Z)); bend = math.degrees(math.acos(max(-1, min(1, dot(X, Fo))))); s.L[s.ix[d + 'Arm_ForeArm1']][1] = zturn(bend); s.place()
        r = s.rest.L[s.rest.ix[d + 'Arm_UpperArm']][1]; t = twist(qm(qc(r), s.L[s.ix[d + 'Arm_UpperArm']][1])); s.L[s.ix[d + 'Arm_UpperTwist1']][1] = axis((1, 0, 0), -.8 * t); s.L[s.ix[d + 'Arm_UpperTwist2']][1] = axis((1, 0, 0), .4 * t); s.place(); s.hand_turn(d, q); return E[2] * s.size
    def tips(s, d, share=(1, 1, 1, 0, 0)):
        """the middle of these fingertips, seen from the wrist in the hand's own space: a pivot for put()"""
        T = [s.at('%sArm_Finger%d3' % (d, f)) for f in range(1, 6)]; k = sum(share); m = tuple(sum(w * t[i] for w, t in zip(share, T)) / k for i in range(3)); return qr(qc(s.turn_of(d + 'Arm_Hand')), sub(m, s.at(d + 'Arm_Hand')))
    def hand_q(s, d, heading, pitch, roll):
        h, p = math.radians(heading), math.radians(pitch); ah = (-LAT[d] * math.sin(h) * math.cos(p), math.cos(h) * math.cos(p), math.sin(p)); lat = unit(cross(ah, (0, 0, 1))); back = cross(lat, ah); return s.ref_turn(d, ah, qr(axis(ah, LAT[d] * roll), back))
    def hand(s, d, heading, pitch, roll):
        """heading: how far the fingers point inwards; pitch: up; roll: the thumb's side up. The forearm shares the turn, as in the game's own animations"""
        h, p = math.radians(heading), math.radians(pitch); ah = (-LAT[d] * math.sin(h) * math.cos(p), math.cos(h) * math.cos(p), math.sin(p)); lat = unit(cross(ah, (0, 0, 1))); back = cross(lat, ah); r = axis(ah, LAT[d] * roll); s.hand_to(d, ah, qr(r, back))
    def ref_turn(s, d, ah, back): turn, ref = s.ref[d]; return qm(qm(frame(ah, cross(back, ah), back), qc(ref)), turn)
    def hand_to(s, d, ah, back): s.hand_turn(d, s.ref_turn(d, ah, back))
    def hand_turn(s, d, q):
        for n in ('ForeArm2', 'ForeArm3'): s.L[s.ix[d + 'Arm_' + n]][1] = (0, 0, 0, 1)
        s.place(); dev = wrap(twist(qm(qc(s.turn_of(d + 'Arm_ForeArm1')), q)) - 90 * LAT[d]) / 3
        for n in ('ForeArm2', 'ForeArm3'): s.L[s.ix[d + 'Arm_' + n]][1] = axis((1, 0, 0), dev)
        s.place(); s.set_turn(d + 'Arm_Hand', q)
    def fingers(s, d, shape, curl=(0, 0, 0, 0, 0), spread=0.0):
        """shape: {bone: turn} for the right hand or the left; curl: degrees more at the two outer joints of thumb to little finger"""
        for f in range(1, 6):
            for j in (1, 2, 3):
                n = '%sArm_Finger%d%d' % (d, f, j); q = shape[n]
                if j > 1: q = qm(q, zturn(-curl[f - 1]))
                elif spread and f > 1: q = qm(q, axis((0, 1, 0), spread * (f - 3) * LAT[d]))
                s.L[s.ix[n]][1] = q
        s.place()
    THUMB = {1: .5, 2: .9, 3: .9}      # it lies on its side and is thicker there (measured on the skin by puppet.py, 'fingers': it was 1.0 in the wood)
    PAD = {1: 1.35, 2: 1.05, 3: .95, 4: .85}      # how thick a finger is under its joints and at its tip
    def low(s, d, f, floor):
        J = [s.where('%sArm_Finger%d%d' % (d, f, j)) for j in (1, 2, 3)]; J.append(add(J[2], mul(sub(J[2], J[1]), .80))); return min(J[k][2] - s.PAD[k + 1] - (s.THUMB[k] if f == 1 else 0) - floor(J[k]) for k in (1, 2, 3))
    def drape(s, d, floor=lambda p: TOP, lift=(0, 0, 0, 0, 0), only=(1, 2, 3, 4, 5)):
        """every finger goes down at its knuckle until it lies on the wood (or what floor says); lift: how many degrees one is raised again"""
        for f in only:
            i = s.ix['%sArm_Finger%d1' % (d, f)]; q = s.L[i][1]; lo, hi = (-30, 55) if f > 1 else (-34, 22)
            for _ in range(13):
                mid = (lo + hi) / 2; s.L[i][1] = qm(q, zturn(-mid)) if f > 1 else qm(q, axis((0, 0, 1), -mid)); s.place()
                if s.low(d, f, floor) > 0: lo = mid
                else: hi = mid
            s.L[i][1] = qm(q, zturn(-(lo + hi) / 2 + lift[f - 1])); s.place()


    def behind(s, f, up, off=.05):
        """a finger of the right hand that would go through the lifted cards lies on their backs: it gives at the knuckle. The middle finger came .5 to .9 out of the face (keys7, 2026-12-20).
        up: moves.lifted. The cards' far edge lies on the wood at y 37.85; with up 0 their back is as good as the wood"""
        a = .85 * up; n = (0, -math.sin(a), -math.cos(a)); o = (0, 37.85, TOP + .06); i = s.ix['RArm_Finger%d1' % f]; q = s.L[i][1]
        def out(deg):
            s.L[i][1] = qm(q, zturn(deg)); s.place(); j2, j3 = s.where('RArm_Finger%d2' % f), s.where('RArm_Finger%d3' % f); end = add(j3, mul(unit(sub(j3, j2)), 1.1 * s.size)); return max(dot(sub(p, o), n) for p in (j3, end)) + s.SKIN[f] + off
        if out(0) <= 0: return
        lo, hi = 0, 40
        for _ in range(12):
            mid = (lo + hi) / 2
            if out(mid) > 0: lo = mid
            else: hi = mid
        out(hi)
    SKIN = {2: 1.05, 3: 1.35, 4: .95, 5: .9}      # from the middle of a fingertip to its skin, towards the card (puppet.py, "held")


def wave(seed, t, T=SECONDS, over=(1, 2, 3, 5)):
    """something slow that never repeats within a loop and fits at its ends, about -1 to 1"""
    r = random.Random(seed); return sum(math.sin(2 * math.pi * (k * t / T + r.random())) * r.uniform(.6, 1) / k ** .5 for k in over) / 2.1
def breath(seed, t, T=SECONDS, n=5):
    """0 to 1: in quickly, out slowly, no two alike"""
    u = (t / T * n + random.Random(seed).random()) % n; i = int(u); x = u - i; deep = random.Random('%s%d' % (seed, i)).uniform(.75, 1.15); up = smooth(x / .42) if x < .42 else 1 - smooth((x - .42) / .50); return up * deep
def gaze(points, t):
    """[(from second, yaw, pitch)]: holds there and goes to the next within the time its way needs, 22 degrees a second at the most"""
    out = [0, 0]
    for k in (0, 1):
        P = []
        for i, (a, *v) in enumerate(points):
            b = points[i + 1][0] if i + 1 < len(points) else SECONDS; nxt = points[(i + 1) % len(points)]; way = max(.9, math.hypot(nxt[1] - v[0], nxt[2] - v[1]) / 15); P += [(a, v[k]), (max(a + .01, b - way), v[k])]
        P.append((SECONDS, points[0][1 + k])); out[k] = curve(P, t)
    return out


def near(points, most=.28):
    """the pose's own looks, kept near the first of them: a movement of the hands begins with the head there, and from 30 degrees away the game would throw it over within half a second (heads1). Looking at people is src\\People.cpp's, on top of this"""
    return [(a, points[0][1] + (y - points[0][1]) * most, points[0][2] + (p - points[0][2]) * most) for a, y, p in points]


def shapes(file, k=0): return {n: q[1] for n, q in ((skeletons[MAN][i][0], p) for i, p in hkx.animation(hkx.load(F + file), k)[0].items()) if 'Finger' in n}
skeletons_ix = {n: i for i, (n, _, _) in enumerate(skeletons[MAN])}
DESK = shapes('DeskTerminal3rd/PoseA_Idle1.hkx'); PRAY = shapes('Pray/IdleLoop.hkx'); BOOK = shapes('Chair/RadioOp/BookIdle.hkx')
BASE = {w: poses(F + 'WritingTable/%sIdleLoop.hkx' % ('Female/' if w else ''), 2)[0] for w in (False, True)}


_p = Body(skeletons[MAN], hkx.animation(hkx.load(F + 'Pray/IdleLoop.hkx'), 0)[0]); PAIR = {d: (_p.at(d + 'Arm_Hand'), _p.turn_of(d + 'Arm_Hand')) for d in 'RL'}      # the game's praying hands


def torso(b, lean, side=0.0, turn=0.0, hips=(0, 0, 0)):
    """lean: degrees ahead of how the game's writer sits; side: to the right; turn: to the left"""
    b.L[b.ix['COM']][0] = add(b.L[b.ix['COM']][0], hips); b.place()
    for n, k in (('Spine1', .40), ('Spine2', .33), ('Chest', .27)): b.turn(n, qm(axis(UP, turn * k), qm(axis(RIGHT, -lean * k), axis(AHEAD, side * k))))


def shoulders(b, up, ahead=0.0):
    for d in 'RL': b.turn(d + 'Arm_Collarbone', qm(axis(AHEAD, -LAT[d] * up), axis(UP, LAT[d] * ahead)))


# ---------------------------------------------------------------- the poses: each is a function of the time that leaves the body b as it is then
def live(b, seed, t, lean, side=0.0, turn=0.0, hips=(0, 0, 0), sway=1.0, up=0.0):
    br = breath(seed, t); torso(b, lean - 2.3 * br + 1.8 * sway * wave(seed + 'l', t, over=(1, 2)), side + 2.4 * sway * wave(seed + 's', t, over=(1, 2)), turn + 1.8 * sway * wave(seed + 't', t, over=(1, 3)), hips); shoulders(b, up + 3.0 * br); return br


def head(b, seed, t, points, roll=0.0):
    y, p = gaze(near(points), t); b.look(y + 1.2 * wave(seed + 'y', t), p + 1.0 * wave(seed + 'p', t) - .5 * breath(seed, t), roll + y * .10 + 1.0 * wave(seed + 'r', t, over=(1, 2)))


def flat(b, d, seed, t, at, heading, pitch=5, roll=14, curl=(4, 4, 6, 8, 10), height=2.5, elbow=4.4, out=0.0, spread=0.0, lifts=(), floor=lambda p: TOP, shape=DESK):
    """a hand lying on the wood, and its forearm. lifts: (second, finger, degrees, how long)"""
    e = b.put(d, (at[0], at[1], TOP + height), b.hand_q(d, heading, pitch, roll), TOP + elbow, out); b.fingers(d, shape, [c + 1.6 * wave(seed + d + str(i), t, over=(1, 2, 4)) for i, c in enumerate(curl)], spread)
    b.drape(d, floor, [sum(deg * math.sin(math.pi * min(1, max(0, (t - a) / long))) ** 2 for a, f, deg, long in lifts if f == i + 1) for i in range(5)]); return e


def guard(b, t, w):
    """forearms on the table, a hand on either side of the cards"""
    live(b, 'guard', t, 1.0, 1.5); flat(b, 'L', 'guard', t, (-12.5, 29.0), 26, roll=16, curl=(6, 8, 11, 14, 16), lifts=((6.2, 3, 7, .9), (16.8, 2, 6, .8))); flat(b, 'R', 'guard', t, (12.2, 26.0), 20, roll=10, curl=(4, 3, 5, 8, 12), lifts=((7.4, 2, 9, .7), (8.0, 2, 8, .7), (13.6, 4, 5, 1.0)))
    head(b, 'guard', t, [(0, -3, -19), (6.0, 9, -16), (10.8, -27, -12), (15.5, -8, -24)], -2)


def folded(b, t, w):
    """forearms on the table's edge, one hand laid over the other, the cards ahead of them"""
    live(b, 'folded', t, 3.0, -1.0, 2.0); flat(b, 'L', 'folded', t, (-8.0, 23.5), 62, pitch=2, roll=8, curl=(8, 8, 10, 12, 14), height=2.3, elbow=4.4); back = b.where('LArm_Finger31'); over = lambda p: TOP + 2.7 if p[0] < 5.5 and p[1] < 29.5 else TOP + .6
    flat(b, 'R', 'folded', t, (9.6, 22.8), 58, pitch=10, roll=6, curl=(2, 10, 11, 12, 13), height=3.6, elbow=4.4, floor=over, lifts=((5.0, 2, 10, .7), (5.6, 2, 8, .6), (14.0, 3, 6, .9)))
    head(b, 'folded', t, [(0, 12, -15), (4.5, 24, -10), (9.0, 6, -24), (13.5, -16, -13)], 2)


def chips(b, t, w):
    """the left forearm across in front of the body, the right hand beside its chips"""
    live(b, 'chips', t, 0.0, 3.5, -4.0); flat(b, 'L', 'chips', t, (-6.5, 23.0), 70, pitch=2, roll=10, curl=(6, 12, 14, 17, 20), height=2.4, elbow=4.4, lifts=((9.0, 3, 6, .9),))
    flat(b, 'R', 'chips', t, (14.2, 21.5), 4, pitch=4, roll=24, curl=(4, 4, 8, 14, 18), height=2.8, elbow=3.0, out=3, lifts=((3.0, 2, 12, .5), (3.5, 2, 12, .5), (4.0, 2, 9, .5), (12.5, 2, 10, .6), (13.2, 3, 8, .6)))
    head(b, 'chips', t, [(0, 12, -17), (5.5, -6, -14), (10.0, -22, -9), (14.5, 4, -26)], 3)


def back(b, t, w):
    """leaning back in the chair, arms long, the hands still on the table"""
    live(b, 'back', t, -13.0, -2.0, 3.0, (0, -1.5, 0)); flat(b, 'R', 'back', t, (12.3, 21.5), 12, pitch=6, roll=12, curl=(4, 6, 8, 10, 12), height=2.6, elbow=-1.5, out=2, lifts=((2.2, 2, 9, .6), (2.8, 3, 9, .6), (3.4, 4, 9, .6), (11.0, 2, 8, .7)))
    flat(b, 'L', 'back', t, (-12.0, 17.8), 30, pitch=4, roll=8, curl=(5, 10, 12, 15, 18), height=2.6, elbow=-2.5, out=2)
    head(b, 'back', t, [(0, -14, -9), (5.0, -30, -11), (10.5, 8, -17), (15.0, 20, -12)], -2)


def on_head(b, point):
    """a place on the head, counted from its bone with the head upright (measured on the game's head: cheek -4.7 4 -2, chin 0 7 -5)"""
    return add(b.at('Head'), qr(qm(b.turn_of('Head'), qc(b.rest.turn_of('Head'))), point))


CARRIES = 3.2, 1.3      # how high the joint of an elbow is that stands on the wood: men, women (their arms are slimmer: at 3.2 the sleeve was 2 to 3 units over the wood)
def cheek(b, t, w):
    """the left elbow on the table, the head resting on that hand; the other forearm lies before the body. The left shoulder is ahead: straight on (turn -3 until 2026-12-21) the elbow stood 18 to the left, in the neighbour's caps"""
    live(b, 'cheek', t, 9.0, -5.0, -10.0, (0, 1.5, 0), sway=.5); y, p = gaze(near([(0, 14, -14), (6.5, 5, -20), (12.0, 18, -10)], .6), t); b.look(y + .6 * wave('cheeky', t), p + .5 * wave('cheekp', t), -15 + .7 * wave('cheekr', t, over=(1, 2)))
    q = qm(b.turn_of('Head'), qc(b.rest.turn_of('Head'))); ah, bk = qr(q, unit((.10, .18, .98))), qr(q, unit((-.97, -.22, .14)))
    if CHEEK_FIST:      # the jaw rests on the curled fingers of a loose fist (Arli, 2026-12-21: "her hand/fingers are digging into her neck a bit too much ... made into a fist")
        at = on_head(b, CHEEK_AT); wrist = add(at, add(mul(ah, -CHEEK_UP), mul(bk, CHEEK_OUT)))
        b.put('L', mul(wrist, b.size), b.ref_turn('L', ah, unit(sub(bk, mul(ah, dot(ah, bk))))), TOP + CARRIES[w], 0, near=(-19, 33, TOP + 4), firm=1.0); b.fingers('L', LOOSE_L)
    else:      # until build 19: the open hand on the jaw, the fingers in the neck
        at = on_head(b, (-4.6, 4.6, -5.6)); wrist = add(at, add(mul(ah, -4.6), mul(bk, 1.6)))
        b.put('L', mul(wrist, b.size), b.ref_turn('L', ah, unit(sub(bk, mul(ah, dot(ah, bk))))), TOP + CARRIES[w], 0, near=(-19, 33, TOP + 4), firm=1.0); b.fingers('L', DESK, [0, 34 + 3 * wave('c2', t), 40, 46, 50 + 3 * wave('c5', t)])
        for f, d in ((2, 26), (3, 32), (4, 36), (5, 38)): b.bend('LArm_Finger%d1' % f, zturn(-d))
    flat(b, 'R', 'cheek', t, (9.5, 20.6), 64, pitch=3, roll=10, curl=(5, 9, 11, 13, 15), height=2.5, elbow=4.4, lifts=((4.0, 2, 10, .6), (4.6, 2, 9, .6), (15.0, 3, 7, .8)))


def chin(b, t, w):
    """both elbows on the table, the hands closed over each other before the mouth, the chin nearly on them"""
    live(b, 'chin', t, 8.0, 1.0, 0, (0, 1.0, 0), sway=.6); y, p = gaze(near([(0, -10, -10), (5.5, -22, -10), (11.0, 10, -17)]), t); b.look(y + .8 * wave('chiny', t), p + .7 * wave('chinp', t), 2)
    H = b.at('Head'); mid = mul(add(PAIR['R'][0], PAIR['L'][0]), .5); at = add(H, (0, 9.5, -9.2)); r = axis(RIGHT, 14)
    for d in 'RL':
        wrist, turn = PAIR[d]; b.put(d, mul(add(at, qr(r, sub(wrist, mid))), b.size), qm(r, turn), TOP + CARRIES[w], 2, ease=False, firm=1.0); b.fingers(d, PRAY)


def down(b, t, w):
    """lost everything: the arms folded on the table, the head on them, turned a little aside"""
    live(b, 'down', t, 47.0, -3.0, 2.0, (0, -7.0, 0), sway=.35); flat(b, 'L', 'down', t, (6.0, 25.0), 78, pitch=0, roll=4, curl=(8, 12, 14, 16, 18), height=2.3, elbow=4.4); flat(b, 'R', 'down', t, (-5.0, 30.5), 80, pitch=2, roll=8, curl=(0, 12, 14, 16, 18), height=3.0, elbow=4.4)
    b.look(-20 + .5 * wave('downy', t), -58 + .5 * wave('downp', t), -12, neck=.6)


POSES = {'Guard': guard, 'Folded': folded, 'Chips': chips, 'Back': back, 'Cheek': cheek, 'Chin': chin, 'Down': down}


# ---------------------------------------------------------------- what they do with their hands, each out of the pose they sit in and back into it
def keep(b, d):
    """where a hand is now, to put it there again after the body has moved"""
    return b.where(d + 'Arm_Hand'), b.turn_of(d + 'Arm_Hand'), b.where(d + 'Arm_ForeArm1')[2], b.where(d + 'Arm_ForeArm1'), b.swing(d)
def again(b, d, k, moved=1.0, stands=False):
    """moved: 0 to 1, how much the body has moved: at 0 the arm is exactly as it was, or it jumps at the moment the movement begins or ends.
    stands: an elbow on the wood that carries the head keeps to its place: it slid aside by 3 as the body straightened, and back in .13 s when it went through where it had been (ChinGlad, 2026-12-22)"""
    b.put(d, k[0], k[1], k[2], ease=False, near=k[3], since=k[4], share=smooth(moved), **(dict(hold=5.0, firm=1.0) if stands else {}))


def swung(pose, c):
    """how much of an elbow's way is done when the hand has done c of its own. From the hands before the mouth it is the longest, from inside to outside: done in the middle of the hand's way as elsewhere it outran it,
    107 units a second beside 60 (2026-12-22, after Arli's "odd elbow motions" of Strong)"""
    return c if pose == 'Chin' else smooth(1.3 * c)


_curve = curve
def lead(b, t, w, pose, goal, pitch, inward, come, fingers, roll=((0, 0),), neck=((0, 0),), chest=((0, 0),), pinch=((0, 0),), spine=((0, 0),), elbow=((0, 0),), out=((0, 0),), fist=None, twist=((0, 0),), reach=((0, 0),), side=((0, 0),), face=1.0, still=False):
    """the right hand led by points, like led() in moves.py and with the same numbers, but out of any pose. The other hand stays. twist: degrees the body turns to the left, reach: the right
    shoulder ahead (both may be functions of the time); side: the body over to the right; face: how much of the body's turn the head goes along with, a head on a hand none of it;
    still: such a head and the shoulder over the elbow that carries it stay where they are"""
    curve = lambda p, t: p(t) if callable(p) else _curve(p, t); H = b.where('Head'); own = b.at('LArm_UpperArm')
    c = curve(come, t); L = keep(b, 'L'); R = keep(b, 'R'); body = 0 if pose == 'Cheek' else .5 if pose == 'Chin' else 1; lean = curve(chest, t) * body      # the head that lies on a hand stays there
    back = curve(spine, t) * body  # the lower back too, so that the shoulders go back (Win)
    turn = curve(twist, t) * (.5 if pose == 'Cheek' else body)      # turned about the spine, a head on a hand moves little
    if back: b.turn('Spine1', axis(RIGHT, -back))
    over = 0 if pose in ('Cheek', 'Chin') else curve(side, t)
    if over: b.turn('Spine1', axis(AHEAD, over))
    if turn:
        for n, k in (('Spine1', .30), ('Spine2', .35), ('Chest', .35)): b.turn(n, axis(UP, turn * k))
    if lean or back or turn:
        b.turn('Chest', axis(RIGHT, -lean)); held = still and pose in ('Cheek', 'Chin')
        if turn and (held or face != 1):      # the eyes stay with the table; a head that lies on a hand stays on it
            aside = turn * (1 if held else 1 - face); b.turn('Neck', axis(UP, -aside * .5)); b.turn('Head', axis(UP, -aside * .5))
        for _ in range(3 if held else 0): h = b.where('Head'); up = h[2] - b.where('Spine1')[2]; b.turn('Spine1', qm(axis(AHEAD, math.degrees((H[0] - h[0]) / up)), axis(RIGHT, -math.degrees((H[1] - h[1]) / up))))
        if held: j = b.at('LArm_Collarbone'); b.turn('LArm_Collarbone', between(sub(b.at('LArm_UpperArm'), j), sub(own, j)))      # and the shoulder over the elbow that carries it, or the elbow slides over the wood
        again(b, 'L', L, (abs(lean) + abs(back) + abs(turn)) / 3, pose in ('Cheek', 'Chin'))
    if reach != ((0, 0),): b.turn('RArm_Collarbone', axis(UP, LAT['R'] * curve(reach, t)))
    g = goal(t) if callable(goal) else [curve([(p[0], p[1][x], *p[2:]) for p in goal], t) for x in range(3)]; to = add(mul(R[0], 1 - c), mul((g[0], g[1], TOP + g[2]), c)); to = add(to, (0, 0, 1.6 * math.sin(math.pi * c) if c < 1 else 0))
    a = math.radians(curve(pitch, t)); v = curve(inward, t); q = aim(b, b.ref['R'][0], (-v * math.cos(a), math.cos(a), math.sin(a)), curve(roll, t)); q = slerp(R[1], q, c); b.put('R', to, q, R[2] * (1 - c) + (TOP + 5.0 + curve(elbow, t)) * c, (1.5 + curve(out, t)) * c, ease=False, near=R[3], hold=.5 * (1 - c) ** 3, since=R[4], share=swung(pose, c))
    for f, share in enumerate(fingers, 1):
        k = curve(share, t) if isinstance(share, (list, tuple)) else share
        for j in (1, 2, 3): n = 'RArm_Finger%d%d' % (f, j); i = b.ix[n]; b.L[i][1] = slerp(b.L[i][1], slerp((fist or FIST)[n], DESK[n], k), c)
    b.place(); grip = curve(pinch, t)
    if grip: base = b.at('RArm_Finger11'); b.turn('RArm_Finger11', slerp((0, 0, 0, 1), between(sub(b.at('RArm_Finger13'), base), sub(b.at('RArm_Finger23'), base)), grip))
    b.put('R', to, q, R[2] * (1 - c) + (TOP + 5.0 + curve(elbow, t)) * c, (1.5 + curve(out, t)) * c, pivot=b.tips('R'), near=R[3], hold=.5 * (1 - c) ** 3, since=R[4], share=swung(pose, c))      # what the fingertips touch stays where it is, however the wrist is eased
    if pose not in ('Cheek',): b.turn('Neck', axis(RIGHT, -curve(neck, t)))


FIST = {n: BASE[False][skeletons_ix[n]][1] for n in DESK}      # the game's writer: a hand about a pencil, thumb and forefinger stretched to it. Good for taking hold of cards
LOOSE = dict(FIST)      # nothing in the hand: the forefinger closes like the others (poses_b, 2026-12-20: it pointed out of the fist)
for _f, _bends in ((2, (0, -10, -52)), (3, (-5, -10, -26)), (4, (-2, -24, -4)), (5, (0, 0, 4))):
    for _j, _d in enumerate(_bends, 1):
        if _d: LOOSE['RArm_Finger%d%d' % (_f, _j)] = qm(FIST['RArm_Finger%d%d' % (_f, _j)], axis((0, 0, 1), _d))
LOOSE.update({'RArm_Finger11': qm(FIST['RArm_Finger11'], qm(axis((0, 0, 1), -44), qm(axis((0, 1, 0), -12.7), axis((1, 0, 0), -12)))), 'RArm_Finger12': axis((0, 0, 1), -5), 'RArm_Finger13': axis((0, 0, 1), -41)})      # and the thumb lies across them (searched for in build\\thumb.py)
LOOSE_L = {'L' + n[1:]: (-q[0], -q[1], q[2], q[3]) for n, q in LOOSE.items() if n[0] == 'R'}      # the same fist in the left hand: its finger bones are the right's mirrored (x and y turned round)
CHEEK_FIST = os.environ.get('WP_CHEEK_FIST', '1') == '1'; CHEEK_AT = tuple(float(v) for v in os.environ.get('WP_CHEEK_AT', '-3.6,6.2,-7.4').split(',')); CHEEK_UP = float(os.environ.get('WP_CHEEK_UP', '3.4')); CHEEK_OUT = float(os.environ.get('WP_CHEEK_OUT', '3.2'))
NEAR = ('Guard', 'Back')      # the hand lies where it taps; from everywhere else it has to come, and that takes a while (round 3, 2026-12-20: 0.25 s looked hasty beside so small a tap)
hang = lambda pose: ((0, 0), (.35, 1), (1.12, 1), (1.6, 0)) if pose in NEAR else ((0, 0), (.62, 1), (1.39, 1), (2.15, 0))


def tap(b, t, w, pose):
    """a check: the heel of the hand stays on the wood, the wrist gives a little, two fingers come up with it and fall twice"""
    c = curve(hang(pose), t); late = hang(pose)[1][0] - .35; R = keep(b, 'R'); has = {n: b.L[b.ix[n]][1] for n in DESK if n[0] == 'R'}; near = pose in NEAR; spot = (R[0][0], R[0][1]) if near else (13.4, 24.4)
    beat = curve(((-1, 0), (.42, 0), (.58, 1), (.68, 0, 1), (.80, .8), (.90, 0, 1), (2, 0)), t - late); early = curve(((-1, 0), (.40, 0), (.55, 1), (.665, 0, 1), (.78, .8), (.885, 0, 1), (2, 0)), t - late)
    flat(b, 'R', 'tap', 0, spot, 18, pitch=5, roll=10, curl=(4, 3, 5, 9, 13)); goal = {n: b.L[b.ix[n]][1] for n in has}; at, turn, el, *_ = keep(b, 'R')
    side = unit(cross(b.hand_axes('R')[0], (0, 0, 1))); b.put('R', add(add(mul(R[0], 1 - c), mul(at, c)), (0, 0, .35 * beat + (0 if near else 1.4 * math.sin(math.pi * c) if c < 1 else 0))), slerp(R[1], qm(axis(side, 8 * early), turn), c), R[2] * (1 - c) + el * c, near=R[3], hold=.5 * (1 - c) ** 3, since=R[4], share=swung(pose, c))
    for n in has: b.L[b.ix[n]][1] = slerp(has[n], goal[n], c)
    b.place()
    for f, deg in ((2, 10), (3, 11), (4, 5), (5, 2)): b.bend('RArm_Finger%d1' % f, zturn(deg * beat))


def knock(b, t, w, pose):
    """a check: a loose fist, knuckles twice on the wood right of the cards"""
    beat = lambda t: curve(((0, 0), (.30, 0), (.52, 1), (.66, 0, 1), (.84, .85), (.98, 0, 1), (2.0, 0)), t)
    lead(b, t, w, pose, lambda t: (13.2, 26.6, 7.2 + 4.2 * beat(t)), ((0, -16), (.30, -16), (.52, -2), (.66, -16, 1), (.84, -4), (.98, -16, 1), (2, -16)), ((0, .75),), ((0, 0), (.45, 1), (1.35, 1), (2.0, 0)), (0, 0, 0, 0, 0), fist=LOOSE, neck=((0, 0), (.45, 3), (1.35, 3), (2.0, 0)))


def given(name):
    """the movements of moves.py as they are there: caught instead of written"""
    import moves
    got = {}; old = moves.led; moves.led = lambda n, woman, seconds, goal, pitch, inward, come, fingers, roll=((0, 0),), neck=((0, 0),), chest=((0, 0),), pinch=((0, 0),), marks=(): got.update(seconds=seconds, a=(goal, pitch, inward, come, fingers, roll, neck, chest, pinch))
    try: getattr(moves, name)('', False)
    finally: moves.led = old
    return got['seconds'], got['a']


# A bet goes the way of the fingertips: src\\TableTop.cpp (kGrip and on) has the same numbers and moves the caps or chips along with them. Seen from the seat: right, ahead
GRIP, WAY, SPEED, REST, GATHER, STEADY, BRAKE = (18.6, 32.9), (-0.8129, 0.5824), 29.0, .80, .28, .26, .18
PUSH_REACH = .66      # until then the hand is on its way to the caps

FURTHER = {'Folded': .15, 'Cheek': .22, 'Chin': .60}      # so much longer takes the way to the caps from there; People::Begins tells the table

# Arli, 2026-12-22, about the push of build 20 to 27 (the body only came ahead with it): "it looked more like a robotic arm moving backward ... They would turn their torso/shoulder a bit to the side, then push out
# the caps with the arm and shoulder/torso turning back to its normal position at the same time". Measured there: the elbow shot 14 back in 0.4 s while the shoulder stood still, or even came ahead.
# So now: the body turns to the caps, a little ahead of the hand; it stays there while the fingers rest on them; and it turns back as far as the hand has pushed, no further. Nothing leans into the caps
# Arli, 2026-12-25, about builds 28 to 45: "there's some occasions where it still bugs me ... it sort of rotates the shoulders in a way that looks like too much ... they need to look down a little bit when they do it, but not
# that much"; and about a turn of half of it: "lets try it without the shoulder rotation, or extremely minimal at best ... it might have been a mistake. I think the biggest problem was that the hand was reaching back too far
# ... it doesn't have to be a perfectly realistic grab/push". Measured (build\\reachback.py): flat on the caps the hand needs the wrist 6 and the elbow 11 further back than they lie, whatever the shoulder does.
# So now the hand comes down on the caps from above with bent fingers: the wrist stays about where it was, the elbow comes back by 5 and up a little, and the body has nothing to do. As it pushes the hand lies down again
PUSH = tuple(float(v) for v in os.environ.get('WP_PUSH_TURN', '2,0,0,8').split(','))      # degrees: the body to the right, the right shoulder back, the body over to that side, the head down
PUSH_PROPPED = tuple(float(v) for v in os.environ.get('WP_PUSH_PROPPED', '4,0,0,8').split(','))      # the same with the head on a hand or over both (lead() takes half of the turn there)
PUSH_HAND = [tuple(float(v) for v in x.split(',')) for x in os.environ.get('WP_PUSH_HAND', '-28,.20,.68,3.5;-16,.55,.85,1').split(';')]      # on the caps, and when they are let go: the hand's pitch, how far it points inwards, the fingers from a loose fist to flat, the elbow higher
PUSH_FACE = 7.6      # so far the head goes to the right with it
PUSH_HOME = 1.18; PUSH_TAKES = REST + GATHER + STEADY + BRAKE + PUSH_HOME      # so long after the push has ended the hand is back; 2.7 s in all, as before


def pushed(t):
    """how far the fingertips have come since they began to push: faster and faster, steady, then a short stop. The caps are let go when the stop begins"""
    u = t - REST; a, c, b = GATHER, STEADY, BRAKE
    if u <= 0: return 0
    if u < a: return SPEED * u * u / (2 * a)
    if u < a + c: return SPEED * (u - a / 2)
    u = min(b, u - a - c); return SPEED * (a / 2 + c + u - u * u / (2 * b))
PUSH_ALL = SPEED * (GATHER / 2 + STEADY + BRAKE / 2)


def aside(t, late=0.0, home=None):
    """how far the body is turned to the caps, 0 to 1: there before the hand is, back with the push, or by itself until home"""
    there = smooth(min(1, t / (PUSH_REACH + late - .06)))
    return there * (1 - smooth((t - home[0]) / (home[1] - home[0])) if home else 1 - min(1, pushed(t - late + .05) / PUSH_ALL))


def onto(b, on, reach):
    """the wrist with which the fingertips come out at a point; reach(wrist, last) puts the hand there"""
    L = [list(x) for x in b.L]; wrist = (on[0] - 2, on[1] - 12.5, 4.6)
    for last in (False, False, True):
        b.L[:] = [list(x) for x in L]; b.place(); reach(lambda t: wrist, last)
        if not last: at = mul(add(tip(b, 2), tip(b, 3)), .5); wrist = tuple(wrist[i] + on[i] - at[i] for i in range(3))


def leans(pose, turned, down):
    """the body in a bet, for lead(): turned(t) 0 to 1, down: when the head goes down and when it is up again"""
    turn, drawn, over, nod = PUSH_PROPPED if pose in ('Cheek', 'Chin') else PUSH
    return dict(twist=lambda t: -turn * turned(t), reach=lambda t: -drawn * turned(t), side=lambda t: over * turned(t), face=PUSH_FACE / turn, still=True, neck=((0, 0), (down[0], nod), (down[1], nod), (down[2], 0)))


def on_caps(far):
    """the hand on the caps, for lead(): far 0 to 1, how much of the push is done"""
    pitch, inward, open_, high = (x + (y - x) * smooth(far) for x, y in zip(*PUSH_HAND)); return dict(pitch=((0, pitch),), inward=((0, inward),), fingers=(((0, open_),),) * 5, elbow=((0, high),))


def push(b, t, w, pose):
    """a bet: the hand comes down on the caps with bent fingers, the eyes go with it; it rests there a moment and draws some of them along to the middle, beside the own cards; the last bit the caps slide alone"""
    late = FURTHER.get(pose, 0); way = pushed(t - late); far = way / PUSH_ALL; end = REST + GATHER + STEADY + BRAKE + late
    onto(b, (GRIP[0] + WAY[0] * way, GRIP[1] + WAY[1] * way, TOP + 1.9), lambda wrist, last: lead(b, t, w, pose, wrist, come=((0, 0), (.05, 0), (PUSH_REACH + late, 1), (end + .10, 1), (end + PUSH_HOME, 0)) if last else ((0, 1), (9, 1)), **on_caps(far),
         chest=((0, 0), (PUSH_REACH + late, 1.5), (end, 4.5), (end + PUSH_HOME, 0)),
         **leans(pose, lambda t: aside(t, late), (PUSH_REACH + late, end - .15, end + .75))))


def bring(b, t, w, pose):
    """buys back in: the hand comes to where the caps always lie, as at the beginning of a bet, rests there while they come up under it, and goes back. src\\Session.cpp, kBringTakes and kBringLies"""
    late = FURTHER.get(pose, 0)
    onto(b, (GRIP[0], GRIP[1], TOP + 1.9), lambda wrist, last: lead(b, t, w, pose, wrist, come=((0, 0), (.05, 0), (PUSH_REACH + late, 1), (1.28 + late, 1), (2.4 + late, 0)) if last else ((0, 1), (9, 1)), **on_caps(0),
         chest=((0, 0), (PUSH_REACH + late, 1.5), (1.28 + late, 1.5), (2.4 + late, 0)), **leans(pose, lambda t: aside(t, late, (1.20 + late, 2.35 + late)), (PUSH_REACH + late, 1.28 + late, 2.4 + late))))


def tip(b, f):
    """the middle of a fingertip of the right hand"""
    a, c = b.where('RArm_Finger%d2' % f), b.where('RArm_Finger%d3' % f); return add(c, mul(unit(sub(c, a)), 1.1 * b.size))


def drum(b, t, w, pose):
    """the fingers of the right hand drum once or twice, little finger first"""
    for f, late in ((5, 0), (4, .07), (3, .14), (2, .21)): b.bend('RArm_Finger%d1' % f, zturn(13 * sum(math.sin(math.pi * min(1, max(0, (t - a - late) / .20))) ** 2 * k for a, k in ((.55, .9), (1.02, 1), (1.95, .7)))))
    b.turn('RArm_Hand', axis(RIGHT, 1.5 * curve(((0, 0), (.5, 1), (1.4, 1), (1.8, .5), (2.4, .5), (3, 0)), t)))


def shift(b, t, w, pose):
    """sits differently: the weight goes over to the other side, the shoulders settle. The hands stay"""
    K = {d: keep(b, d) for d in 'RL'}; held = [] if pose not in ('Cheek', 'Chin') else None; k = curve(((0, 0), (1.1, 1), (1.7, .75), (2.4, -.25), (3.6, 0)), t); h = b.turn_of('Head')
    if held is None: k *= .35
    b.L[b.ix['COM']][0] = add(b.L[b.ix['COM']][0], (1.0 * k, -.6 * abs(k), .5 * max(0, math.sin(math.pi * min(1, t / 1.3))))); b.place(); b.turn('Spine1', qm(axis(AHEAD, 3.2 * k), axis(RIGHT, 2.6 * k))); b.turn('Chest', axis(AHEAD, -2.0 * k)); shoulders(b, 3.0 * max(0, k)); b.set_turn('Head', slerp(h, qm(axis(RIGHT, -3 * max(0, k)), h), 1))
    for d in 'RL': again(b, d, K[d])


def neck(b, t, w, pose):
    """eases a stiff neck: the head leans slowly to one side, then a little to the other; the shoulders come up and sink"""
    K = {d: keep(b, d) for d in 'RL'}; k = curve(((0, 0), (1.2, 1), (1.7, 1), (2.9, -.6), (3.2, -.6), (4.2, 0)), t); up = curve(((0, 0), (1.2, 1), (1.8, 1), (2.6, -.4), (4.2, 0)), t); shoulders(b, 4.0 * up)
    for d in 'RL': again(b, d, K[d])
    b.turn('Neck', qm(axis(AHEAD, 8 * k), axis(RIGHT, -3 * abs(k)))); b.turn('Head', qm(axis(AHEAD, 9 * k), axis(UP, 4 * k)))


def jaw(b, t, w, pose):
    """the right hand comes up and rubs the chin, thumb on one side and fingers on the other, and goes back"""
    c = curve(((0, 0), (1.0, 1), (3.0, 1), (4.0, 0)), t); R = keep(b, 'R'); has = {n: b.L[b.ix[n]][1] for n in DESK if n[0] == 'R'}; b.turn('Head', axis(RIGHT, -5 * c)); rub = math.sin(2 * math.pi * (t - 1.0) / .95) * curve(((0, 0), (1.0, 0), (1.3, 1), (2.6, 1), (3.0, 0)), t)
    q = qm(b.turn_of('Head'), qc(b.rest.turn_of('Head'))); ah = qr(q, unit((-.50, -.30, .82))); bk = qr(q, unit((.28, .94, .22))); bk = unit(sub(bk, mul(ah, dot(ah, bk)))); at = on_head(b, (.2 + .5 * rub, 7.2, -6.0 - .5 * rub)); wrist = mul(add(at, add(mul(ah, -8.0), mul(bk, 1.5))), b.size)
    way = add(mul(R[0], 1 - c), mul(wrist, c)); way = add(way, (1.5 * math.sin(math.pi * c), 3.0 * math.sin(math.pi * c), 0)); b.put('R', way, slerp(R[1], b.ref_turn('R', ah, bk), c), R[2] * (1 - c) + (TOP + 5.5) * c, 4 * c, near=R[3], hold=.5 * (1 - c) ** 3, since=R[4], share=swung(pose, c))
    for n in has: b.L[b.ix[n]][1] = slerp(has[n], qm(DESK[n], zturn(0 if n[11] == '1' else {'1': -16, '2': -22, '3': -16}[n[12]])), c)
    b.place()


def palm(b, t, w, pose):
    """oh no: the right hand goes over the eyes, the head sinks into it and shakes slowly, then both come away again. Low and bent: under the brim of a hat (round 4: a fingertip came through it)"""
    c = curve(((0, 0), (.95, 1), (3.1, 1), (4.2, 0)), t); R = keep(b, 'R'); has = {n: b.L[b.ix[n]][1] for n in DESK if n[0] == 'R'}; no = math.sin(2 * math.pi * (t - 1.1) / 1.5) * curve(((0, 0), (1.1, 0), (1.5, 1), (2.6, 1), (3.1, 0)), t)
    b.turn('Head', qm(axis(UP, 5 * no), axis(RIGHT, -(10 if pose != 'Cheek' else 2) * curve(((0, 0), (1.2, 1), (3.0, 1), (4.2, 0)), t)))); q = qm(b.turn_of('Head'), qc(b.rest.turn_of('Head')))
    ah = qr(q, unit((-.74, -.02, .67))); bk = qr(q, unit((.20, .97, .12))); bk = unit(sub(bk, mul(ah, dot(ah, bk)))); at = on_head(b, (.3, 8.5, 2.0)); wrist = mul(add(at, add(mul(ah, -7.4), mul(bk, 1.6))), b.size)
    way = add(mul(R[0], 1 - c), mul(wrist, c)); way = add(way, (1.5 * math.sin(math.pi * c), 3.5 * math.sin(math.pi * c), 0)); b.put('R', way, slerp(R[1], b.ref_turn('R', ah, bk), c), R[2] * (1 - c) + (TOP + 6.5) * c, 4 * c, near=R[3], hold=.5 * (1 - c) ** 3, since=R[4], share=swung(pose, c))
    for n in has: b.L[b.ix[n]][1] = slerp(has[n], qm(DESK[n], zturn(0 if n[11] == '1' else {'1': -16, '2': -22, '3': -16}[n[12]])), c)
    b.place()


def talk(b, t, w, pose):
    """says something with the right hand: it opens, thumb up, and lies down again"""
    beat = curve(((0, 0), (.55, 0), (.85, 1), (1.15, .35), (1.45, .8), (1.9, 0), (2.8, 0)), t)
    lead(b, t, w, pose, lambda t: (14.0 + 1.0 * beat, 26.5 + 1.5 * beat, 4.8 + 2.6 * beat), ((0, -4), (.8, 16), (1.8, 12), (2.8, -4)), ((0, .45), (.8, .50), (1.8, .50), (2.8, .45)), ((0, 0), (.60, 1), (1.9, 1), (2.8, 0)), (1, .9, .85, .8, .72), roll=((0, 0), (.75, 62), (1.7, 62), (2.5, 0)),
         neck=((0, 0), (.7, 0), (.95, 4), (1.25, -1), (1.55, 3), (2.0, 0), (2.8, 0)), chest=((0, 0), (.8, 2), (1.8, 2), (2.8, 0)))


def glad(b, t, w, pose):
    """that went well: a loose fist comes up and thumps the table once, the body straightens with it"""
    up = curve(((0, 0), (.30, 0), (.66, 1), (.84, 0, 1), (.94, .10), (1.04, 0), (2.4, 0)), t)
    lead(b, t, w, pose, lambda t: (14.5, 27.0 - 1.5 * up, 3.8 + 8.0 * up), ((0, -6), (.66, 10), (.84, -4, 1), (2.4, -4)), ((0, .70),), ((0, 0), (.45, 1), (1.35, 1), (2.4, 0)), (0, 0, 0, 0, 0), fist=LOOSE, roll=((0, 0), (.5, 72), (1.4, 72), (2.1, 0)), neck=((0, 0), (.7, -7), (1.5, -5), (2.4, 0)), chest=((0, 0), (.66, -4), (.86, 1), (1.2, -2), (2.4, 0)))


def win(b, t, w, pose):
    """won the pot, calmly (Arli, 2026-12-20, in place of the game's cheer): a loose fist comes up before the chest, one short pump, then a pleased lean back,
    chin up a little, while the hand comes down to the wood again; then back into the way of sitting. Everything is 0 again at 4.4 s"""
    # 15:05 (Arli: "The initial single fist pump looked pretty good", "some of the elbows are sort of held inward to the sides"): one pump; the elbow up and out from the ribs, the forearm forward; the lean over 1.2 s
    pump = curve(((0, 0), (.45, 0), (.62, 1), (.82, 0, 1), (4.6, 0)), t)
    lead(b, t, w, pose, lambda t: (12.5, 22.0 - 4.0 * pump, 9.0 - 4.0 * pump), ((0, 8), (.4, 16), (1.35, 16), (2.2, 8), (4.6, 8)), ((0, .9),),
         ((0, 0), (.42, 1), (1.35, 1), (2.2, 0), (4.6, 0)), (0, 0, 0, 0, 0), fist=LOOSE, roll=((0, 0), (.4, 72), (1.35, 72), (2.1, 0), (4.6, 0)),
         neck=((0, 0), (1.1, -1), (2.3, -8), (3.4, -7), (4.5, 0), (4.6, 0)), chest=((0, 0), (1.1, 0), (2.3, -9), (3.4, -8), (4.5, 0), (4.6, 0)),
         spine=((0, 0), (1.1, 0), (2.3, -6), (3.4, -5), (4.5, 0), (4.6, 0)), elbow=((0, 0), (.42, 4), (1.35, 4), (2.2, 0), (4.6, 0)), out=((0, 0), (.42, 6), (1.35, 6), (2.2, 0), (4.6, 0)))
def nod(b, t, w, pose):
    """won the pot, the quiet way (Arli, 2026-12-20: "a slight lean back and subtle nod"): no hands; leaning back a little, two small nods, then back"""
    lead(b, t, w, pose, lambda t: (0.0, 0.0, 0.0), ((0, 0),), ((0, 0),), ((0, 0),), (0, 0, 0, 0, 0),
         neck=((0, 0), (.3, 0), (1.4, -4), (1.75, 3), (2.1, -3), (2.4, 1), (2.7, -3), (3.4, -3), (4.4, 0), (4.6, 0)),
         chest=((0, 0), (.2, 0), (1.4, -6), (3.4, -5), (4.4, 0), (4.6, 0)), spine=((0, 0), (.2, 0), (1.4, -4), (3.4, -3), (4.4, 0), (4.6, 0)))
def towards(b, t, w, target, body, hands, aside=(0, 0, 0)):
    """part of the way into another way of sitting: body and hands each as far as they are (0 to 1), the hands over the table and not through it; aside: the left hand lies that much elsewhere than there"""
    B = Sitter(BASE[w], w); POSES[target](B, t % SECONDS, w); KA, KB = ({d: keep(x, d) for d in 'RL'} for x in (b, B)); a = [list(x) for x in b.L]
    for i in range(len(a)): b.L[i] = [add(mul(a[i][0], 1 - body), mul(B.L[i][0], body)), slerp(a[i][1], B.L[i][1], body), a[i][2]]
    b.place()
    for d in 'LR':
        u = hands[d]; p, q = KA[d], KB[d]; to = add(q[0], aside) if d == 'L' else q[0]; b.put(d, add(add(mul(p[0], 1 - u), mul(to, u)), (0, 2.5 * math.sin(math.pi * u), .35 * min(6, math.dist(p[0], q[0])) * math.sin(math.pi * u) if p[0][2] < TOP + 8 else 3 * math.sin(math.pi * u))), slerp(p[1], q[1], u), p[2] * (1 - u) + q[2] * u, ease=False, swing=p[4] + wrap(math.degrees(q[4] - p[4])) * math.pi / 180 * u)
        for f in range(1, 6):
            for j in (1, 2, 3): i = b.ix['%sArm_Finger%d%d' % (d, f, j)]; b.L[i][1] = slerp(a[i][1], B.L[i][1], u)
        b.place()
def down_first(does, late=.6, back=1.0):
    """with the chin on the hands or the cheek in one of them nobody leans back and is glad: the hands come down on the table first, then the movement, then they go up again"""
    def do(b, t, w, pose, seconds):
        if pose not in ('Cheek', 'Chin'): return does(b, t, w, pose)
        whole = seconds + late + back - .4
        towards(b, t, w, 'Folded', curve(((0, 0), (1.15, 1), (whole - 1.3, 1), (whole - .05, 0), (whole, 0)), t),
                {d: curve(((0, 0), (wait, 0), (wait + 1.0, 1), (whole - 1.25 - wait, 1), (whole - .05 - wait, 0), (whole, 0)), t) for d, wait in (('L', .01), ('R', .13))})      # the lower hand is there first, and leaves last
        if t > late: does(b, min(seconds, t - late), w, 'Folded')
    return do


def around(b, t, w, pose, up, aside):
    """looks round: the head comes up from the cards without haste, wanders and sinks again; the shoulders go a little with it, the hands stay"""
    lift = {'Guard': 16, 'Folded': 12, 'Chips': 14, 'Back': 6}[pose] * curve(up, t); turn = curve(aside, t) - {'Guard': -3, 'Folded': 12, 'Chips': 12, 'Back': -14}[pose] * curve(up, t) * .6; K = {d: keep(b, d) for d in 'RL'}
    b.turn('Chest', axis(UP, -turn * .14)); [again(b, d, K[d]) for d in K]; b.turn('Neck', qm(axis(UP, -turn * .34), axis(RIGHT, lift * .38))); b.turn('Head', qm(axis(UP, -turn * .52), axis(RIGHT, lift * .62)))


ROUND = (((0, 0), (.2, 0), (2.0, 1), (4.9, .9), (6.9, 0), (7.2, 0)), ((0, 0), (.3, 0), (2.4, -23), (3.2, -24), (5.5, 18), (7.2, 0)))
SIDE = (((0, 0), (.2, 0), (1.8, .95), (3.7, 1), (4.9, .45), (6.6, 0), (7.0, 0)), ((0, 0), (.25, 0), (2.1, 23), (3.7, 26), (5.7, 5), (7.0, 0)))
# The way back out of a look round that is broken off (one's turn comes, or another gesture): from where the head is to where the way of sitting has it, slowly.
# The game's own way back took half a second: up to 112 degrees a second (round 7, 2026-12-20). src\\People.cpp (TurnBack) knows ROUND and SIDE and picks the nearest of these
TURN_ASIDE, TURN_UP, TURN_TAKES = (-24, -12, 0, 12, 24), (.5, 1.0), 1.5
_win, _nod = down_first(win), down_first(nod)
HOLDS = .6      # Lay and the ways back stay still so long at their end, while the next movement comes in: it doesn't hurry the rest (round 8: 42 to 46 degrees a second as the tap came in). src\\People.cpp, kHolds
GESTURES = {'Around': (7.2, lambda b, t, w, pose: around(b, t, w, pose, *ROUND)), 'Aside': (7.0, lambda b, t, w, pose: around(b, t, w, pose, *SIDE)), 'Talk': (2.8, talk), 'Palm': (4.2, palm), 'Glad': (2.4, glad), 'Win': (lambda pose: 5.8 if pose in ('Cheek', 'Chin') else 4.6, lambda b, t, w, pose: _win(b, t, w, pose, 4.6)), 'Nod': (lambda pose: 5.8 if pose in ('Cheek', 'Chin') else 4.6, lambda b, t, w, pose: _nod(b, t, w, pose, 4.6)), 'Tap': (lambda pose: hang(pose)[-1][0], tap), 'Knock': (2.0, knock), 'Push': (lambda pose: PUSH_TAKES + FURTHER.get(pose, 0), push), 'Bring': (lambda pose: 2.4 + FURTHER.get(pose, 0), bring), 'Drum': (3.0, drum), 'Shift': (3.6, shift), 'Neck': (4.2, neck), 'Jaw': (4.0, jaw)}
for _n in ('peek', 'fold', 'show'):
    _s, _a = given(_n)
    if _n == 'peek': _a = _a[:6] + (((0, 0), (.10, 0), (1.05, 13), (1.95, 13), (3.0, 0)), ((0, 0), (.15, 0), (1.10, 5), (1.90, 5), (3.0, 0))) + _a[8:]      # down to the cards and up again without haste: as it was, 20 degrees took 0.4 s (hand6)
    if _n == 'fold': _a = (((0, (11.5, 25.0, 9.0)), (.40, (10.5, 25.4, 9.0)), (.54, (10.5, 25.9, 7.2)), (.58, (10.5, 25.9, 7.2)), (.80, (10.8, 35.6, 7.6)), (.95, (11.0, 36.4, 9.5)), (1.7, (12, 27, 7))), _a[1], ((0, .95), (.6, .95), (.85, .60), (1.7, .5))) + _a[3:]      # the fingertips go the way they went; the hand no longer hooks round to them (wrist 62 degrees sideways, 2026-12-20)
    GESTURES[_n.capitalize()] = (_s, lambda b, t, w, pose, _a=_a: lead(b, t, w, pose, *_a))
    if _n == 'peek': PEEK = _a
for _i, (_s, _u) in enumerate((a, u) for a in TURN_ASIDE for u in TURN_UP):
    GESTURES['Turn%d' % _i] = (TURN_TAKES + HOLDS, lambda b, t, w, pose, _s=_s, _u=_u: around(b, t, w, pose, ((0, _u), (TURN_TAKES, 0)), ((0, _s), (TURN_TAKES, 0))))


# The cards laid down early: the player decided while they were still lifted, and the peek was cut off: the head came up at 51 to 68 degrees a second (round 5, 2026-12-20).
# Out of the hold of the peek: for LAY_HOLDS only the head moves (the game blends over from the peek meanwhile, about half a second), then the hand lays them down as at the end of the peek.
# The head comes up the whole time, slowly. src\\Session.cpp (kLayHolds) keeps the cards up as long
LAY_FROM, LAY_HOLDS = 2.1, .35
LAY = LAY_HOLDS + 3.0 - LAY_FROM
def _later(points):
    if not isinstance(points, (list, tuple)) or not isinstance(points[0], (list, tuple)): return points
    v = curve(points, LAY_FROM); return ((0, v), (LAY_HOLDS, v)) + tuple((p[0] - LAY_FROM + LAY_HOLDS, *p[1:]) for p in points if p[0] > LAY_FROM)
_g = PEEK[0]
GESTURES['Lay'] = (LAY + HOLDS, lambda b, t, w, pose: lead(b, t, w, pose, lambda t: _g(max(LAY_FROM, t - LAY_HOLDS + LAY_FROM)), *[_later(x) for x in PEEK[1:4]], tuple(_later(x) for x in PEEK[4]), _later(PEEK[5]),
                                                   ((0, 13), (LAY, 0)), ((0, 5), (LAY, 0)), _later(PEEK[8])))


# Her own cards seen from close by, as long as she holds the button (Arli, 2026-12-20): the left hand goes aside to where it lies in Guard, or it is before the cards or cut up by the camera; the right one lifts them as in the peek and holds.
# Lower lays them down out of that hold, and body and hands go back. src\\Session.cpp has the same numbers (kLookLifts, kLookMost)
# Since build 26 (Arli, 2026-12-21: "too delayed") the game's own half second from one animation to the next brings the hand there, and nobody sees the way (Session.cpp, OwnLook); since build 42 it is still lifting them when the view cuts to it (moves.looked)
LOOK_MOST, LOOK_ASIDE = 13.0, (-4.5, -2.5, 0)
def _look(b, t, w, pose):
    s = looked(t); towards(b, t, w, 'Guard', 1, {'L': 1, 'R': 1}, LOOK_ASIDE); lead(b, s if s < .949 else LAY_FROM, w, 'Guard', *PEEK[:6], ((0, curve(PEEK[6], LAY_FROM)),), ((0, curve(PEEK[7], LAY_FROM)),), *PEEK[8:])      # head and body are down from the beginning: the camera holds still
def _lower(b, t, w, pose):
    back = lambda f, u: 1 - curve(((0, 0), (LAY_HOLDS + f, 0), (LAY_HOLDS + u, 1), (99, 1)), t)
    towards(b, t, w, 'Guard', back(.35, 1.6), {'L': back(.5, 1.6), 'R': back(.6, 1.6)}, LOOK_ASIDE)
    if t < LAY: GESTURES['Lay'][1](b, t, w, 'Guard')
GESTURES['Look'] = (LOOK_MOST, _look); GESTURES['Lower'] = (8.3, _lower)      # the hands are back after LAY_HOLDS + 1.65; it goes on as the way of sitting it leads to, so that a second look can come straight out of it (cards3, 2026-12-20: the way of sitting has to come in twice first, up to 1.2 s in which the button did nothing)


def make(name, woman, N=N, gesture=None):
    frames = []; seconds = SECONDS
    if gesture: seconds, does = GESTURES[gesture]; seconds = seconds(name) if callable(seconds) else seconds; N = min(250, round(seconds * 30) + 1)      # 250: more an animation block can't hold (make.py)
    def picture(k):
        t = seconds * k / (N - 1); b = Sitter(BASE[woman], woman); POSES[name](b, t % SECONDS, woman)
        if gesture: does(b, t, woman, name)
        if gesture and gesture != 'Knock':      # no finger in the wood: one that would be is laid on it
            for f in range(1, 6):
                if b.low('R', f, lambda p: TOP) < 0: b.drape('R', only=(f,))
        if gesture in ('Peek', 'Lay', 'Look', 'Lower'):
            for f in (2, 3, 4, 5): b.behind(f, lifted(gesture, t))
        return b.pose()
    frames = tracked(N, picture, closed=not gesture)
    save(MAN, 'Rest%s%s_%s' % (name, gesture or '', 'MF'[woman]), MAN + 'Animations/Furniture/WritingTable/%sIdleLoop.hkx' % ('Female/' if woman else ''), frames, seconds)


def go(a, b_, woman):
    """from one way of sitting to another as a person does it: the body goes first, the hands follow one after the other, over the table and not through it"""
    ends = []; seconds = 1.9; N = round(seconds * 30) + 1; frames = []
    for n in (a, b_): x = Sitter(BASE[woman], woman); POSES[n](x, 0.0, woman); ends.append(x)
    A, B = ends; KA, KB = ({d: keep(x, d) for d in 'RL'} for x in ends); hands = [i for n, i in A.ix.items() if 'Arm_' in n and 'Collarbone' not in n]
    for k in range(N):
        t = seconds * k / (N - 1); b = Sitter(BASE[woman], woman); c = smooth(t / 1.5)
        for i in range(len(b.L)): b.L[i] = [add(mul(A.L[i][0], 1 - c), mul(B.L[i][0], c)), slerp(A.L[i][1], B.L[i][1], c), A.L[i][2]]
        b.place()
        for d, late in ((('R', .05), ('L', .28)) if b_ != 'Folded' else (('R', .34), ('L', .02))):      # the hand that lies below comes down first
            u = smooth((t - late) / 1.45); p, q = KA[d], KB[d]; far = math.dist(p[0], q[0]); at = add(mul(p[0], 1 - u), mul(q[0], u)); b.put(d, add(at, (0, 0, min(3.2, .35 * far) * math.sin(math.pi * u))), slerp(p[1], q[1], u), p[2] * (1 - u) + q[2] * u, swing=p[4] + wrap(math.degrees(q[4] - p[4])) * math.pi / 180 * u)
            for f in range(1, 6):
                for j in (1, 2, 3): i = b.ix['%sArm_Finger%d%d' % (d, f, j)]; b.L[i][1] = slerp(A.L[i][1], B.L[i][1], u)
            b.place()
        frames.append(b.pose())
    save(MAN, 'Rest%sTo%s_%s' % (a, b_, 'MF'[woman]), MAN + 'Animations/Furniture/WritingTable/%sIdleLoop.hkx' % ('Female/' if woman else ''), frames, seconds)


def homes(near_=3.0):
    """when in its loop the head of each way of sitting is where the loop begins: every movement out of it starts there, and begun elsewhere the head jumps by up to 12 degrees (wait1, 2026-12-20)"""
    import hkx; out = ['// written by tools\\anim\\rest.py: HOME(way of sitting, from, to): seconds of its loop in which the head is within %.0f degrees of where it begins' % near_]
    for n in POSES:
        raw = open(os.path.join(ROOT, 'build', 'Data', *MAN.rstrip('/').split('/'), 'Animations', 'WastelandPoker', 'Rest%s_M.hkx' % n), 'rb').read(); inf = hkx.animation(raw, 0)[1]; D = []
        for k in range(inf['frames']): b = Sitter(hkx.animation(raw, k)[0], False); b.place(); D.append(qr(qm(b.turn_of('Head'), qc(b.rest.turn_of('Head'))), (0, 1, 0)))
        ok = [math.degrees(math.acos(max(-1, min(1, sum(a * c for a, c in zip(d, D[0])))))) < near_ for d in D]; step = inf['duration'] / (inf['frames'] - 1); k = 0
        while k < len(ok):
            e = k
            while e < len(ok) and ok[e]: e += 1
            if e - k > 1: out.append('HOME(%s, %.1ff, %.1ff)' % (n, k * step, (e - 1) * step))
            k = e + 1
    open(os.path.join(ROOT, 'src', 'RestHomes.inc'), 'w', newline='\n').write('\n'.join(out) + '\n'); print('\n'.join(out))


if __name__ == '__main__':
    from concurrent.futures import ProcessPoolExecutor
    quick = '-quick' in sys.argv; names = [a for a in sys.argv[1:] if a in POSES] or list(POSES); only = [a for a in sys.argv[1:] if a in GESTURES]; jobs = []      # -quick: only a few moments of the loops, to look at a pose
    for n in names:
        for w in ((False,) if '-m' in sys.argv else (False, True)): jobs += [(n, w, 11 if quick else N)] * (not only) + [(n, w, N, g) for g in DOES[n] if g in only or not only and not quick]
    with ProcessPoolExecutor(max(4, (os.cpu_count() or 8) - 4)) as ex: [f.result() for f in [ex.submit(make, *j) for j in jobs] + [ex.submit(go, a, b, w) for a in POSES for b in POSES for w in (False, True) if a != b and not quick and not only and (a in names or b in names)]]
