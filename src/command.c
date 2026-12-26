/*
 * Read and execute the user commands
 *
 * @(#)command.c	X.XX (Berkeley) XX/XX/XX
 */

#include <curses.h>
#include <ctype.h>
#include "rogue.h"
#include "jec/display_timing.h"
#include "jec/language.h"
#include "jec/unicode_text.h"

/*
 * command:
 *	Process the user commands
 */
command()
{
    register char ch;
    register int ntimes = 1;			/* Number of player moves */
    register char *fp;
    register THING *mp;
    static char countch, direction, newcount = FALSE;
    /* Screen-only state; never part of save data or the game RNG. */
    static coord last_painted_hero = {-1, -1};

    if (on(Player, ISHASTE))
	ntimes++;
    if (Turn_left != 0)
	ntimes = Turn_left;
    else
    {
	/*
	 * Let the daemons start up
	 */
	do_daemons(BEFORE);
	do_fuses(BEFORE);
    }
    Turn_left = 0;
    while (ntimes--)
    {
	if (Has_hit)
	{
	    endmsg();
	    Has_hit = FALSE;
	}
	/*
	 * these are illegal things for the player to be, so if any are
	 * set, someone's been poking in memeory
	 */
	if (on(Player, ISSLOW|ISGREED|ISINVIS|ISREGEN|ISTARGET))
	    exit(1);

	look(TRUE);
	if (!Running)
	    Door_stop = FALSE;
	status();
	Lastscore = Purse;
	move(Hero.y, Hero.x);
	if (!((Running || Count) && Jump))
	{
	    refresh();			/* Draw screen */
	    /* A minimum visible frame for each actually painted player step.
	     * This also covers fast key repeat, haste and automatic running.
	     * Jump still suppresses intermediate redraws as in the original. */
	    if (last_painted_hero.y >= 0 &&
		(Hero.y != last_painted_hero.y || Hero.x != last_painted_hero.x))
		jec_display_pause(JEC_MOVE_FRAME_MS);
	    last_painted_hero = Hero;
	}
	Take = 0;
	After = TRUE;
	/*
	 * Read command or continue run
	 */
#ifdef MASTER
	if (Wizard)
	    Noscore = TRUE;
#endif
	if (!No_command)
	{
	    if (Running || To_death)
		ch = Runch;
	    else if (Count)
		ch = countch;
	    else
	    {
		ch = readchar();
		Move_on = FALSE;
		if (Mpos != 0)		/* Erase message if its there */
		    msg("");
	    }
	}
	else
	    ch = '.';
	if (No_command)
	{
	    if (--No_command == 0)
	    {
		Player.t_flags |= ISRUN;
		msg(JSTR("また動けるようになった。", "you can move again"));
	    }
	}
	else
	{
	    /*
	     * check for prefixes
	     */
	    newcount = FALSE;
	    if (isdigit((unsigned char) ch))
	    {
		Count = 0;
		newcount = TRUE;
		while (isdigit((unsigned char) ch))
		{
		    if (Count < 1000)
			Count = Count * 10 + (ch - '0');
		    ch = readchar();
		}
		countch = ch;
		/*
		 * turn off Count for commands which don't make sense
		 * to repeat
		 */
		switch (ch)
		{
		    case CTRL('B'): case CTRL('H'): case CTRL('J'):
		    case CTRL('K'): case CTRL('L'): case CTRL('N'):
		    case CTRL('U'): case CTRL('Y'):
		    case '.': case 'b': case 'h': case 'j':
		    case 'k': case 'l': case 'm': case 'n': case 'q':
		    case 'r': case 's': case 't': case 'u': case 'y':
		    case 'z': case 'B': case 'C': case 'H': case 'I':
		    case 'J': case 'K': case 'L': case 'N': case 'U':
		    case 'Y':
#ifdef MASTER
		    case CTRL('D'): case CTRL('A'):
#endif
			break;
		    default:
			Count = 0;
		}
	    }
	    /*
	     * execute a command
	     */
	    if (Count && !Running)
		Count--;
over:
	    switch (ch)
	    {
		when '!': shell();
		when 'h': do_move(0, -1);
		when 'j': do_move(1, 0);
		when 'k': do_move(-1, 0);
		when 'l': do_move(0, 1);
		when 'y': do_move(-1, -1);
		when 'u': do_move(-1, 1);
		when 'b': do_move(1, -1);
		when 'n': do_move(1, 1);
		when 'H': do_run('h');
		when 'J': do_run('j');
		when 'K': do_run('k');
		when 'L': do_run('l');
		when 'Y': do_run('y');
		when 'U': do_run('u');
		when 'B': do_run('b');
		when 'N': do_run('n');
		when CTRL('H'): case CTRL('J'): case CTRL('K'): case CTRL('L'):
		case CTRL('Y'): case CTRL('U'): case CTRL('B'): case CTRL('N'):
		{
		    if (!on(Player, ISBLIND))
		    {
			Door_stop = TRUE;
			Firstmove = TRUE;
		    }
		    if (Count && !newcount)
			ch = direction;
		    else
		    {
			ch += ('A' - CTRL('A'));
			direction = ch;
		    }
		    goto over;
		}
		when 'F':
		    Kamikaze = TRUE;
		    /* FALLTHROUGH */
		case 'f':
		    if (!get_dir())
		    {
			After = FALSE;
			break;
		    }
		    Delta.y += Hero.y;
		    Delta.x += Hero.x;
		    if ((Delta.x < 0 || (mp = moat(Delta.y, Delta.x)) == NULL
			|| (!see_monst(mp)) && !on(Player, SEEMONST)))
		    {
			if (!Terse)
			    addmsg(JSTR("その方向には", "I see "));
			msg(JSTR("怪物がいない。", "no monster there"));
			After = FALSE;
		    }
		    else if (diag_ok(&Hero, &Delta))
		    {
			To_death = TRUE;
			Max_hit = 0;
			mp->t_flags |= ISTARGET;
			Runch = ch = Dir_ch;
			goto over;
		    }
		when 't':
		    if (!get_dir())
			After = FALSE;
		    else
			missile(Delta.y, Delta.x);
		when 'q': quaff();
		when 'Q':
		    After = FALSE;
		    Q_comm = TRUE;
		    quit();
		    Q_comm = FALSE;
		when 'i': After = FALSE; inventory(Pack, 0);
		when 'I': After = FALSE; picky_inven();
		when 'd': drop();
		when 'r': read_scroll();
		when 'e': eat();
		when 'w': wield();
		when 'W': wear();
		when 'T': take_off();
		when 'P': ring_on();
		when 'R': ring_off();
		when 'o': option(); After = FALSE;
		when 'c': call(); After = FALSE;
		when '>': After = FALSE; d_level();
		when '<': After = FALSE; u_level();
		when '?': After = FALSE; help();
		when '/': After = FALSE; identify();
		when 's': search();
		when 'z':
		    if (get_dir())
			do_zap();
		    else
			After = FALSE;
		when 'D': After = FALSE; discovered();
		when CTRL('P'): After = FALSE; msg("%s", Huh);
		when CTRL('R'):
		    After = FALSE;
		    clearok(curscr,TRUE);
		    wrefresh(curscr);
		when 'v':
		    After = FALSE;
		    msg(JSTR("バージョン %s. （マクテスク ここにあり）",
		             "version %s. (mctesq was here)"), Release);
		when 'S':
		    After = FALSE;
		    Turn_left = ntimes + 1;
		    save_game();
		    Turn_left = 0;
		when '.': ;			/* Rest command */
		when ' ': After = FALSE;	/* "Legal" illegal command */
		when '^':
		    After = FALSE;
		    if (get_dir()) {
			Delta.y += Hero.y;
			Delta.x += Hero.x;
			fp = &flat(Delta.y, Delta.x);
			if (Delta.x < 0 || chat(Delta.y, Delta.x) != TRAP)
			    msg(JSTR("わながない。", "no trap there"));
			else if (on(Player, ISHALU))
			    msg(Tr_name[rnd(NTRAPS)]);
			else {
			    msg(Tr_name[*fp & F_TMASK]);
			    *fp |= F_SEEN;
			}
		    }
#ifdef MASTER
		when '+':
		    After = FALSE;
		    if (Wizard)
		    {
			Wizard = FALSE;
			turn_see(TRUE);
			msg(JSTR("もはや、魔法使いではない。", "not wizard any more"));
		    }
		    else
		    {
			if (Wizard = passwd())
			{
			    Noscore = TRUE;
			    turn_see(FALSE);
			    msg(JSTR("あなたは洞窟（#%d）の中で、突然ケン・アーノルドのように賢くなった。", "you are suddenly as smart as Ken Arnold in dungeon #%d"), Dnum);
			}
			else
			    msg(JSTR("残念でした。", "sorry"));
		    }
#endif
		when ESCAPE:	/* Escape */
		    Door_stop = FALSE;
		    Count = 0;
		    After = FALSE;
		when 'm':
		    Move_on = TRUE;
		    if (!get_dir())
			After = FALSE;
		    else
		    {
			ch = Dir_ch;
			countch = Dir_ch;
			goto over;
		    }
		when ')': current(Cur_weapon, JSTR("使っている", "wielding"), NULL);
		when ']': current(Cur_armor, JSTR("着ている", "wearing"), NULL);
		when '=':
		    current(Cur_ring[LEFT], JSTR("はめている", "wearing"),
				Terse ? JSTR("（左手）", "(L)") : JSTR("（左の手）", "on left hand"));
		    current(Cur_ring[RIGHT], JSTR("はめている", "wearing"),
				Terse ? JSTR("（右手）", "(R)") : JSTR("（右の手）", "on right hand"));
		when '@':
		    Stat_msg = TRUE;
		    status();
		    Stat_msg = FALSE;
		    After = FALSE;
		otherwise:
		    After = FALSE;
#ifdef MASTER
		    if (Wizard) switch (ch)
		    {
			when '|': msg("@ %d,%d", Hero.y, Hero.x);
			when 'C': create_obj();
			when '$': msg("Inpack = %d", Inpack);
			when CTRL('G'): inventory(Lvl_obj, 0);
			when CTRL('W'): whatis(FALSE, 0);
			when CTRL('D'): Level++; new_level();
			when CTRL('A'): Level--; new_level();
			when CTRL('F'): show_map();
			when CTRL('T'): teleport();
			when CTRL('E'): msg(JSTR("食べものの残り：%d", "food left: %d"), Food_left);
			when CTRL('C'): add_pass();
			when CTRL('X'): turn_see(on(Player, SEEMONST));
			when CTRL('~'):
			{
			    register THING *item;

			    if ((item = get_item(JSTR("つえをチャージする", "charge"), STICK)) != NULL
				&& item->o_type == STICK)
				item->o_charges = 10000;
			}
			when CTRL('I'):
			{
			    register int i;
			    register THING *obj;

			    for (i = 0; i < 9; i++)
				raise_level();
			    /*
			     * Give him a sword (+1,+1)
			     */
			    obj = new_item();
			    init_weapon(obj, TWOSWORD);
			    obj->o_hplus = 1;
			    obj->o_dplus = 1;
			    i = Inpack;
			    add_pack(obj, TRUE);
			    if (Inpack > i)
				Cur_weapon = obj;
			    else
				discard(obj);
			    /*
			     * And his suit of armor
			     */
			    obj = new_item();
			    obj->o_type = ARMOR;
			    obj->o_which = PLATE_MAIL;
			    obj->o_damage = obj->o_hurldmg = "0x0";
			    obj->o_arm = -5;
			    obj->o_flags |= ISKNOW;
			    obj->o_count = 1;
			    obj->o_group = 0;
			    i = Inpack;
			    add_pack(obj, TRUE);
			    if (Inpack > i)
				Cur_armor = obj;
			    else
				discard(obj);
			}
			when '*':
			    pr_list();
			otherwise:
			    illcom(ch);
		    }
		    else
#endif
			illcom(ch);
	    }
	    /*
	     * turn off flags if no longer needed
	     */
	    if (!Running)
		Door_stop = FALSE;
	}
	/*
	 * If he ran into something to take, let him pick it up.
	 */
	if (Take != 0)
	    pick_up(Take);
	if (!Running)
	    Door_stop = FALSE;
	if (!After)
	    ntimes++;
    }
    do_daemons(AFTER);
    do_fuses(AFTER);
    if (ISRING(LEFT, R_SEARCH))
	search();
    else if (ISRING(LEFT, R_TELEPORT) && rnd(50) == 0)
	teleport();
    if (ISRING(RIGHT, R_SEARCH))
	search();
    else if (ISRING(RIGHT, R_TELEPORT) && rnd(50) == 0)
	teleport();
}

