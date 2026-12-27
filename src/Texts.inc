// Every text of the mod that isn't in the ESP: T(key, "English"). tools\texts\make_en.py makes the translators' file from this (Interface\Translations\WastelandPoker_en.txt): "// #" begins a part of it, a
// remark behind a line goes there too. Whole sentences only: other languages have another order. A key keeps its meaning for ever, translations made for an older version must still fit: new text, new key.

// # HOW YOUR LANGUAGE WRITES A LARGE NUMBER
T(Number1500, "1,500")  // one thousand five hundred, only the sign after the 1 matters: 1.500, 1 500 or 1500

// # THE PANEL: what the buttons do
T(Play, "Play")
T(BuyIn, "Buy-in")  // choosing how much, before the game
T(GetUp, "Get up")
T(CallItOff, "Call it off")  // before the game, while the others are still on their way
T(Stay, "Stay")
T(Leave, "Leave")
T(Check, "Check")
T(Call, "Call {amount}")
T(CallAllIn, "Call all in")
T(Bet, "Bet {amount}")
T(RaiseTo, "Raise to {amount}")
T(AllIn, "All in {amount}")
T(Amount, "Amount")  // up and down change how much is bet
T(Fold, "Fold")
T(AddCaps, "Add caps up to {amount}")
T(DontAddCaps, "Don't add caps")
T(BuyBackIn, "Buy back in")
T(PlayAgain, "Play again")

// # THE SMALL TAB OVER THE PANEL: what can be looked at while a button is held
T(LookCards, "Cards")
T(LookBoard, "Board")  // the cards in the middle of the table
T(LookHands, "Hands")  // the list of hands

// # THE PANEL: the three facts in the middle. There isn't much room, keep them short
T(FactCashGame, "CASH GAME")
T(FactBlinds, "BLINDS {small} AND {big}")
T(FactYourCaps, "YOUR CAPS {amount}")
T(FactOnTheTable, "ON THE TABLE {amount}")
T(FactSeated, "{here} OF {all} SEATED")
T(FactPot, "POT {amount}")
T(FactToCall, "TO CALL {amount}")
T(FactYourStack, "YOUR STACK {amount}")  // in a cash game
T(FactYourChips, "YOUR CHIPS {amount}")  // when it isn't one
T(FactBetStays, "BET {amount} STAYS")  // what is lost by leaving now
T(FactNextHand, "+{amount} NEXT HAND")  // caps that are added

// # THE PANEL: questions and news before, between and after the games
T(AskBuyIn, "Buy in for {amount} caps?")
T(AskLeave, "Leave the table with {amount} caps?")
T(AskLeaveNothing, "Leave the table? You get nothing back.")
T(AskBuyBack, "You're out. Buy back in for {amount} caps?")
T(Waiting, "Waiting for the others")
T(WaitingForSomeone, "Waiting for someone to sit down")
T(NobodyAround, "Nobody is around to play.")
T(NobodyCame, "Nobody came.")
T(NotEnoughCaps, "You don't have enough caps.")
T(LowOnCaps, "The settlers are low on caps. Only {amount} for today.")
T(BuyBackNext, "You buy back in with the next hand.")
T(CantBuyBack, "You're out, and you can't afford to buy back in.")
T(OutOfGame, "You're out of the game.")
T(OutSecond, "You are out, second place")
T(OutThird, "You are out, third place")
T(OutFourth, "You are out, fourth place")
T(OutFifth, "You are out, fifth place")
T(OutSixth, "You are out, sixth place")
T(WinTable, "You win the table: {amount} caps")

// # MESSAGES IN THE CORNER OF THE SCREEN
T(NoteNoRoom, "There isn't enough room behind this chair to sit down.")
T(NoteLeft, "You leave the poker table with {amount} caps.")
T(NoteBrokeUp, "The poker game broke up.")
T(NoteBrokeUpBack, "The poker game broke up. You get {amount} caps back.")  // in a cash game
T(NoteBrokeUpChips, "The poker game broke up. You get {amount} caps for your chips.")  // when it isn't one

