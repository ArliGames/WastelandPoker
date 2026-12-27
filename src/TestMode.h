#pragma once

// Test runs without a player (2026-12-19, Arli: "You can start and close the game all you want"). Only when the file
// Data\F4SE\Plugins\WastelandPoker.test is there: its lines are carried out one after the other and written in the log.
// tools\game\run_test.py puts it there, starts the game, waits for the end and takes it away again. Players never have it.
//
//   dir <folder\>         where the pictures go
//   ready <s>             wait until the main menu is there and the game has all its records (a command before that hangs the game)
//   menu <name> <s>       wait until that menu is open
//   ingame <s>            wait until she stands in a loaded area with no loading screen
//   wait <s>              wait
//   con <command>         a console command
//   shot <name>           a picture of the game's window (only while the game is in front)
//   smooth <0|1>, trace <0|1> [ms] [ms] (every picture made longer by so much, between the two), lookoff <0|1>, glow <0|1> or glow <n> <value>, winner <place> [right back up], handthere <s>, whose   build 26: the camera turned by hand (Cuts.cpp) and its log, when her hand is drawn with her cards, who has which chair
//   film <name> <s> [n] [1]  n half-size pictures a second (tools\game\film.py makes a film of them); with a 1 at the end they are full-size
//   filmbeside <...>      the same while the next steps go on
//   state                 where she is, the time, what is open
//   table <x> <y> [turn]  our table on the ground, so far to the right and ahead of her, turned by so many degrees
//   table flat [turn]     our table on the flattest open spot 300 to 1500 units from her
//   solid                 rays straight down onto the table: where it is solid, and how high
//   bones -1 <names>     the player's own bones, to two decimals
//   nodes <who>           every node of a body: its parent, where it is on it and in the body (robots of mixed parts: build\bot26.py)
//   ours x<hex> <ahead>   one of the game's own forms placed before her (a wall to hang a door in); ours <hex>: one of our records
//   swing <s>             the angles of the doors' leaves, ten times a second, and where she is (build\swing.py, swing3.py)
//   people <n> [form|m|f|gm|gf] n settlers (or another base form; only men; only women; only ghouls of one sex) in a ring round the table
//   call [now] [reset]    they are called to the table (the quest's slots)
//   why                   whether the game thinks they may take the order, and why not
//   snap                  they are put in place at once instead
//   seated <n> <s>        wait until n of them sit at the table; how it stands is logged every few seconds
//   who                   who is where
//   view <x> <y> <z> <tx> <ty> <tz>   the camera from one point to another, both counted from the table's middle on the floor
//   idle <who> <form>     one of them (0 is the first, -1 all) plays an idle of the game's (form number) or ours (wp:form)
//   pose <who> <n> [1]    one of them plays candidate n of tools\esp\candidates.py, the man's or the woman's, again and again (1: once)
//   commands <s>          every command given to a super mutant's body and when his fingers are in the wood, beside the next steps
//   event <who> <name>    an event for a person's animations (-1 all): idleStop ends a pose
//   face <who> [far]      the camera in front of one of them, from over the table
//   look <who> <whom>     one looks at another (-1: no more)
//   peek <s> [<side> <ahead> <up>]  wait until somebody lifts his cards, and look at his hands; with numbers (not 0): from there, counted from his place, at the cards' faces (1 2 78: his own eyes, lower)
//   play [speed] [chips]  a game begins with everybody who sits at the table
//   hand <n> <s>          wait until hand n has begun
//   over <s>              wait until the game has ended
//   shove <who> <x> <y>   a seated person aside
//   sit                   the player uses the table
//   key <number> [s]      a key of the keyboard by Windows' number (E 69, R 82, T 84, W 87, Tab 9), through the game's own input
//   bind <event> <n>      in this run's memory only: the game's action (Activate, Forward, Back, StrafeLeft, StrafeRight) lies on the key with Windows' number n, and what was there lies on its old one
//   press <what>          a button of the strip: accept, raise, fold, leave, up, down, left, right
//   phase <n> <s>         wait until the player is that far (Play.h: 0 away, 1 chooses, 2 waits, 3 plays, 4 result)
//   myturn <s>            wait until it is the player's turn
//   remember, again       before and after a load: finds the table and the people again; without "remember" (the game was started anew) those of the loaded game
//   texts <file>          the texts of that translators' file instead of the ones of the game's language; the log says from here on which words had to be made smaller
//   savesto <folder>      this game writes and reads its saves in that folder only ("testsaves" must be in its name): for the saves the game names itself
//   leave <desktop|menu>  the game's own "save and quit"; refused unless the saves go to such a folder
//   ends <s>              the game closes by itself within that time: the test is done
//   loadexit <folder>     loads the newest exit save there
//   tables                the other of two tables is the test's own from here on (table, people, sit, who...)
//   use <form> <x> <y>    something is placed so far to the right and ahead of the player, and she uses it (a bell, a power armor)
//   place <form> <x> <y>  the same without using it; %u in a "con" is it, %o the last of "ours", %0 to %9 are the test's people
//   nearby <units>        the test's people are those now who are that near, whoever they are
//   scenes                who of the test's people is in a scene, whose settlement each belongs to
//   memory                how much the game uses
//   state drawn           every card of the table that is not switched off: where it is, what the camera takes in
//   seesnear <0|1>        1: nothing near our camera is left out where there is previs (Vault 88)
//   handlight <0 to 1>    how much her cards shine while she looks at them (.45); cardflag <bit> <0|1>: a bit in the flags of all cards
//   deck <n>              the cards on the tables, a number out of tools\cards\decks.py
//   foldto <hand> <s>     somebody checks or folds for the player until that hand
//   bare                  anywhere in the file: the plugin does nothing but the steps, as if the mod had been taken out; with [without esp] in the first line
//   window <w> <h>        anywhere in the file: the game's window has that size, for this run only (the settings' files aren't changed)
//   con ... %0            in a console command: that one of the test's people
//   finish <s> <call|shove|river>  somebody plays for the player until it is over for her; river: until five cards lie there and it is her turn
//   sounds <0|1|2>        what is heard: nothing, the caps and the keys, cards and taps too (Try::sounds)
//   down <n>, up <n>      a real key (Windows' number) or button of the mouse (1 left, 2 right) held over the next steps
//   armed                 writes whether she has a weapon out or aims, and whether VATS or the Pip-Boy is open
//   won <share> [days]    as if she had won that much of a full win, so long ago (the daily limit)
//   blinds <big>          fails unless the big blind is that high
//   mustpay <s>           until it is her turn and staying in costs something; what is free is checked for her
//   folded                fails unless she is out of this hand
//   holds <chips> [1]     the player has that many, the others share the rest; with 1 against a single one, the others are out
//   hear <SNDR id> <dB quieter> [pitch], hear <menu sound>   any sound of the game, from the middle of the table
//   rich [1]              the player gets nearly all the chips; with 1 nobody may buy back in any more
//   broke <n>             n of the others sit out; the first buys back in with the next hand, the second one hand later...
//   handon <0|1>          the setting "HUD Card Display"; press hands: the list of possible hands, until pressed again
//   size <0|1|2>          the next table: as in build 4, wider, wider still (Try.h)
//   robotsit <0|1>        robots sit on the chairs
//   body <0|1>            the player is seen in the pictures from outside
//   third                 the player has the game's view from outside, as if by their own key
//   outside               her body's view, before the first camera of ours (with body 1)
//   me                    which view is on and whether her body is hidden
//   director <0|1>        cuts straight down when cards are turned over (while base is on)
//   looksat <0|1>         the buttons to hold for a look at her own cards and at the board (press cards, press board: held until pressed again; cards+: held whether it was or not)
//   leaves <0|1>          who is out for good gets up and leaves the table (Try::leaves)
//   oldcash <0|1>         cash games begun after it are as builds 23 to 26 made them, 1,500 chips for the buy-in (Try::oldCash)
//   backatonce <0|1>      who goes broke the first time buys back in before the next hand (Try::backAtOnce; for games begun after it)
//   bigheaps <0|1>        more caps in a heap for the same amount (Try::bigHeaps; counts from the next change of a heap)
//   shovers <0|1>         who goes all in in most hands is called with more (Try::shovers)
//   settles <0|1>         what has stopped moving on the table is said to lie still (TableTop::Settle)
//   nostrip <0|1>         pictures without the strip
//   fan <left> <right>    how far to the right her own two cards go while she lifts them
//   cardlight <x>         her two cards give a light of their own, 0 none
//   boardlight <0|1>      the board gives a light of its own while she looks at it (Try::boardLight; off since build 22; her own cards keep theirs)
//   mytap <1|2> [n]       the player taps, then pose n
//   myevent <name>        an event for the player's animations
//   caps <0|1>            1 bottle caps (as it comes), 0 chips, as the terminal sets it; before sitting down
//   mypose <n>            a pose of the people's (Poses.inc from 0) for the player
//   taps <0|1|2|3>        a check is tapped: no, fingers on the cards, knuckles on the wood, by turns
//   owncut <0|1>          what the player does is shown from over the table for a moment
//   giveup                the player folds, also where checking would be free
//   showcards <place|-1>  somebody's two cards (-1 the player's) are turned over as at the end of a hand, only to look at
//   hush <0|1>            no hellos and no chatter by themselves while she sits at the table (Hush.h)
//   turns <0|1>           the camera that stays can be turned
//   mouse <x> <y> <s>     the mouse moves so far to the right and down within so many seconds
//   controller            (at the beginning) this run has a controller of its own, in place of what is plugged in; grip <x> <y> <s> [left trigger] [right trigger] [buttons]: its right stick, triggers (0 to 1), buttons
//   even <0|1>, jumps <0|1>   build 30: the camera's evened out time; her hand at her cards with the view; rises <0|1> build 42: the view cuts into the lift
//   stick <x> <y> <s>     the same with the right stick, held over so far (-1 to 1)
//   hands <0|1>           cards are lifted, folded and shown by hand
//   bones <who> <name...> where bones are, counted from the person's place: right, ahead, up
//   push <0|1>            a bet is pushed ahead with the hand
//   way <place|-1> <pose> a way of sitting, now (the numbers of tools\esp\poses.py; our own: 101 Guard, 102 Folded, 103 Chips, 104 Back, 105 Cheek, 106 Chin, 107 Down)
//   sizes                 only reads: how tall everybody at the table is, how far their fingertips are over the wood
//   faceplace <place>     like face, but counted like way, small and gesture (face counts the test's people: tap5 filmed the wrong ones); -1 the player, also for face and handsplace
//   handsplace <place>    the same, on the hands and what lies before them
//   rest <0|1>            Try::rest: our own ways of sitting and gentle looks (animation day, 2026-12-20)
//   build5                Try::Build5(): the switches and the camera of build 5, as a game without a test has them
//   looks <0|1>           Try::looks: now and then a look round the table while waiting (off: the calm waiting Arli chose)
//   small <place|-1> <n>  a movement of hands or body, now: 120 Drum, 121 Shift, 122 Neck, 123 Jaw, 124 Talk, 125 Palm, 126 Glad
//   glance <who|-1> <whom> <0|1>  looks at somebody: 0 a glance, 1 turns to them
//   hears <s>             writes for s seconds, beside the next steps, every line anybody near says, the game's own too: what kind (its topic's four letters), whose, from how far, at the table or not (HEARD lines)
//   gaze <s>              writes for s seconds, ten times a second, where every head points (GAZE lines; tools build\gaze.py, build\speed.py), beside the next steps
//   heads, necks, copies  only read: the switches of the heads, the look-at parts in memory (Engine.cpp, EachLook)
//   setbool <name> <0|1>  a switch of everybody's behaviour graph
//   onturn <what>         press, but only when it is her turn and no cut is on
//   gesture <place> <1|2>  the tap now (-1 all)
//   bet <place> <amount>  he pushes that much ahead now, the rules know nothing of it
//   lay <pile> <place> <amount>  that much lies there at once: pile 0 his own, 1 his bet, 2 the pot (place 0); the rules know nothing of it
//   reach <s> [place]
//                        writes for s seconds where the fingertips of whoever bets are and where his caps are (REACH lines; build\reach.py), beside the next steps
//   slots <0|1> [s]       Try::slots (what a key asks of her body begins at once, in the free slot), Try::fades (a slot is free so long after it was left)
//   seatview <x> <y> <z> <tx> <ty> <tz> [fov]   like view, counted from the player's place: right, ahead, up
//   base <the same>       this camera stays while she plays; base off
//   viewback              back to the player's own view after view
//   evening <s>           waits until settlers are called for a game of their own
//   session <s> <0|1>     waits until a game is on, or none
//   cut <s>               waits until the camera looks at somebody
//   say <who> <topic> <line or 0> <0|1>  any line of the game's, and what the game makes of it in the log
//   voices                everybody says a line of every kind
//   voices <who> <moment> one of the people says a line of ours for that moment (the numbers of Voices::Moment)
//   robotsstay <0|1>      Try::robotsStay: a robot on a chair makes no gestures of the game's own when it speaks
//   speed <x>             how fast the game at the table goes
//   house <number of the game's own, hex, or wp:<ours>> [turn] [right] [ahead] [up]   a house or a wall round the table, or anything
//   room <0|1> [widens]    Try::room, Try::widens
//   talks <0|1>            Try::talks: the view in a conversation is the game's own
//   notices <0|1>          Try::notices: quest lines while the strip is there
//   menus                  which of the game's menus are open, and the camera's state
//   hudmodes               which part of the game's display is shown in which mode (tools: build/hudparts.py reads the log)
//   fight <who> <whom>     two of the test's people fight each other
//   pcon <who> <command>   the console's command on one of them
//   movetable <right> <ahead> [turn]   as in the workshop
//   near <who> <units> <degrees>   this person of the test stands so far from the table's middle, on that side, looking at it
//   friend <who>          somebody counts as a former companion
//   travels <who> [0]     somebody is the player's companion now and follows her, as far as the game's quest for that goes (Followers, alias 0); 0: not any more
//   doors <0|1> [trace] [ahead] [gauge]   the saloon doors are heard (Doors.cpp); trace 1: their angles in the log, every frame; the two times in seconds
//   blurred <0|1>         Try::blurred (the others' cards have a blurred face, or a decoy's as up to build 36)
//   uses <0|1>            Try::uses (a robot's chair is sat in, or only reserved)
//   away <who>            somebody is gone from one moment to the next
//   kill <who>            somebody dies
//   pad <0|1>             the strip shows a controller's buttons although there is none
//   screen <name> <0|1>   a menu of the game is closed or opened
//   cutto <who>           the camera cuts to this person of the test
//   built                 the table the player built by hand becomes the test's table
//   talk <who>            the player speaks to somebody, goes up to him first when she isn't at the table
//   scrap                 the table goes
//   stake <n> [caps]      checks what the player has in the game and how many caps she has
//   cash <0|1>            the setting Cash Game, for the next game (before sitting down); fast <0|1>: the blinds Fast
//   players <n> <s>       waits until so many play in the game (a cash game: who sat down in an empty chair counts once he is in)
//   quit                  leave the game without saving
// A wait that takes longer than its time ends the run: it says FAILED and leaves the game.
namespace TestMode
{
	void Start();      // at the plugin's start
	void DataReady();  // F4SE says the game has its records
	bool Bare();       // the step "bare" is there: the plugin does nothing but the test's steps
	bool Running();    // a test runs (its file was there at the start): it sets the switches of Try.h itself
}