/*
 * illcom:
 *	What to do with an illegal command
 */
illcom(ch)
char ch;
{
    Save_msg = FALSE;
    Count = 0;
    msg(JSTR("'%s' コマンドが違います。", "illegal command '%s'"), unctrl(ch));
    Save_msg = TRUE;
}

/*
 * search:
 *	Player gropes about him to find hidden things.
 */
search()
{
    register int y, x;
    register char *fp;
    register int ey, ex;
    register int probinc;
    bool found;

    if (on(Player, ISBLIND))
	return;
    ey = Hero.y + 1;
    ex = Hero.x + 1;
    probinc = (on(Player, ISHALU) ? 3 : 0);
    found = FALSE;
    for (y = Hero.y - 1; y <= ey; y++)
	for (x = Hero.x - 1; x <= ex; x++)
	{
	    if (y == Hero.y && x == Hero.x)
		continue;
	    if (x < 0 || x >= NUMCOLS)
		continue;
	    fp = &flat(y, x);
	    if (!(*fp & F_REAL))
		switch (chat(y, x))
		{
		    case '|':
		    case '-':
			if (rnd(5 + probinc) != 0)
			    break;
			chat(y, x) = DOOR;
foundone:
			found = TRUE;
			*fp |= F_REAL;
			Count = FALSE;
			Running = FALSE;
			break;
		    case FLOOR:
			if (rnd(2 + probinc) != 0)
			    break;
			chat(y, x) = TRAP;
			/* Translate the original 5.3 trap discovery message:
			 * English adds its prefix, Japanese adds its suffix.
			 * Do not emit a notification for secret doors above. */
			if (!jrogue_lang_is_japanese && !Terse)
			    addmsg("you found ");
			if (on(Player, ISHALU))
			    addmsg("%s", Tr_name[rnd(NTRAPS)]);
			else {
			    addmsg("%s", Tr_name[*fp & F_TMASK]);
			    *fp |= F_SEEN;
			}
			if (jrogue_lang_is_japanese && !Terse)
			    addmsg("を見つけた。");
			endmsg();
			goto foundone;
			break;
		    case ' ':
			if (rnd(3 + probinc) != 0)
			    break;
			chat(y, x) = PASSAGE;
			goto foundone;
		}
	}
    if (found)
	look(FALSE);
}

