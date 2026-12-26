#pragma once

// Experiments of 2026-12-20 (cameras, a larger table, robots on chairs, the tap for a check). All off: only a test run switches them on (TestMode.h). What Arli chooses moves into the mod, the rest goes.
namespace Try
{
	inline std::atomic<int>  table{ 0 };          // 0: the table of build 4; 1: wider, 2: wider still, 3: the vault's, 4: the casino's (tools\nif\make_table.py)
	inline std::atomic_bool  mixedRobots{ true };  // a robot of mixed parts gets the pose made for them (Arli, build 25: Ada's arm)
	inline std::atomic_bool  robotsSit{ false };  // Protectrons and Assaultrons on the chair instead of behind it
	inline std::atomic<int>  tap{ 0 };            // a check is tapped: 0 no, 1 fingers on the cards, 2 knuckles on the wood, 3 by turns

	inline std::atomic_bool  push{ false };       // a bet: the hand pushes the chips to the middle, instead of both hands coming up from the lap

	inline std::atomic_bool  hands{ false };      // the two cards are lifted, given up and turned over by hand (Peek, Fold, Show), and nobody acts before their hand is free

	inline std::atomic_bool  rest{ false };       // our own ways of sitting (tools\anim\rest.py) instead of the game's work animations, gestures out of them, slow changes between them, and looks that begin with the eyes
	inline std::atomic_bool  fadeIn{ false };     // a game begins in black: the others are put on their chairs, no walking over (Arli, 2026-12-20: "Both"); free settlers of the whole settlement may play
	inline std::atomic_bool  looks{ false };      // now and then a look round the table while waiting (Around, Aside; 11:24). Off: Arli chose the calm waiting without them (2026-12-20)
	inline std::atomic_bool  body{ false };       // she sits there as one of the people, with their poses, and is seen herself in the pictures from outside; without it her chair is empty (the game hides her body in the view through her eyes)

