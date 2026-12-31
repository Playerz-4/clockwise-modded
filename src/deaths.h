/* What everybody says when somebody goes down: each has a way of saying it, and everyone leaves something else behind, so every pair has lines
 * of its own (@: the name, #: what is missing now). The closest ones have words for each other. Included by core.h. */
typedef struct { const wchar_t *name, *left, *say[2]; } Loss;
static const Loss LOSS[WHO_CUSTOM0] = {
    { L"clockwise", L"the ticking", { L"n,o,, @! w,ho has #", L"@?! w,ake up,, i s,till need #" } }, /* clockwise */
    { L"mia", L"the countdown", { L"@!! no no no, not #", L"hey!! @!! who took #" } }, /* ccw */
    { L"mina", L"the quiet tea", { L"...@? please. we still need #.", L"no... @. it's so silent without #" } }, /* mina */
    { L"yottsu", L"the wiggly tail", { L"@!! wake up!! who has # now?! ;-;", L"NO!! i liked @!! and #!! ;-;" } }, /* yottsu */
    { L"brandon", L"the big head", { L"...hey. @. get up. you forgot #", L"no way. not @. what about #..." } }, /* brandon */
    { L"gabrielle", L"the ribbon", { L"@!! this is NOT cute!! get back here with #!!", L"hmph. @, you can't just leave # to ME!!" } }, /* gabrielle */
    { L"cici", L"the yams", { L"@??? nonono ;-; i was gonna ask about #!!", L"WAKE UP @!! i'll give you a yam!! and # back!!" } }, /* cici */
    { L"elia", L"the sweet talk", { L"oh, @~ ...who will look after # now~", L"...@, sweetie. that isn't funny~" } }, /* elia */
    { L"no name", L"the missing name", { L"@? huh? are you sleeping? what about #?", L"who was... oh no. @." } }, /* noname */
    { L"trey", L"the mangos", { L"BRO. @ NO. WHO GETS #", L"@ bro wake up i need # on github" } }, /* trey */
    { L"circuit", L"the chess board", { L"@... that was not a legal move. put # back", L"bro @ just resigned. gg to #" } }, /* circuit */
    { L"pierre", L"the good sandwiches", { L"oh no... @... goodbye to #...", L"@... i will put a sandwich next to #" } }, /* pierre */
    { L"rock", L"RockOS", { L"No! @! I never got to back up #!", L"@ has crashed! Even Sayori would cry about #!" } }, /* rock */
    { L"kai", L"the wings", { L"No, @! I could've caught you!", L"@... I'll carry # up there for you." } }, /* kai */
    { L"playerz", L"the cat", { L"@. Wake up. Please", L"No more #. @ is gone" } }, /* playerz */
    { L"dew", L"the late nights", { L"@?! what the hell. what about #", L"no. no way. @. not over #" } }, /* dew */
    { L"maxi", L"the remixes", { L"Nej! @! Vem tar hand om #?!", L"Oj nej, @... I will make a sad 音MAD about #." } }, /* maxi */
    { L"aaden", L"jumpline updates", { L"yo @?? bro who does # now", L"guys @ is dead. idk what to do about # yo" } }, /* aaden */
    { L"singus", L"the big ears", { L"wait. @? ...what about #", L"bro what. @ died. ok who gets #" } }, /* singus */
    { L"burrito", L"the total chill", { L"bye bye @. sad burrito", L"okay... no more #. rest burrito, @" } }, /* burrito */
    { L"jason", L"the weapon party", { L"@. nah. the party needs you. and #", L"taking the shades off for @. ...ok they're back on" } }, /* jason */
    { L"seth", L"the master plan", { L"@ is down! Technically # was load bearing!", L"Um, actually, @ was essential to phase four. As was #." } }, /* seth */
    { L"mace", L"the tall hat", { L"We Have Lost @ (And #)", L"Hat Off For @ (I Mean It)" } }, /* mace */
    { L"affection", L"the Dr. Stone reruns", { L"noooo @!! senku pls!! bring back @ and #!!", L"ten billion percent sad about @ and # ;w;" } }, /* affection */
    { L"elena", L"the full combo", { L"bro @ just missed the last note. # is gone", L"wait wait @?? come back i'll fish up # for u" } }, /* elena */
    { L"pac", L"the rizzy mango ipod", { L"NOOO @ 😭😭😭 I TRADE 5 VBUCKS FOR # BACK 😭👌", L"rip @ 💀💀 # was so SIGMA 🥀🥀" } }, /* pink */
    { L"plum gubby", L"the useless wings", { L"@ WHAT THE FOCK get up!! take # with you!!", L"fuck, not @. who the fock does # now" } }, /* plum */
    { L"sebita", L"the monocle", { L"Good heavens, @! ...bro who keeps # now", L"I do say, @ was lowkey peak. As was #." } }, /* sebita */
    { L"the bad guy", L"the grin", { L"@ stopped creaking. that was not me. this time", L"shh. @ is resting. i will keep # warm" } }, /* bad */
    { L"coconut", L"the coconut", { L"@ is not ok. I am not ok.", L"@ was tuff. # was also tuff. I am sad." } }, /* coco */
    { L"anymousxe", L"the cheese run", { L"nah @ gng thats not even funny 😭 who got #", L"bro @ was NOT locked in ✌️ rip #" } }, /* aiden */
    { L"cryogen", L"the final verdict", { L"my final verdict on @ dying is no. bring back #", L"ok buddy get up. @. ...i'll guard # then" } }, /* cryogen */
    { L"octagon", L"the thirty cannons", { L"@ has stopped responding. close # or wait?", L"no backup of @. no backup of #. eight tears" } }, /* octagon */
    { L"the normal guy", L"the wikipedia edits", { L"@ died btw. that is not normal [citation needed]", L"i am moving # to the past tense btw. sorry @" } }, /* normal */
    { L"gurt", L"the south park marathon", { L"omg they killed @ 💀🥶", L"is @ ok. are you sure. what about #" } }, /* gurt */
    { L"skull dude", L"the candy corn", { L"hey @. thats not how you snack", L"ill save the soul of @ next to #. promise" } }, /* skull */
    { L"bread", L"the robux", { L"@ is gone. i cant find # either.", L"goodbye @. i leave bread here. And #" } }, /* bread */
    { L"s button", L"the big pink button", { L"@ did what now? Well I do say. And #?", L"I shall invent something for @. It starts with #." } }, /* sbutton */
    { L"websim bot", L"the websites", { L"@ returned a 410 gone. retrying. retrying", L"lol ok @ get up. ...ok. making a page for @ and #" } }, /* websim */
    { L"sarah", L"the smirk", { L"@. I did not say you could leave.", L"Get up, @. Together forever, remember. You and #." } }, /* sarah */
    { L"verity", L"the answers", { L"I knew this would happen to @. I didn't know it would feel like this.", L"@? You could've told me. I would've saved you and #." } }, /* verity */
    { L"99aka69", L"slime killer", { L"@ get up u still owe me #", L"u were alright @ i guess. gimme # tho" } }, /* aka */
    { L"jumpline", L"the line", { L"@ fell off the line. i never do that", L"did @ wishlist at least. ...or # did" } }, /* jumpline */
    { L"rfm", L"the reviews", { L"dude @ this silence sounds horrible", L"@ out of 10. would listen to # again" } }, /* rfm */
    { L"taphine", L"the green hair", { L"@?? WHAT THE FUCK DO YOU MEAN DEAD", L"ok but I actually do care, @. AND ABOUT #" } }, /* taphine */
    { L"emoticon", L"the bass", { L"helo?? @?? u cant stop rn the drop is coming D:", L"nooo @ :C ill play # at 170 bpm 4 u" } }, /* emoticon */
    { L"janix", L"the laptop songs", { L"NOOO @ DAWG 😭 I WAS WRITING A SONG ABOUT #", L"son @ just got packed up. aint no way. ngl i miss #" } }, /* janix */
    { L"rudolph", L"the sleep mask", { L"umm @?? pls dont sleep w-without # ;_;", L"nooo @,,, i was gunna give u # ;_;" } }, /* rudolph */
    { L"loco sunds", L"the last sundae", { L"@..? thats not very sundacious", L"heh. @ is bone tired. ..right? # is melting" } }, /* sunds */
    { L"ketchup", L"the good trash", { L"ok @ get up. this isnt funny anymore", L"that better be ketchup, @. ...what about #" } }, /* ketchup */
    { L"floppa", L"the shrimps", { L"uhh. @? get up. ok yes?", L"@ is too peaceful. i do not like it. more # for me" } }, /* floppa */
    { L"ruby rose", L"the cookies", { L"@! no! get up, please!", L"@ was on my team. i was the leader. i even saved some # for you" } }, /* ruby */
    { L"john dough", L"the bread", { L"@. rise. please rise", L"@ was a good egg. i saved a warm # for you" } }, /* john */
    { L"heyos mangos", L"the mouse, unburned", { L"@.. who hates the mangos now", L"byos @. # keeps the hat" } }, /* mangos */
    { L"jessa", L"the pearls", { L"@ would want us to stay HYDRATED", L"goodbye @. # still shine" } }, /* jessa */
    { L"snokus", L"the hat", { L"@ was so smart :(", L"mrow.. bye @. have fun up there kay? #" } }, /* snokus */
    { L"the crazed man", L"the skull", { L"@? buddeh? ...i said NOT until the sparks cry", L"@ goes in my family tree now. a good branch. # may stay" } }, /* crazed */
    { L"cen", L"the helmet", { L"@? ...The scan says nothing. Scan again.", L"Not cool.. # still blinks, @" } }, /* cen */
};
static const struct { int who, lost; const wchar_t *say; } LOSS_CLOSE[] = {
    { WHO_AADEN, WHO_KETCHUP, L"KETCHUP NO!! its not like i care or anything... PLEASE GET UP" },
    { WHO_KETCHUP, WHO_AADEN, L"aaden?? you never told me the thing" },
    { WHO_RUDOLPH, WHO_SINGUS, L"SINGUS NO NO NO pls,,, ur my bunny ;_;" },
    { WHO_SINGUS, WHO_RUDOLPH, L"RUDOLPH?? no. no no. wake up" },
    { WHO_TREY, WHO_WEBSIM, L"MY BOT NO. I BUILT YOU" },
    { WHO_WEBSIM, WHO_TREY, L"trey?? dad?? who has my source code" },
    { WHO_AADEN, WHO_JUMPLINE, L"JUMPLINE NO I HAVE NO BACKUP OF YOU" },
    { WHO_JUMPLINE, WHO_AADEN, L"dad? press retry. aaden. PRESS RETRY" },
    { WHO_AKA, WHO_AADEN, L"lol. ...wait aaden get up it was a joke" },
    { WHO_ROCK, WHO_PLAYERZ, L"PLAYERZ! NOT MY CAT!" },
    { WHO_VERITY, WHO_TREY, L"Trey? You were my best friend. After the other one." },
    { WHO_SARAH, WHO_CICI, L"CICI. NO. Who did this. Who." },
    { WHO_CICI, WHO_SARAH, L"SARAH??? ;-; WHO DO I HIDE BEHIND NOW" },
    { WHO_TREY, WHO_SARAH, L"SARAH NO. IM SO COOKED" },
    { WHO_BURRITO, WHO_OCTAGON, L"no more hexagon burrito. waah" },
    { WHO_OCTAGON, WHO_BURRITO, L"burrito.exe has stopped. it was the roundest one" },
    { WHO_OCTAGON, WHO_VERITY, L"the yellow circle gave up for good" },
    { WHO_EMOTICON, WHO_JANIX, L"JANIX NOO we were gonna make a song :C" },
    { WHO_JANIX, WHO_EMOTICON, L"NOT THE DJ. DAWG WHO DROPS THE BASS NOW" },
    { WHO_BREAD, WHO_JANIX, L"my roblox neighbor. oof." },
    { WHO_JANIX, WHO_BREAD, L"NOT BREAD. HE NEVER FOUND THE ROBUX 😭" },
    { WHO_SKULL, WHO_BAD, L"ok even i find that one scary" },
    { WHO_COCO, WHO_MACE, L"The other suit is gone. Now I am the suit." },
    { WHO_MACE, WHO_COCO, L"A Fellow Suit Has Fallen (Off The Tree)" },
    { WHO_VERITY, WHO_CLOCKWISE, L"Clockwise? What time is it? ...Clockwise?" },
    { WHO_RFM, WHO_EMOTICON, L"dude. the only one with good sound. get UP" },
    { WHO_PLUM, WHO_VERITY, L"the fockin yellow bastard is DOWN?? holy shit" },
    { WHO_TAPHINE, WHO_RUDOLPH, L"NOT THE SLEEPY ONE. YOU MONSTERS" },
    { WHO_ELENA, WHO_CICI, L"CICI NOOO we had matching aura" },
    { WHO_AFFECTION, WHO_ELENA, L"ELENA!!! my elenvz!!! nooooo" },
};
static const wchar_t *death_line(const Pet *o, const Pet *dead, wchar_t *b, int cap)
{
    int w = o->who, d = dead->who; if (w >= WHO_CUSTOM0) return pick(CHARS[w].mourn);
    for (int i = 0; i < (int)(sizeof LOSS_CLOSE / sizeof LOSS_CLOSE[0]); i++) if (LOSS_CLOSE[i].who == w && LOSS_CLOSE[i].lost == d && rnd(0, 99) < 70) return LOSS_CLOSE[i].say;
    if (DOWN[w][d] && DOWN[w][d][0] && rnd(0, 99) < 45) return DOWN[w][d];
    const wchar_t *t = LOSS[w].say[rnd(0, 1)], *name = d < WHO_CUSTOM0 ? LOSS[d].name : CHARS[d].name, *left = d < WHO_CUSTOM0 ? LOSS[d].left : L"everything"; int n = 0, up = 0, low = 0;
    for (const wchar_t *c = t; *c; c++) if (*c < 128) { up += iswupper((wint_t)*c) != 0; low += iswlower((wint_t)*c) != 0; }
    int loud = up > low, proper = !loud && iswupper((wint_t)(t[0] == '@' ? (up ? 'A' : 'a') : t[0]));        /* the name the way this one writes */
    for (; *t && n < cap - 1; t++) {
        const wchar_t *add = *t == '@' ? name : *t == '#' ? left : NULL; if (!add) { b[n++] = *t; continue; }
        for (int i = 0; add[i] && n < cap - 1; i++) { wchar_t c = add[i]; if (loud) c = (wchar_t)towupper((wint_t)c); else if (proper && add == name && (!i || add[i - 1] == ' ')) c = (wchar_t)towupper((wint_t)c); b[n++] = c; if (w == WHO_CLOCKWISE && add == name && !i && n < cap - 1) b[n++] = ','; }
    }
    b[n] = 0; return b;
}
