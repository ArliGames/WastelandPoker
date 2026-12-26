"""What people do at the table: the animations the plugin plays. One list for both sides: make_esp.py makes an idle of each, and running this file writes src\\Poses.inc with their names, numbers and lengths.
  python tools/esp/poses.py src/Poses.inc
Idle 0x840 + 2 * n is the man's, the next one the woman's; 'loop' goes on until something else is asked for, 'once' ends by itself. Never change the order: only add at the end.
WastelandPoker\\... are the game's own without pen, clipboard and noises (tools\\anim\\clean.py)."""
import os, sys
F = 'Furniture\\'
LIST = [   # name in the plugin, loop or once, file for men, file for women
    ('Arms', 'loop', 'WastelandPoker\\Arms_M', 'WastelandPoker\\Arms_F'),                           # forearms on the table, looking down
    ('ArmsUp', 'loop', 'WastelandPoker\\ArmsUp_M', 'WastelandPoker\\ArmsUp_F'),                         # the same, head up
    ('HeadInHand', 'loop', F + 'Chair\\RadioOp\\BookIdle', F + 'Chair\\RadioOp\\BookIdle'),                         # elbow on the table, head resting on the hand
    ('HandsOut', 'loop', 'WastelandPoker\\HandsOut_M', 'WastelandPoker\\HandsOut_F'),           # both hands before them on the table
    ('Upright', 'loop', F + 'Chair\\Neutral\\PoseA_Idle1', F + 'Chair\\Female\\PoseA_Idle1'),
    ('Slumped', 'loop', F + 'Chair\\Depressed\\PoseA_Idle1', F + 'Chair\\Depressed\\PoseA_Idle1'),
    ('Despair', 'loop', 'WastelandPoker\\Despair', 'WastelandPoker\\Despair'),                                                # head down on the table
    ('Study', 'loop', F + 'ReadingNewsPaper\\Sitting\\PoseA_Idle1', F + 'ReadingNewsPaper\\Sitting\\PoseA_Idle1'),  # bent low over the table
    ('HandsOnTable', 'once', 'WastelandPoker\\OnTable_M', 'WastelandPoker\\OnTable_F'),                 # from the lap onto the table
    ('HandsOffTable', 'once', 'WastelandPoker\\OffTable_M', 'WastelandPoker\\OffTable_F'),
    ('RubFace', 'once', F + 'Chair\\Neutral\\PoseA_IdleFlavor2', F + 'Chair\\Female\\PoseA_IdleFlavor3'),
    ('FacePalm', 'once', 'Newscaster_PoseB_PCap', 'Newscaster_PoseB_PCap'),
    ('Spread', 'once', 'WastelandPoker\\Spread', 'WastelandPoker\\Spread'),                             # arms wide on the table
    ('LeanIn', 'once', 'Quest\\Cheering\\Sit\\Booing2', 'Quest\\Cheering\\Sit\\Female\\Booing2'),                   # forward, a hand on the hip
    ('Cheer', 'once', 'Quest\\Cheering\\Sit\\Cheering1', 'Quest\\Cheering\\Sit\\Female\\Cheering1'),                # arms up
    ('Clap', 'once', 'Quest\\Cheering\\Sit\\Cheering2', 'Quest\\Cheering\\Sit\\Female\\Cheering2'),
    ('Boo', 'once', 'Quest\\Cheering\\Sit\\Booing1', 'Quest\\Cheering\\Sit\\Female\\Booing1'),
    ('TalkA', 'once', F + 'Chair\\Neutral\\PoseA_Talk_L2', F + 'Chair\\Female\\PoseA_Talk_L2'),
    ('TalkB', 'once', F + 'Chair\\Neutral\\PoseA_Talk_M1', F + 'Chair\\Female\\PoseA_Talk_M1'),
    ('TalkC', 'once', F + 'Chair\\Neutral\\PoseA_Talk_M3', F + 'Chair\\Female\\PoseA_Talk_M3'),
    ('TalkD', 'once', F + 'Chair\\Elderly\\alt_PoseA_Talk_L2', F + 'Chair\\Elderly\\alt_PoseA_Talk_L2'),
    ('ShiftA', 'once', F + 'Chair\\Neutral\\PoseA_IdleFlavor3', F + 'Chair\\Female\\PoseA_IdleFlavor2'),
    ('TapCards', 'once', 'WastelandPoker\\TapCards_M', 'WastelandPoker\\TapCards_F'),                   # a check: fingertips twice on the cards (tools\\anim\\moves.py)
    ('Knock', 'once', 'WastelandPoker\\Knock_M', 'WastelandPoker\\Knock_F'),                            # a check: knuckles twice on the wood
    ('Push', 'once', 'WastelandPoker\\Push_M', 'WastelandPoker\\Push_F'),                               # a bet: the right hand pushes the chips ahead
    ('Peek', 'once', 'WastelandPoker\\Peek_M', 'WastelandPoker\\Peek_F'),                               # the two cards are lifted at their near edge, held, laid down
    ('Fold', 'once', 'WastelandPoker\\Fold_M', 'WastelandPoker\\Fold_F'),                               # the two cards are flicked to the middle
    ('Show', 'once', 'WastelandPoker\\Show_M', 'WastelandPoker\\Show_F'),                               # the two cards are turned over
]
FIRST = 0x840

