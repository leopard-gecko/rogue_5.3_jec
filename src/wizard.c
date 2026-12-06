/*
 * Special wizard commands (some of which are also non-wizard commands
 * under strange circumstances)
 *
 * @(#)wizard.c	X.XX (Berkeley) XX/XX/XX
 */

#include <curses.h>
#include <ctype.h>
#include "rogue.h"
#include "jec/language.h"
#if defined(MASTER) && defined(_WIN32)
#include "windows/rogue_windows_wizard.h"
#endif

/*
 * whatis:
 *	What a certin object is
 */
whatis(insist, type)
bool insist;
int type;
{
    register THING *obj;

    if (Pack == NULL)
    {
	msg(JSTR("識別するものを何も持っていない。", "you don't have anything in your pack to identify"));
	return;
    }

    for (;;)
    {
	obj = get_item(JSTR("持ちものを識別する", "identify"), type);
	if (insist)
	{
	    if (N_objs == 0)
		return;
	    else if (obj == NULL)
		msg(JSTR("何かを識別しなければならない。", "you must identify something"));
	    else if (type && obj->o_type != type &&
	       !(type == R_OR_S && obj->o_type == RING || obj->o_type == STICK))
		    msg(JSTR("識別するものは%sでなければならない。", "you must identify a %s"), type_name(type));
	    else
		break;
	}
	else
	    break;
    }

    if (obj == NULL)
	return;

    switch (obj->o_type)
    {
	when SCROLL:
	    set_know(obj, Scr_info);
	when POTION:
	    set_know(obj, Pot_info);
	when STICK:
	    set_know(obj, Ws_info);
	when WEAPON:
	case ARMOR:
	    obj->o_flags |= ISKNOW;
	when RING:
	    set_know(obj, Ring_info);
    }
    msg("%s", inv_name(obj, FALSE));
}

/*
 * set_know:
 *	Set things up when we really know what a thing is
 */
set_know(obj, info)
register THING *obj;
register struct obj_info *info;
{
    register char **guess;

    info[obj->o_which].oi_know = TRUE;
    obj->o_flags |= ISKNOW;
    guess = &info[obj->o_which].oi_guess;
    if (*guess)
    {
	free(*guess);
	*guess = NULL;
    }
}

/*
 * type_name:
 *	Return a pointer to the name of the type
 */
char *
type_name(type)
int type;
{
    register struct h_list *hp;
    static struct h_list tlist[] = {
	POTION,	 "potion",		FALSE,
	SCROLL,	 "scroll",		FALSE,
	FOOD,	 "food",		FALSE,
	R_OR_S,	 "ring, wand or staff",	FALSE,
	RING,	 "ring",		FALSE,
	STICK,	 "wand or staff",	FALSE,
	WEAPON,	 "weapon",		FALSE,
	ARMOR,	 "suit of armor",	FALSE,
    };

    /* The English source names must remain unchanged.  Return Japanese
     * item types only for the translated identification error message. */
    if (jrogue_lang_is_japanese)
    {
        switch (type)
        {
        case POTION: return "水薬";
        case SCROLL: return "巻き物";
        case FOOD: return "食べ物";
        case R_OR_S: return "指輪・つえ・魔法の棒";
        case RING: return "指輪";
        case STICK: return "つえ・魔法の棒";
        case WEAPON: return "武器";
        case ARMOR: return "よろい";
        }
    }
    for (hp = tlist; hp->h_ch; hp++)
	if (type == hp->h_ch)
	    return hp->h_desc;
    /* NOTREACHED */
}

#ifdef MASTER
/*
 * create_obj:
 *	Wizard command for getting anything he wants
 */