/* Expand terminal tabs into explicit spaces before truncating each help
 * column.  A UTF-8 glyph occupies up to two screen cells, not one byte. */
static void
help_expand_tabs(src, dst, capacity)
const char *src;
char *dst;
size_t capacity;
{
    size_t i = 0, used = 0, n, end;
    int cells = 0;
    while (src[i] != '\0' && used + 1 < capacity)
    {
        if (src[i] == '\t')
        {
            do {
                if (used + 1 >= capacity) break;
                dst[used++] = ' ';
                cells++;
            } while (cells % 8 != 0);
            i++;
        }
        else
        {
            end = jrogue_text_next(src, i);
            n = end - i;
            if (used + n >= capacity || n == 0) break;
            memcpy(dst + used, src + i, n);
            cells += jrogue_text_width_n(src + i, n);
            used += n;
            i = end;
        }
    }
    dst[used] = '\0';
}

/*
 * help:
 *	Give single character help, or the whole mess if he wants it
 */
help()
{
    register struct h_list *strp;
    register char helpch;
    register char *sp, *dp;
    register int numprint, cnt;

    msg(JSTR("どのコマンドのヘルプを表示しますか？ ('*'で全て表示): ", "character you want help for (* for all): "));
    helpch = readchar();
    Mpos = 0;
    /*
     * If its not a *, print the right help string
     * or an error if he typed a funny character.
     */
    if (helpch != '*')
    {
	move(0, 0);
	for (strp = Helpstr; strp->h_desc != NULL; strp++)
	    if (strp->h_ch == helpch)
	    {
		Lower_msg = TRUE;
		/* Keep the UTF-8 help line within the message buffer. */
		{
		    char line[4 * NUMCOLS + 1];
		    size_t n;
		    snprintf(line, sizeof line, "%s%s", unctrl(strp->h_ch), strp->h_desc);
		    n = jrogue_text_prefix_cells(line, NUMCOLS - 11);
		    line[n] = '\0';
		    msg("%s", line);
		}
		Lower_msg = FALSE;
		return;
	    }
	msg(JSTR("'%s' コマンドが違います。", "unknown character '%s'"), unctrl(helpch));
	return;
    }
    /*
     * Here we print help for everything.
     * Then wait before we return to command mode
     */
    numprint = 0;
    for (strp = Helpstr; strp->h_desc != NULL; strp++)
	if (strp->h_print)
	    numprint++;
    if (numprint & 01)		/* round odd numbers up */
	numprint++;
    numprint /= 2;

    wclear(Hw);
    cnt = 0;
    for (strp = Helpstr; strp->h_desc != NULL; strp++)
	if (strp->h_print)
	{
	    char line[4 * NUMCOLS + 1], spaced[4 * NUMCOLS + 1];
	    size_t length;
	    int column = cnt >= numprint ? COLS / 2 : 0;
	    wmove(Hw, cnt % numprint, column);
	    snprintf(line, sizeof line, "%s%s",
		strp->h_ch ? unctrl(strp->h_ch) : "", strp->h_desc);
	    help_expand_tabs(line, spaced, sizeof spaced);
	    length = jrogue_text_prefix_cells(spaced, COLS / 2 - 1);
	    waddnstr(Hw, spaced, (int)length);
	    cnt++;
	}
    wmove(Hw, LINES - 1, 0);
    waddstr(Hw, JSTR("--スペースを押してください--", "--Press space to continue--"));
    wrefresh(Hw);
    wait_for(' ');
#ifdef _WIN32
    jec_win_return_from_overlay();
#else
    touchwin(stdscr);
    clearok(stdscr, TRUE);
    wrefresh(stdscr);
#endif
}

