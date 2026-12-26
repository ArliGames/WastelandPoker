"""What people say at the table: recorded lines of the game, chosen by their text out of docs/voice_lines.csv (nobody has listened to all of them). One list for both sides: make_esp.py makes
a line of our own of each, which only points at the game's sound (DNAM), and running this file writes src\\Voices.inc: the line's number, the moment it is for, the length in tenths of a second as guessed from its words, and the voices that have it.
  python tools/esp/voices.py src/Voices.inc
Left out: lines from a fight (shouted), lines that name a place or a person, sums of caps that would be wrong."""
import collections, csv, os, re, sys
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'); TOPIC, FIRST = 0x8F0, 0x900
MOMENTS = ['Greet', 'Talk', 'Wait', 'Hmm', 'Call', 'Raise', 'AllIn', 'Fold', 'Win', 'Lose', 'React', 'Laugh', 'Leave']   # the order of Voices::Moment
VOICES = [('MaleBoston', 0x23323), ('FemaleBoston', 0x23324), ('MaleRough', 0x2D), ('FemaleRough', 0x2E), ('MaleEvenToned', 0x13AD2), ('FemaleEvenToned', 0x13ADD), ('MaleGhoul', 0x23321), ('FemaleGhoul', 0x23322),
          ('MaleOld', 0xCEAA3), ('FemaleOld', 0xCEAA2), ('NPCFPiper', 0x1928A), ('NPCFCait', 0x7924A), ('NPCMMacCready', 0x27410), ('NPCMHancock', 0x22614), ('NPCMNickValentine', 0x23338), ('NPCMPrestonGarvey', 0x19FDE),
          ('NPCFCurie', 0x1647BF), ('NPCMDeacon', 0x45ACA), ('NPCMPaladinDanse', 0x27688), ('NPCMX6-88', 0xBBEE7), ('NPCMStrong', 0x27689), ('RobotCurie', 0x27687), ('RobotMrHandy', 0x19FE3),
          ('RobotProtectron', 0x6E5A1), ('RobotAssaultron', 0x6E5A2), ('RobotTakahashi', 0x1A04E)]
SETTLERS = {   # the game's line numbers
 'Greet': '157CAD 19FFCD 192340 186772 123041 6857A 68571 68572 D8FFA 18EA13 6202B 6202C 1A95DB 194324 F8F0C F8F0D 2C871 17D558 17D559 18F9DB 18F9DA',
 'Talk': '122FF3 1A95F3 1A95EF 1A95BA 1A95D8 1A95DA 76AB1 15524D 1569FE 1569FF 156A00 156A08 18BAA7 111F56 1AC734 1AC736 1679C0 1679C3 1C88A1 1C8897 1C889E 345A1 143A41 14CE9A 84A0D 1791E3 18BA82',
 'Wait': '1263CC 1263CE 1791E3 18BA87 1905CB 18A6CE 84A0A 84A0C 112090 84A0D 84A0E',
 'Hmm': 'D2C19 3D782 392F6 19D6B2 43951',
 'Call': 'D2C32 43998 D2C18 4395C 1A95A9 1A95A8 190999 1909CC 112035 16CC6F 1263C6 17E882 1AB53 2093A 2093C 18E9CB 18BAB5 19059D 106EC9 68574 A3A33 106C0F 1263B3 2C614 B8549 B84EA 1A95BD 70D94 D7671 1AC7E5 FA7EA 1360A6',
 'Raise': '16EB01 19EFAA D2C33 19058C 1939DA C45C3 10C878 11207D 16A76C 16A76B A3A37 1574C0 52382 190E06 190E08 3D61B 8C9D4 192D3A 106C27 17AE2A 1954A1 1263D9',
 'AllIn': '17AE27 133C01 5B76F A3A45 11207D 1939DA 17E87A',
 'Fold': '1F972 2D994 439CD 43969 439CE 43987 35938 56628 18BA93 4C913 10C880 1263D0 1263C3 18F54 70DAD 5FC80 DECC7 1C888F 1263D6 133C36 19430B 15DC8E',
 'Win': '5DB8B 3593A 34219 3421A 35E79 17A61A 1478E1 157CB1 18BA97 18BAA0 56641 56677 A006E 11207C 11207E 11208E 11208F 11208C 12543A 181E3D 11E2A7 1AC7C0 FA7E9',
 'Lose': '1ABC3C 1ABC3E 99894 F4BD6 F4BD4 F4BD5 1236DE 61BAB 15374C 153752 1A89C3 192D2A 1AC666 14CE91 A006A 4C911 164458 1120BD 1120BB 1120CC 1120CB 18F07 19B420 6857D 18F9FF 106C20 1475D5 568CD 18007D',
 'React': '17FCDD 16C27E 16CC14 157CB2 18E3EF 5663D 56643 19DF64 17A615 18BA94 122FD2 11208D 112092 6857C 5FBB6 62008 A1593 134424 1C8895 10C7A0',
 'Laugh': '10C76D 111F15',
 'Leave': '13B3DE 18E9F7 18E9FB 5220A 1069F0 1069E9 19B41E 1C8891 143A43 143A44 1A95B9 4399D 125441 17E757 194309'}