create_obj()
{
    register THING *obj;
    register char ch, bless;
    register int had;

    obj = new_item();
    obj->o_damage = obj->o_hurldmg = "0x0";
    msg(JSTR("アイテムの種類：", "type of item: "));
    obj->o_type = readchar();
    Mpos = 0;
    msg(JSTR("どの%cを作る？ (0-f)", "which %c do you want? (0-f)"), obj->o_type);
    obj->o_which = (isdigit((unsigned char) (ch = readchar())) ? ch - '0' : ch - 'a' + 10);
    obj->o_group = 0;
    obj->o_count = 1;
    Mpos = 0;
    switch (obj->o_type)
    {
	when POTION: bless = MAXPOTIONS;
	when SCROLL: bless = MAXSCROLLS;
	when RING: bless = MAXRINGS;
	when STICK: bless = MAXSTICKS;
	when WEAPON: bless = MAXWEAPONS;
	when ARMOR: bless = MAXARMORS;
	when FOOD: case GOLD: case AMULET: bless = 16;
	otherwise: bless = 0;
    }
    if (obj->o_which < 0 || obj->o_which >= bless)
    {
	msg(JSTR("その番号のアイテムは作れない。", "there is no such thing"));
	discard(obj);
	return;
    }
    if (obj->o_type == WEAPON || obj->o_type == ARMOR)
    {
	msg(JSTR("祝福は？ (+,-,n)", "blessing? (+,-,n)"));
	bless = readchar();
	Mpos = 0;
	if (bless == '-')
	    obj->o_flags |= ISCURSED;
	if (obj->o_type == WEAPON)
	{
	    init_weapon(obj, obj->o_which);
	    if (bless == '-')
		obj->o_hplus -= rnd(3)+1;
	    if (bless == '+')
		obj->o_hplus += rnd(3)+1;
	}
	else
	{
	    obj->o_arm = A_class[obj->o_which];
	    if (bless == '-')
		obj->o_arm += rnd(3)+1;
	    if (bless == '+')
		obj->o_arm -= rnd(3)+1;
	}
    }
    else if (obj->o_type == RING)
	switch (obj->o_which)
	{
	    case R_PROTECT:
	    case R_ADDSTR:
	    case R_ADDHIT:
	    case R_ADDDAM:
		msg(JSTR("祝福は？ (+,-,n)", "blessing? (+,-,n)"));
		bless = readchar();
		Mpos = 0;
		if (bless == '-')
		    obj->o_flags |= ISCURSED;
		obj->o_arm = (bless == '-' ? -1 : rnd(2) + 1);
	    when R_AGGR:
	    case R_TELEPORT:
		obj->o_flags |= ISCURSED;
	}
    else if (obj->o_type == STICK)
	fix_stick(obj);
    else if (obj->o_type == GOLD)
    {
	msg(JSTR("いくら？", "how much?"));
	/* ESC or an invalid/out-of-range number cancels creation.  The
	 * original get_num() returns NORM only after a completed entry. */
	if (get_num(&obj->o_goldval, stdscr) != NORM)
	{
	    discard(obj);
	    return;
	}
    }
    had = Inpack;
    add_pack(obj, FALSE);
    if (Inpack == had)
	discard(obj);
}
#endif

/*
 * telport:
 *	Bamf the hero someplace else
 */
teleport()
{
    register int rm;
    static coord c;

    mvaddch(Hero.y, Hero.x, floor_at());
    find_floor((struct room *) NULL, &c, FALSE, TRUE);
    if (roomin(&c) != Proom)
    {
	leave_room(&Hero);
	Hero = c;
	enter_room(&Hero);
    }
    else
    {
	Hero = c;
	look(TRUE);
    }
    mvaddch(Hero.y, Hero.x, PLAYER);
    /*
     * turn off ISHELD in case teleportation was done while fighting
     * a Flytrap
     */
    if (on(Player, ISHELD)) {
	Player.t_flags &= ~ISHELD;
	Vf_hit = 0;
	strcpy(Monsters['F'-'A'].m_stats.s_dmg, "000x0");
    }
    No_move = 0;
    Count = 0;
    Running = FALSE;
    flush_type();
}

#ifdef MASTER
/*
 * passwd:
 *	See if user knows password
 */
passwd()
{
    register char *sp, c;
    static char buf[MAXSTR];
#ifndef _WIN32
    char *crypt();
#endif

    msg(JSTR("魔法使いの合言葉は？", "wizard's Password:"));
    Mpos = 0;
    sp = buf;
#ifdef _WIN32
    {
        int key;
        while ((key = readchar()) != '\n' && key != '\r')
        {
            if (key == ESCAPE || key == EOF)
                return FALSE;
            if (key == 8 || key == 127)
            {
                if (sp > buf) --sp;
                continue;
            }
            if (key == 21) /* Ctrl-U clears the input. */
            {
                sp = buf;
                continue;
            }
            if (key >= 32 && key <= 126 && sp < &buf[8])
                *sp++ = (char)key;
        }
    }
#else
    while ((c = readchar()) != '\n' && c != '\r' && c != ESCAPE)
	if (sp < &buf[MAXSTR - 1])
	    *sp++ = c;
#endif
    if (sp == buf)
	return FALSE;
    *sp = '\0';
#ifdef _WIN32
    return ((sp = jec_win_wizard_crypt(buf, "mT")) != NULL && strcmp(PASSWD, sp) == 0);
#else
    return ((sp = crypt(buf, "mT")) != NULL && strcmp(PASSWD, sp) == 0);
#endif
}

/*
 * show_map:
 *	Print out the map for the wizard
 */
show_map()
{
    register int y, x, real;

    wclear(Hw);
    for (y = 1; y < NUMLINES - 1; y++)
	for (x = 0; x < NUMCOLS; x++)
	{
	    if (!(real = flat(y, x) & F_REAL))
		wstandout(Hw);
	    wmove(Hw, y, x);
	    waddch(Hw, chat(y, x));
	    if (!real)
		wstandend(Hw);
	}
    show_win("---More (level map)---");
}
#endif