/*
 * identify:
 *	Tell the player what a certain thing is.
 */
identify()
{
    register int ch;
    register struct h_list *hp;
    register char *str;
    static struct h_list ident_list[] = {
	'|',		"wall of a room",		FALSE,
	'-',		"wall of a room",		FALSE,
	GOLD,		"gold",				FALSE,
	STAIRS,		"a staircase",			FALSE,
	DOOR,		"door",				FALSE,
	FLOOR,		"room floor",			FALSE,
	PLAYER,		"you",				FALSE,
	PASSAGE,	"passage",			FALSE,
	TRAP,		"trap",				FALSE,
	POTION,		"potion",			FALSE,
	SCROLL,		"scroll",			FALSE,
	FOOD,		"food",				FALSE,
	WEAPON,		"weapon",			FALSE,
	' ',		"solid rock",			FALSE,
	ARMOR,		"armor",			FALSE,
	AMULET,		"the Amulet of Yendor",		FALSE,
	RING,		"ring",				FALSE,
	STICK,		"wand or staff",		FALSE,
	'\0'
    };

    msg(JSTR("どの文字？", "what do you want identified? "));
    ch = readchar();
    Mpos = 0;
    if (ch == ESCAPE)
    {
	msg("");
	return;
    }
    if (isupper((unsigned char) ch))
	str = Monsters[ch-'A'].m_name;
    else
    {
	str = JSTR("その文字は使われていない", "unknown character");
	for (hp = ident_list; hp->h_ch != '\0'; hp++)
	    if (hp->h_ch == ch)
	    {
		str = hp->h_desc;
		break;
	    }
    }
    if (jrogue_lang_is_japanese && !isupper((unsigned char)ch))
    {
	switch (ch)
	{
	case '|': case '-': str = "部屋の壁"; break;
	case GOLD: str = "金塊"; break;
	case STAIRS: str = "隣の階への階段"; break;
	case DOOR: str = "部屋のドア"; break;
	case FLOOR: str = "部屋の床"; break;
	case PLAYER: str = "プレイヤー"; break;
	case PASSAGE: str = "部屋と部屋をむすぶ通路"; break;
	case TRAP: str = "隠されたわな"; break;
	case POTION: str = "水薬"; break;
	case SCROLL: str = "巻き物"; break;
	case FOOD: str = "食糧"; break;
	case WEAPON: str = "武器"; break;
	case ' ': str = "硬い岩"; break;
	case ARMOR: str = "よろい"; break;
	case AMULET: str = "イェンダーの魔除け"; break;
	case RING: str = "魔法の指輪"; break;
	case STICK: str = "魔法の杖か棒"; break;
	}
    }
    msg("'%s': %s", unctrl(ch), str);
}