# robots (Arli, 2026-12-21: "is there any? ... Kleo ... the protectron ... Drinking Buddy who is a protectron and he had a lot of jokes and maybe some robot laughing"): found by tools\esp\robotlines.py
# (build\robotlines.txt), chosen by their text. RobotProtectron: Drinking Buddy's lines and those of every Protectron; RobotAssaultron: KL-E-0's and every Assaultron's; RobotTakahashi: his only line.
# Robots built at the robot workbench (Automatron) have voices of DLCRobot.esm and are not among these. Part 1 of each line (17D544, 75E51 have more parts: only the first is played).
ROBOTS = {
 'RobotProtectron': {
  'Greet': [(0xF3796, 'Powering up. Protectron on duty!'), (0x183E82, 'Commencing normal operations.'), (0x178A91, 'Greetings, buddy.'), (0x178A93, 'Hey there, pal.'), (0x178A92, 'Good to see you again.'), (0x17962B, "How's it going, friend?")],
  'Talk': [(0x17962A, "Boy, that sure is some WEATHER we're having."), (0x178A95, 'How about that... local sports team... Did you see the game last week?'), (0x17962C, 'Engaging compliment subroutine. Looking good!'),
           (0x179623, 'Ffft... Excuse me, just the fermentation process.'), (0x178AA6, 'Chemically speaking, alcohol IS a solution.'), (0xAC633, 'All is well.'), (0x1C5A2D, 'Warning: Union violation detected. Last recorded break was 9999 hours ago.'), (0xAC635, 'Warning. Overdue for maintenance.')],
  'Wait': [(0xBF9B1, 'Your cooperation is requested.'), (0x1761E5, 'Very well. Standing by.')],
  'Hmm': [(0xBF9C2, 'Calculating chance of success... 50%.')],
  'Call': [(0xBF9C2, 'Calculating chance of success... 50%.'), (0x1761E1, 'Understood.')],
  'Raise': [(0xBF9C1, 'Calculating chance of success... 80%.'), (0xBF9BD, 'Continued resistance is unlawful.'), (0xBF9BB, 'Put down your weapons and submit to authority.')],
  'AllIn': [(0xC160B, 'Commencing lawful use of deadly force.'), (0xBF9AD, 'Engaging hostile target.')],
  'Fold': [(0xBF9C3, 'Calculating chance of success... 20%.'), (0x667EF, 'Calculating chance of survival... 0 percent. Commencing tactical withdrawal.'), (0xC15E5, 'False alarm. Standing down.')],
  'Win': [(0xC15DD, 'Law and order has prevailed.'), (0xC1567, 'Surrender... accepted.'), (0x1761DE, 'Very good. I appear to be operating at an optimal level.'), (0xC15DB, 'Situation... normal. Law and order has been restored.')],
  'Lose': [(0xBF9C4, 'Calculating chance of success... less than 5%. Your safety can no longer be guaranteed.'), (0xBF9BF, 'Warning. Repair urgently required.'), (0xBF9BE, 'Warning. Systems failure imminent.'), (0x19699, 'Error. Response not recognized.')],
  'React': [(0xC1586, 'That is stealing. Stealing is prohibited.'), (0xC157E, 'Antisocial behavior detected.'), (0x1C5A1F, 'Subject appears to be deceased.')],
  'Laugh': [(0x17D544, 'Ha. Ha. Ha. That\'s a good one.')],
  'Leave': [(0xF3795, 'Shutting down. Unit Offline.'), (0xF3794, 'Shut-down signal received. Unit returning to charge pod.'), (0x179626, 'Have a good one.'), (0x179627, 'See you around, pal.')]},
 'RobotAssaultron': {
  'Greet': [(0x85136, 'See something you like?'), (0x75E51, "So what'll it be?"), (0x75E52, 'Now, are we doing business?')],
  'Talk': [(0x85138, "Staring's free. Everything else is wholesale."), (0x4AC16, "Looking is free. I don't do free, baby.")],
  'Wait': [(0x85137, "Don't keep me waiting, baby."), (0x10BFDC, "A girl doesn't like to be kept waiting."), (0x10BFD9, 'Indecisiveness may get you killed one day...'), (0x10BFDA, 'Afraid of commitment?')],
  'Hmm': [(0xC16CE, 'Analyzing hostile - calculating kill probability.'), (0xC16A1, 'Scanning...')],
  'Call': [(0x10BFD8, 'Everyone always wants a free peek...'), (0xC16A1, 'Scanning...')],
  'Raise': [(0xC16CD, "There's no way out of this!"), (0xC16AD, 'No quarter!')],
  'AllIn': [(0xC16C9, 'You are facing an Assaultron class combat robot. Death is inevitable.'), (0xC16D4, 'This fight is already over, human!'), (0xC16CC, 'Running elimination subroutines!')],
  'Fold': [(0x10BFD6, 'Regretful...'), (0xC169A, 'Standing down.'), (0x667F0, 'Reassessing tactical parameters.')],
  'Win': [(0x10BFD7, "Don't expect any tears, baby..."), (0xC167A, 'That was... foolish.'), (0xC16CA, 'I have not been programmed to fail.'), (0xC1683, 'Threat eliminated.')],
  'Lose': [(0x10BFD5, 'Fine. I\'ll add you to my "kill eventually" list...'), (0x10BFD3, 'Disappointing...')],
  'React': [(0x10BFD4, 'Tease...'), (0x10BFDB, "Come back when you're ready to go all the way..."), (0xC16D0, 'You humans. Pathetic.')],
  'Leave': [(0xC169A, 'Standing down.')]},
 'RobotTakahashi': {'Greet': [(0x1C20E, 'Nan-ni shimasho-ka?')]},
 # Strong and his milk (Arli, 2026-12-22: "check what kind of dialogue clips there are with Strong talking about Milk of Human Kindness and if they would fit somewhere? It might be funny"): 42 lines name it
 # (robotlines.py NPCMStrong, build\stronglines.txt); these fit a table. Left out: those to a companion or in a quest's scene, and the one about water
 'NPCMStrong': {
  'Greet': [(0x1339C9, 'Why come here? To find milk of human kindness?'), (0x1339F5, 'Humans get milk of human kindness here?')],
  'Talk': [(0xC03F9, 'Strong still wants milk.'), (0x13399B, 'What these do? Make milk of human kindness?'), (0x11F81C, 'Maybe these humans have milk of human kindness.'), (0x1339B6, 'Strong not care about stupid human stuff, just want milk of human kindness.'),
           (0x1214E1, 'Strong find milk. Drink milk. Make super mutants stronger than humans.'),
           (0x135B1B, 'Human, this not milk of human kindness. Only human beer.')],      # only while Drinking Buddy sits there (Voices.cpp, Beer)
  'Wait': [(0x187D05, 'No fun. Milk of human kindness is business.'), (0x11E31E, 'Maybe Strong should leave human. Find milk of human kindness alone.')],
  'Raise': [(0x11E319, 'Find milk of human kindness soon or Strong smash you.')],
  'Win': [(0x135B0D, 'Strong only want milk of human kindness.'), (0x11F7DD, 'Is this kindness? Like milk of human kindness. Show Strong more.'), (0xC0405, 'Was that kindness? Like milk of human kindness?')],
  'Lose': [(0x11E332, 'These humans not have milk of human kindness.'), (0x1339DE, 'Strong not find any milk of human kindness here.'), (0x1339FF, 'If milk of human kindness here, Strong not want it anymore.')],
  'Leave': [(0x186DC9, 'Strong find milk without human.'), (0x11E2D9, 'Strong must look for milk of human kindness alone now.')]}}