	inline std::atomic_bool  director{ false };   // cuts of the games we looked at: straight down when cards are turned over
	inline std::atomic_bool  ownCut{ false };     // what she does herself is shown from over the table for a moment: from behind her own back is in the way
	inline std::atomic_bool  turns{ false };      // the camera that stays goes round the table with the mouse or the right stick (as in Prominence Poker), round its middle
	inline std::atomic_bool  signs{ false };      // signs over the heads: who decides, what each did (Signs.h; Arli, 2026-12-20)
	inline std::atomic_bool  headsUp{ false };  // a card that lies face down has its head toward its owner: lifted, it is the right way up (TableTop::Apply; Arli, 2026-12-22)
	inline std::atomic_bool  blurred{ false };  // the others' cards have a blurred face, no card's, until they are shown (with decoys; Arli, 2026-12-22)
	inline std::atomic_bool  uses{ false };     // a robot's chair counts as sat in, not only as reserved (Guests::Reserves; Arli, 2026-12-22)
	inline std::atomic_bool  signsHidden{ false };  // the sign of somebody hidden behind Drinking Buddy keeps off his barrel (Strip.cpp, MoveSigns; lid3, 2026-12-22)
	inline std::atomic_bool  signsApart{ false };  // two signs that would lie on each other make room (Strip.cpp, Apart; cuts2, 2026-12-22)
	inline std::atomic_bool  decoys{ false };     // the others' cards show other faces (cards that can't come out in that hand) until they are turned over: nothing to see with the camera turned (Arli, 2026-12-20)
	inline std::array<std::atomic<float>, 2> apart{};  // how far to the right each of her own two cards goes while she lifts them
	inline std::atomic_bool  looksAt{ false };    // a button held: her own cards from close by, and one for the board from above (Arli, 2026-12-20, as in Red Dead Redemption: "Yes, that order")
	inline std::atomic_bool  slots{ false };      // what a key asks of the player's own body begins at once, also in the middle of a small movement or a change of sitting: it takes whichever of the game's two slots is free (People.cpp, kBoth)
	inline std::atomic<float> fades{ 0.4f };      // and for that body a slot counts as free this long after it was left (the game blends for 0.3 s)
	inline std::atomic_bool  hush{ false };       // no hellos and no chatter by themselves while she sits at the table (Hush.h). Arli, 2026-12-21: "Yes"
	inline std::atomic_bool  overlap{ false };    // somebody's two cards lie over each other, a little staggered (Arli, 2026-12-20: "overlap them and stagger them slightly"; docs\CARDS.md)
	inline std::atomic_int   knock{ 0 };          // the tap of a check: 0 none, 1 a clipboard, 2 the same lower, 3 a paperback (the second pair of eyes' candidates), 4 Arli's own recording (tools\sound\taps.py)
	inline std::atomic_int   sounds{ 0 };         // what is heard at the table (Sounds.h): 0 nothing, 1 the caps and the keys, 2 cards and the taps of a check too
	inline std::atomic<float> calm{ 0.0f };       // how much the settlers hold back with a lot to lose (poker\Player.h; Arli, 2026-12-21: "That sounds good" to half way)
	inline std::atomic_bool  leaves{ false };     // who is out for good gets up and leaves the table (Session, Event::kOut; Arli, 2026-12-21: "It's what they do in RDR1")
	inline std::atomic_bool  oldCash{ false };    // test runs only: a cash game with 1,500 chips as builds 23 to 26 made them, to see one of those go on after a load
	inline std::atomic_bool  backAtOnce{ false }; // who goes broke the first time buys back in before the next hand instead of sitting out 3 to 6 (Poker::Rules)
	inline std::atomic_bool  boardLight{ false };  // the board gives a light of its own while she looks at it (builds 7 to 21). Off since build 22 (Arli, 2026-12-21: "the table cards look fine now, but the cards in the hand do need the light assist"); her own cards held up keep theirs
	inline std::atomic_bool  robotsStay{ false };  // the game's own talking gestures, all made for standing, leave a robot on a chair alone (Guests.cpp, OwnGestures; Arli, 2026-12-22)
	inline std::atomic_bool  robotPush{ false };  // a robot on a chair pushes its bet out with the right hand (Arli, 2026-12-21: "something that looks like they are pushing it out"); off: the caps slide alone
	inline std::atomic_bool  shovers{ false };    // who goes all in in most hands is called with more (Poker::Decide; Arli, 2026-12-21: "make them call wider against someone who keeps shoving")
	inline std::atomic_bool  buyBack{ false };    // every settler may buy back in once (docs\buy_back.md; the same answer)
	inline std::atomic_bool  list{ false };       // H held: the ten hands, strongest first (Arli, 2026-12-21: "B", the thin one)
	inline std::atomic_bool  slim{ false };       // the strip without her cards, lower and narrower, unless the setting "HUD Card Display" is on (Arli, 2026-12-21)
	inline std::atomic_bool  guards{ false };     // who stands guard is asked last (Arli, 2026-12-21)
	inline std::atomic_bool  companionsFirst{ false };  // the player's companion is asked before anybody else, then companions who are here (Arli, 2026-12-25)
	inline std::atomic_bool  asLie{ false };      // her cards come up as they lie on the table, over each other (Arli, 2026-12-21); without it they part sideways on the way
	inline std::atomic_bool  bigHeaps{ false };   // more caps in a heap for the same amount, up to 110 in the pot (TableTop.cpp, Count; Arli, 2026-12-21)
	inline std::atomic_bool  settles{ false };    // what has stopped moving on the table is said to lie still (TableTop::Settle; Arli, 2026-12-21: doubled cards, a shimmering deck)
	inline std::atomic_bool  noStrip{ false };    // pictures without the strip
	inline std::atomic_bool  smooth{ false };     // the camera that is turned by hand stops at its limits instead of being pulled back there, and gets under way and to rest softly (Cuts.cpp; Arli, 2026-12-21: "jittery")
	inline std::atomic_bool  even{ false };       // that camera goes by evened out times, not the game's whole milliseconds (Cuts.cpp, Even; Arli, 2026-12-22: "very jittery" with the stick)
	inline std::atomic_bool  jumps{ false };      // her hand is at her cards as soon as the view is (People::Jump; Arli, 2026-12-22: "the actual hand of the player doesn't show up til a second later")
	inline std::atomic_bool  bodyWaits{ true };   // while she looks at her cards her body is drawn only when the hand is with them (Session.cpp, OwnLook)
	inline std::atomic<float> handThere{ 1.2f };   // or at the latest so long after it has begun (.32 until build 41; look7: at .20 and .26 fingers came through the cards on their way)
	inline std::atomic_bool  risesInView{ true };  // the view cuts into the middle of the lift (Session.cpp, OwnLook; Arli, 2026-12-25); off: the cards are up with the view, as in builds 30 to 41
	inline std::atomic<float> handLight{ 0.45f };   // how much her own cards shine by themselves while she looks at them (Session.cpp, OwnLook)
	inline std::atomic<bool>  handSits{ true };      // her lifted cards are where her body holds them (TableTop::HeldAt)
	inline std::atomic<float> besides{ 0.0f }, besidesUp{ 0.0f };  // radians that the game turned our camera by itself since we last set it (trace)
	inline std::atomic<float> cost{ 0.0f }, roomCost{ 0.0f };  // ms that our whole part of a picture took, and of that the look for walls (trace)
	inline std::atomic_bool  winners{ false };    // the camera goes in front of whoever wins with cards shown, or a lot, and a message says with what (Cuts::Winner; Arli, 2026-12-22)
	inline std::atomic_bool  mutants{ false };    // Strong has movements of his own (Mutants.h; Arli, 2026-12-22)
	inline std::atomic_bool  mutantLooks{ true };  // and looks at people as they do, only slower, less often and with the neck and the head alone (People.cpp, Looks; Arli, 2026-12-25: "he gives them a hard stare down")
	inline std::atomic_bool  staresNow{ false };  // for tests (glance <who> <whom> 2): he may stare again at once
	inline constexpr bool mutantStares{ true };  // Strong now and then turns to somebody with his whole chest (StrongStareL, R), his hands where they lie; off: neck and head only
	inline std::atomic_bool  glow{ false };       // a soft light on whoever has to decide (Glow.h; Arli, 2026-12-22)
	inline std::atomic_bool  seesNear{ true };    // nothing near that camera is left out where the game has worked out beforehand what can be seen (Engine::SeesNear; Arli, 2026-12-25: no cards in the hand in Vault 88)
	inline std::atomic_bool  lookOff{ false };    // the game's own look control is off while the view is our camera's (Engine::Looking)
	inline std::atomic_bool  trace{ false };      // writes where that camera is, every frame (build\\smooth.py)