/*
 * d_level:
 *	He wants to go down a level
 */
d_level()
{
    if (levit_check())
	return;
    if (chat(Hero.y, Hero.x) != STAIRS)
	msg(JSTR("降りる階段がない。", "I see no way down"));
    else
    {
	Level++;
	Seenstairs = FALSE;
	new_level();
    }
}

/*
 * u_level:
 *	He wants to go up a level
 */
u_level()
{
    if (levit_check())
	return;
    if (chat(Hero.y, Hero.x) == STAIRS)
	if (Amulet)
	{
	    Level--;
	    if (Level == 0)
		total_winner();
	    new_level();
	    msg(JSTR("はらわたをねじ切られるような感じだ。", "you feel a wrenching sensation in your gut"));
	}
	else
	    msg(JSTR("階段は不思議な力でふさがれている。", "your way is magically blocked"));
    else
	msg(JSTR("登る階段がない。", "I see no way up"));
}

/*
 * levit_check:
 *	Check to see if she's levitating, and if she is, print an
 *	appropriate message.
 */
levit_check()
{
    if (!on(Player, ISLEVIT))
	return FALSE;
    msg(JSTR("それはできない。宙に浮いている！", "You can't.  You're floating off the ground!"));
    return TRUE;
}

/*
 * call:
 *	Allow a user to call a potion, scroll, or ring something
 */