// # THE PANEL: what happens at the table
T(HandBegins, "Hand {number}. Blinds {small} and {big}")
T(YouFold, "You fold")
T(TheyFold, "{name} folds")
T(YouCheck, "You check")
T(TheyCheck, "{name} checks")
T(YouCall, "You call")
T(TheyCall, "{name} calls")
T(YouCallAllIn, "You call, all in")
T(TheyCallAllIn, "{name} calls, all in")
T(YouBet, "You bet {amount}")
T(TheyBet, "{name} bets {amount}")
T(YouRaise, "You raise to {amount}")
T(TheyRaise, "{name} raises to {amount}")
T(YouAllIn, "You are all in with {amount}")
T(TheyAllIn, "{name} is all in with {amount}")
T(YouShow, "You show")
T(TheyShow, "{name} shows")
T(YouHave, "You have {hand}")  // {hand}: from the part HANDS IN A SENTENCE
T(TheyHave, "{name} has {hand}")
T(YouWin, "You win {amount}")
T(TheyWin, "{name} wins {amount}")
T(YouWinWith, "You win {amount} with {hand}")
T(TheyWinWith, "{name} wins {amount} with {hand}")
T(YouOut, "You are out")
T(TheyOut, "{name} is out")
T(TheyBroke, "{name} is broke")
T(TheyBuyBack, "{name} buys back in")
T(YouBuyBack, "You buy back in")
T(TheySitDown, "{name} sits down to play")
T(YouAdd, "You add {amount} caps")
T(TheyAdd, "{name} adds {amount} caps")
T(TheyLeave, "{name} leaves the table")
T(Somebody, "Somebody")  // instead of a name, if there is none

// # THE LARGE MESSAGE ABOUT WHO HAS WON
T(BigYouWin, "You win {amount}")
T(BigTheyWin, "{name} wins {amount}")
T(BigYouShare, "You and {name} win {amount} each")
T(BigTheyShare, "{name} and {other} win {amount} each")
T(BigTwoShare, "Two players win {amount} each")
T(BigThreeShare, "Three players win {amount} each")
T(BigFourShare, "Four players win {amount} each")
T(BigFiveShare, "Five players win {amount} each")
T(BigSixShare, "Six players win {amount} each")

// # THE SIGNS OVER THE HEADS: keep them short
T(SignSmallBlind, "SMALL BLIND")
T(SignBigBlind, "BIG BLIND")
T(SignThinking, "THINKING")
T(SignFolded, "FOLDED")
T(SignCheck, "CHECK")
T(SignCall, "CALL")
T(SignCallsAllIn, "CALLS ALL IN")
T(SignBet, "BET")
T(SignRaiseTo, "RAISE TO")
T(SignAllIn, "ALL IN")
T(SignShows, "SHOWS")
T(SignMucks, "MUCKS")  // throws his cards away without showing them
T(SignWins, "WINS")
T(SignOut, "OUT")
T(SignBroke, "BROKE")
T(SignSitsOut, "SITS OUT")
T(SignBuysIn, "BUYS IN")

// # THE CARDS. One of them, and several. If your language needs another form in some of the lines below, write those like this: "Pair: {cards}"
T(CardTwo, "two")
T(CardThree, "three")
T(CardFour, "four")
T(CardFive, "five")
T(CardSix, "six")
T(CardSeven, "seven")
T(CardEight, "eight")
T(CardNine, "nine")
T(CardTen, "ten")
T(CardJack, "jack")
T(CardQueen, "queen")
T(CardKing, "king")
T(CardAce, "ace")
T(CardsTwo, "twos")
T(CardsThree, "threes")
T(CardsFour, "fours")
T(CardsFive, "fives")
T(CardsSix, "sixes")
T(CardsSeven, "sevens")
T(CardsEight, "eights")
T(CardsNine, "nines")
T(CardsTen, "tens")
T(CardsJack, "jacks")
T(CardsQueen, "queens")
T(CardsKing, "kings")
T(CardsAce, "aces")