ROWS = {'sitting down': 'Greet', 'small talk, waiting': 'Wait', 'check or call': 'Call', 'raise, bluff, taunt': 'Raise', 'fold': 'Fold', 'wins the pot': 'Win', 'loses the pot': 'Lose',
        "reacts to another's win or loss": 'React', 'broke or leaving': 'Leave'}
NOT = {0x1284B1, 0xF73ED, 0x168A5F, 0x168B44, 0x173928, 0xE860F, 0x16CBED, 0x16EA2A, 0x1812F2, 0x16A722, 0x18E9E6, 0x1A6B0D, 0x10BBC5, 0x10BADC, 0x7051B, 0x10BB66, 0x106A2D, 0x16EB41}  # of the companions' best picks: fits only its scene
# 1120D3 ("You're a weakling!", a raise) is out of the settlers' list: too shouted (Arli, 2026-12-22)


def chosen():
    """[(moment, line of the game, voices as bits)], always in the same order"""
    has = collections.defaultdict(int); bit = {v: 1 << i for i, (v, f) in enumerate(VOICES)}
    for r in csv.DictReader(open(os.path.join(ROOT, 'docs', 'voice_lines.csv'), encoding='utf-8')): has[int(r['info id'], 16)] |= bit.get(r['voice type'], 0)
    out = [[m, int(x, 16), has[int(x, 16)] & 0x3FF] for m in MOMENTS for x in SETTLERS[m].split()]
    who = 0; md = open(os.path.join(ROOT, 'docs', 'voice_lines.md'), encoding='utf-8').read(); md = md[md.index('## Best picks: companions'):md.index('## Best picks: the player')]
    for l in md.split('\n'):
        m = re.match(r'### .*?\((\S+?)[;)]', l)
        if m: who = bit[m[1]] | (bit['RobotCurie'] if m[1] == 'NPCFCurie' else 0); continue
        c = [x.strip() for x in l.split('|')]
        if who and len(c) > 3 and c[1] in ROWS:
            for x in l[l.index('|', 2) + 1:].split('<br>'):
                f = re.search(r'`([0-9A-F]{8})_1`', x)
                if f and not re.search('[‡†]|head (for |back )?home|head home', x) and int(f[1], 16) not in NOT: out.append([ROWS[c[1]], int(f[1], 16), who])
    out.append(['Fold', 0x15778B, bit['NPCMNickValentine']])   # "Damn. I got nothing."
    out += [[m, i, bit[v]] for v, moments in ROBOTS.items() for m in MOMENTS for i, x in moments.get(m, [])]
    for m, i, v in out: assert v, '%s %X: no voice has it' % (m, i)
    return out