call()
{
    register THING *obj;
    register struct obj_info *op;
    register char **guess, *elsewise;
    register bool *know;

    obj = get_item(JSTR("持ちものに呼び名をつける", "call"), CALLABLE);
    /*
     * Make certain that it is somethings that we want to wear
     */
    if (obj == NULL)
	return;
    switch (obj->o_type)
    {
	when RING:
	    op = &Ring_info[obj->o_which];
	    elsewise = R_stones[obj->o_which];
	    goto norm;
	when POTION:
	    op = &Pot_info[obj->o_which];
	    elsewise = P_colors[obj->o_which];
	    goto norm;
	when SCROLL:
	    op = &Scr_info[obj->o_which];
	    elsewise = jrogue_lang_is_japanese ?
                S_names_ja[obj->o_which] : S_names[obj->o_which];
	    goto norm;
	when STICK:
	    op = &Ws_info[obj->o_which];
	    elsewise = Ws_made[obj->o_which];
norm:
	    know = &op->oi_know;
	    guess = &op->oi_guess;
	    if (*guess != NULL)
		elsewise = *guess;
	when FOOD:
	    msg(JSTR("それには呼び名をつけることができない。", "you can't call that anything"));
	    return;
	otherwise:
	    guess = &obj->o_label;
	    know = NULL;
	    elsewise = obj->o_label;
    }
    if (know != NULL && *know)
    {
	msg(JSTR("それはすでに鑑別されている。", "that has already been identified"));
	return;
    }
    if (elsewise != NULL && elsewise == *guess)
    {
	if (!Terse && !jrogue_lang_is_japanese)
	    addmsg("Was ");
	msg(JSTR("\"%s\"という呼び名が付いている", "called \"%s\""), elsewise);
    }
    if (Terse)
	msg(JSTR("呼び名は？", "call it: "));
    else
	msg(JSTR("どんな呼び名をつける？", "what do you want to call it? "));
    if (elsewise == NULL)
	strcpy(Prbuf, "");
    else
	strcpy(Prbuf, elsewise);
    if (get_str(Prbuf, stdscr) == NORM)
    {
	if (*guess != NULL)
	    free(*guess);
	*guess = malloc((unsigned int) (strlen(Prbuf) < sizeof (THING)
	    ? sizeof (THING) : strlen(Prbuf) + 1));
	strcpy(*guess, Prbuf);
    }
}

/*
 * current:
 *	Print the current weapon/armor
 */
/* VARARGS2 */
current(cur, how, where)
register THING *cur;
register char *how;
register char *where;
{
    After = FALSE;
    if (jrogue_lang_is_japanese)
    {
	if (cur != NULL)
	{
	    Inv_describe = FALSE;
	    addmsg("%c) %s", cur->o_packch, inv_name(cur, TRUE));
	    Inv_describe = TRUE;
	    if (!Terse)
		addmsg("（%s）", how);
	    if (where) addmsg(" %s", where);
	}
	else if (strcmp(how, "使っている") == 0)
	    addmsg("武器を手にしていない。");
	else if (strcmp(how, "着ている") == 0)
	    addmsg("よろいを身につけていない。");
	else if (where && (strstr(where, "左") != NULL))
	    addmsg("左手に指輪をはめていない。");
	else if (where && (strstr(where, "右") != NULL))
	    addmsg("右手に指輪をはめていない。");
	else
	    addmsg("指輪をはめていない。");
	endmsg();
	return;
    }
    /* Preserve the complete 5.3 English branch, including spacing. */
    if (cur != NULL)
    {
	if (!Terse)
	    addmsg("you are %s (", how);
	Inv_describe = FALSE;
	addmsg("%c) %s", cur->o_packch, inv_name(cur, TRUE));
	Inv_describe = TRUE;
	if (where)
	    addmsg(" %s", where);
	endmsg();
    }
    else
    {
	if (!Terse)
	    addmsg("you are ");
	addmsg("%s nothing", how);
	if (where)
	    addmsg(" %s", where);
	endmsg();
    }
}