	struct Base  // a camera that stays while she plays; from her place: to the right, ahead (the middle of the table is at Places::SeatRadius()), up
	{
		bool         on{ false };
		RE::NiPoint3 from, at;
		float        fov{ 0.0f };  // 0: as it is
	};
	inline std::atomic<bool>  talks{ false };   // the view is the game's own while somebody talks to her: it shows the answers only as long as it looks at the speaker (talk2, 2026-12-21: under our camera none came, and no way out)
	inline std::atomic<bool>  notices{ false }; // a quest's lines ("... is under attack") are shown while she plays; before, they came when she got up (notice1, 2026-12-21)
	inline std::atomic<bool>  room{ false };    // the camera that stays comes nearer when a wall or a roof is in the way (the second pair of eyes, 2026-12-21: a table in a shack)
	inline std::atomic<float> widens{ 0.6f };   // and sees wider: 1 = the table stays as big in the picture as it was, 0 = as wide as before
	inline std::atomic<bool>  doorSounds{ false };  // the saloon doors are heard (Doors.cpp; Arli, 2026-12-25)
	inline std::atomic<bool>  doorTrace{ false };   // the leaves' angles, every frame, in the log
	inline std::atomic<float> doorAhead{ 0.17f };   // a creak is asked for so many seconds before the leaf is in the middle: Arli heard it 0.08 before, and the game takes 0.09 (0.07 to 0.12) until a sound is heard (doors9, 2026-12-25)
	inline std::atomic<float> doorGauge{ 0.03f };   // so long a push is watched before it is heard: how fast it is
	inline Base base;  // only touched in the game's own thread

	// Build 5 (Arli, 2026-12-20: "Yes, make build 5 with the camera behind my seat"): in a game without a test, what the animation day's tests had on.
	// The table stays the one of build 4 (its size is still Arli's to choose; the seats are as far from its edge as on the wider one); the look-arounds while waiting stay off (Arli chose the calm waiting)
	inline void Build5()
	{
		robotsSit = true;
		body = true;
		tap = 3;
		push = true;
		hands = true;
		rest = true;
		fadeIn = true;
		turns = true;   // Arli, 2026-12-20 ("Yes, that order")
		decoys = true;
		signs = true;
		looksAt = true;  // build 7
		slots = true;    // build 18
		room = true;
		talks = true;
		notices = true;
		hush = true;    // build 9
		overlap = true;
		sounds = 2;  // Arli, 2026-12-21, after both films: "Sound 2 is good, but the knock doesn't sound right. Sounds a bit like a board hitting the floor." It was one: PHYWoodBoardL. The knock waits for another sound
		knock = 4;      // build 19: Arli's own recording
		calm = 0.6f;
		buyBack = true;
		leaves = true;
		backAtOnce = true;
		shovers = true;
		robotPush = true;
		robotsStay = true;
		list = true;
		slim = true;
		guards = true;
		companionsFirst = true;  // build 48
		settles = true;
		bigHeaps = true;
		smooth = true;   // build 26
		even = true;     // build 30
		jumps = true;
		lookOff = true;  // build 31
		glow = true;     // build 32
		winners = true;
		mutants = true;
		signsApart = true;  // build 34
		signsHidden = true;  // build 35
		blurred = true;      // build 37
		headsUp = true;      // build 36
		doorSounds = true;   // build 39
		uses = true;
		asLie = true;   // Arli, 2026-12-21: "I'd like the cards when lifted to just be lifted as they are on the table, overlapped."
		apart[0] = -2.6f;  // no finger covers a corner of a card (look3)
		apart[1] = -1.0f;
		// behind and above her seat, a little to the right: from straight behind (38 -98 188 to 0 84 62, build 5) her own head covered the first cards of the board (view1, 2026-12-20). Since build 28 at 84 percent of
		// that distance and looking a little lower, so that her own cards and caps stay clear of the strip (Arli, 2026-12-22: "moving in the camera a bit closer to the table in general"; cam28, cam29; at 80 percent a robot's head in a far seat touched the upper edge, whole8). Until then 70.6 -87.1 188 to -2.8 83.7 62
		base = { true, { 58.9f, -68.0f, 167.3f }, { -2.8f, 75.5f, 61.5f }, 0.0f };
	}
}