TEXT, PART = {}, {}     # what is said, and which part of the game's line that is (1 wherever there is one)
for r in csv.DictReader(open(os.path.join(ROOT, 'docs', 'voice_lines.csv'), encoding='utf-8')):
    i, n = int(r['info id'], 16), int(r['response number'])
    if n < PART.get(i, 99): TEXT[i], PART[i] = r['text'], n
for _moments in ROBOTS.values():
    for _m, _lines in _moments.items():
        for _i, _x in _lines: TEXT[_i], PART[_i] = _x, 1
LINES = chosen(); INFOS = list(dict.fromkeys(i for m, i, v in LINES)); assert len(INFOS) < 0x600


def faces():
    """{line of the game: its TRDA, the part's number and the look on the speaker's face}. Our lines bring this and the words themselves: the game finds a line shared through DNAM only
    while that line is in memory, and hardly any are. The sound stays the game's own file (Voices.cpp, Voice)."""
    from records import records, fields
    out, want = {}, set(INFOS)
    for t, i, fl, b in records(r'C:/Program Files (x86)/Steam/steamapps/common/Fallout 4/Data/Fallout4.esm', {b'QUST'}):
        if t == 'INFO' and i in want:
            for f in fields(b):
                k = f[0] if isinstance(f[0], str) else f[0].decode('latin1')
                if k == 'TRDA' and f[1][4] == PART[i]: out[i] = bytes(f[1])
    assert len(out) == len(want), 'no face for ' + ', '.join('%X' % i for i in want - set(out)); return out


if __name__ == '__main__':
    with open(sys.argv[1], 'w', encoding='utf-8') as f:
        f.write('// made by tools/esp/voices.py\ninline constexpr std::uint32_t kTopic = 0x%X;\ninline constexpr std::uint32_t kVoices[] = { %s };\ninline constexpr struct { std::uint16_t id; std::uint8_t moment, tenths; std::uint32_t voices, game; const char* text; } kLines[] = {\n' % (TOPIC, ', '.join('0x%X' % f for v, f in VOICES)))
        f.write('\n'.join('	{ 0x%X, %d, %d, 0x%X, 0x%X, "%s" },' % (FIRST + INFOS.index(i), MOMENTS.index(m), min(90, 8 + 4 * len(TEXT[i].split())), v, i, TEXT[i].replace('"', "'")) for m, i, v in LINES) + '\n};\n')
    n = {v: collections.Counter(m for m, i, b in LINES if b >> k & 1) for k, (v, f) in enumerate(VOICES)}
    print(len(INFOS), 'lines'); '-v' in sys.argv and [print('%-18s' % v, ' '.join('%s %d' % (m, c[m]) for m in MOMENTS)) for v, c in n.items()]