# Our own ways of sitting (tools\\anim\\rest.py, 2026-12-20) and what hands do out of each: RESTS[r] loops are idle 0xE00 + 2 * r (woman's + 1), then every movement of DOES in this order; 0xF9C + 2 * r the loops once more as gestures
RESTS = ('Guard', 'Folded', 'Chips', 'Back', 'Cheek', 'Chin', 'Down')      # Down: lost everything, the head on the arms
EVERY = ('Tap', 'Knock', 'Push', 'Peek', 'Fold', 'Show', 'Talk', 'Palm', 'Glad', 'Lay', 'Win', 'Nod', 'Look', 'Lower', 'Bring')      # Lay: the cards laid down early, out of the hold of Peek (round 5)
OWN = {'Guard': ('Drum', 'Shift', 'Jaw', 'Around', 'Aside'), 'Folded': ('Shift', 'Neck', 'Jaw', 'Around', 'Aside'), 'Chips': ('Drum', 'Shift', 'Neck', 'Around', 'Aside'), 'Back': ('Drum', 'Shift', 'Jaw', 'Around', 'Aside'), 'Cheek': ('Drum', 'Shift'), 'Chin': ('Shift', 'Neck'), 'Down': ()}      # small movements of their own
TURNS, LOOKS = tuple('Turn%d' % i for i in range(10)), ('Guard', 'Folded', 'Chips', 'Back')      # the ways back out of a look round broken off (round 7), from the ways of sitting that look round
DOES = [(r, d) for r in RESTS for d in (EVERY if r != 'Down' else ()) + OWN[r] + (TURNS if r in LOOKS else ())]
GOES = [(a, b) for a in RESTS for b in RESTS if a != b]      # from one way of sitting to another: idle 0xFAA and on
FIRST_REST, FIRST_PASSING, FIRST_GOING = 0xE00, 0xF9C, 0xFAA
# What the player's own body does when a key is pressed, once more for the other of the game's two slots (what plays there comes in at once, over the slot that is busy): 0xD00 + 2 * (way of sitting * len(BOTH) + movement) + 1 for the small size. src\\People.cpp, kBoth: the same order
BOTH, FIRST_OTHER = ('Tap', 'Knock', 'Push', 'Fold', 'Look', 'Lower'), 0xD00      # until 2026-12-21 at 0x900, on top of the spoken lines: no line was found and nobody spoke in build 18
assert FIRST_OTHER + 2 * len(RESTS) * len(BOTH) <= FIRST_REST
assert FIRST_REST + 2 * (len(RESTS) + len(DOES)) <= FIRST_PASSING and FIRST_PASSING + 2 * len(RESTS) <= FIRST_GOING and FIRST_GOING + 2 * len(GOES) <= 0x1000

if __name__ == '__main__':
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'anim'))
    import hkx
    ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); out = ['// written by tools\\esp\\poses.py; POSE(name, loop, seconds for men, seconds for women)']

    def seconds(f):
        own = os.path.join(ROOT, 'build', 'Data', 'Meshes', 'Actors', 'Character', 'Animations', f + '.hkx')
        d = open(own, 'rb').read() if os.path.exists(own) else hkx.load('Meshes/Actors/Character/Animations/' + f.replace('\\', '/') + '.hkx'); return hkx.animation(d, 0)[1]['duration']
    for name, kind, man, woman in LIST: out.append('POSE(%s, %s, %.2ff, %.2ff)' % (name, 'true' if kind == 'loop' else 'false', seconds(man), seconds(woman)))
    own = lambda n: seconds('WastelandPoker\\Rest%s_M' % n)
    rests = ['// written by tools\\esp\\poses.py: our own ways of sitting REST(name), what hands do out of each DOES(way, movement, seconds), from one to another GOES(from, to, seconds)'] + ['REST(%s)' % r for r in RESTS] + ['DOES(%s, %s, %.2ff)' % (r, d, own(r + d)) for r, d in DOES] + ['GOES(%s, %s, %.2ff)' % (a, b, own(a + 'To' + b)) for a, b in GOES]
    f = os.path.join(os.path.dirname(sys.argv[1]), 'Rests.inc'); text = '\n'.join(rests) + '\n'
    if not os.path.exists(f) or open(f).read() != text: open(f, 'w', newline='\n').write(text); print('wrote', f, len(rests) - 1)
    new = '\n'.join(out) + '\n'
    if not os.path.exists(sys.argv[1]) or open(sys.argv[1]).read() != new: open(sys.argv[1], 'w', newline='\n').write(new); print('wrote', sys.argv[1], len(LIST), 'poses')