// # HANDS IN THE LIST (hold H), the weakest first. Very little room beside the cards
T(ListHighCard, "High card")
T(ListPair, "Pair")
T(ListTwoPair, "Two pair")
T(ListTrips, "Three of a kind")
T(ListStraight, "Straight")
T(ListFlush, "Flush")
T(ListFullHouse, "Full house")
T(ListQuads, "Four of a kind")
T(ListStraightFlush, "Straight flush")
T(ListRoyalFlush, "Royal flush")
T(ListTitle, "STRONGEST FIRST")

// # YOUR HAND, over the panel. In this part and the next three {card} is one card (king), {cards} several (kings); {other} and {others} the second rank of two pair and full house. All of them may be used
T(HandHighCard, "High card, {card}")
T(HandPair, "Pair of {cards}")
T(HandTwoPair, "Two pair, {cards} and {others}")
T(HandTrips, "Three {cards}")
T(HandStraight, "Straight to the {card}")
T(HandFlush, "Flush, {card} high")
T(HandFullHouse, "Full house, {cards} over {others}")
T(HandQuads, "Four {cards}")
T(HandStraightFlush, "Straight flush to the {card}")
T(HandRoyalFlush, "Royal flush")

// # HANDS IN A SENTENCE: what stands for {hand} above, as in "You win 340 with a pair of aces"
T(SaysHighCard, "high card, {card}")
T(SaysPair, "a pair of {cards}")
T(SaysTwoPair, "two pair, {cards} and {others}")
T(SaysTrips, "three {cards}")
T(SaysStraight, "a straight to the {card}")
T(SaysFlush, "a flush, {card} high")
T(SaysFullHouse, "a full house, {cards} over {others}")
T(SaysQuads, "four {cards}")
T(SaysStraightFlush, "a straight flush to the {card}")
T(SaysRoyalFlush, "a royal flush")

// # HANDS UNDER THE LARGE MESSAGE about who has won
T(WinHighCard, "{Card} High")
T(WinPair, "Pair of {Cards}")
T(WinTwoPair, "Two Pair with {Cards} and {Others}")
T(WinTrips, "Three of a Kind with {Cards}")
T(WinStraight, "Straight to the {Card}")
T(WinFlush, "Flush, {Card} High")
T(WinFullHouse, "Full House with {Cards} over {Others}")
T(WinQuads, "Four of a Kind with {Cards}")
T(WinStraightFlush, "Straight Flush to the {Card}")
T(WinRoyalFlush, "Royal Flush")

// # HANDS ON THE SIGNS over the heads: short
T(SignHighCard, "HIGH CARD")
T(SignPair, "PAIR OF {CARDS}")
T(SignTwoPair, "TWO PAIR")
T(SignTrips, "THREE {CARDS}")
T(SignStraight, "STRAIGHT TO THE {CARD}")
T(SignFlush, "FLUSH")
T(SignFullHouse, "FULL HOUSE")
T(SignQuads, "FOUR {CARDS}")
T(SignStraightFlush, "STRAIGHT FLUSH TO THE {CARD}")
T(SignRoyalFlush, "ROYAL FLUSH")

// # KEYS, as they stand in the panel. Letters, digits and F1 to F12 need no translation
T(KeyRightMouse, "Right Mouse")
T(KeyMouse, "Mouse {number}")
T(KeyBackspace, "Backspace")
T(KeyTab, "Tab")
T(KeyEnter, "Enter")
T(KeyShift, "Shift")
T(KeyRightShift, "Right Shift")
T(KeyCtrl, "Ctrl")
T(KeyRightCtrl, "Right Ctrl")
T(KeyAlt, "Alt")
T(KeyRightAlt, "Right Alt")
T(KeyCapsLock, "Caps Lock")
T(KeySpace, "Space")
T(KeyPageUp, "Page Up")
T(KeyPageDown, "Page Down")
T(KeyEnd, "End")
T(KeyHome, "Home")
T(KeyLeft, "Left")
T(KeyUp, "Up")
T(KeyRight, "Right")
T(KeyDown, "Down")
T(KeyInsert, "Insert")
T(KeyDelete, "Delete")
T(KeyNumpad, "Num {key}")  // a key of the number pad
T(KeyOther, "Key {number}")  // one without a name
