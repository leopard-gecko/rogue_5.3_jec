/*
 * This file contains misc functions for dealing with armor
 *
 * @(#)armor.c	X.XX (Berkeley) XX/XX/XX
 */

#include <curses.h>
#include "rogue.h"
#include "jec/language.h"

/*
 * wear:
 *	The player wants to wear something, so let him/her put it on.
 */
wear()
{
    register THING *obj, *op;
    register char *sp;

    if ((obj = get_item(JSTR("よろいを身につける", "wear"), ARMOR)) == NULL)
	return;
    if (Cur_armor != NULL)
    {
	addmsg(JSTR("他のよろいを着ている。", "you are already wearing some"));
	if (!Terse)
	    addmsg(JSTR("まずよろいを脱がなければならない。", ".  You'll have to take it off first"));
	endmsg();
	After = FALSE;
	return;
    }
    if (obj->o_type != ARMOR)
    {
	msg(JSTR("それはよろいではない。", "you can't wear that"));
	return;
    }
    waste_time();
    for (op = Pack; op != NULL && op != obj; op = next(op))
	continue;
    if (op == NULL)
	return;
    obj->o_flags |= ISKNOW;
    sp = inv_name(obj, TRUE);
    Cur_armor = obj;
    if (!Terse)
	addmsg(JSTR("あなたは", "you are now "));
    msg(JSTR("%sを身につけた。", "wearing %s"), sp);
}

/*
 * take_off:
 *	Get the armor off of the players back
 */
take_off()
{
    register THING *obj;

    if ((obj = Cur_armor) == NULL)
    {
	After = FALSE;
	if (Terse)
		msg(JSTR("よろいを着ていない。", "not wearing armor"));
	else
		msg(JSTR("あなたはよろいを着ていない。", "you aren't wearing any armor"));
	return;
    }
    if (!dropcheck(Cur_armor))
	return;
    Cur_armor = NULL;
    if (jrogue_lang_is_japanese)
    {
        if (!Terse)
            addmsg("今まで着ていた");
        msg("%c) %sを脱いだ。", obj->o_packch, inv_name(obj, TRUE));
    }
    else
    {
        if (Terse)
            addmsg("was");
        else
            addmsg("you used to be ");
        msg(" wearing %c) %s", obj->o_packch, inv_name(obj, TRUE));
    }
}

/*
 * waste_time:
 *	Do nothing but let other things happen
 */
waste_time()
{
    do_daemons(BEFORE);
    do_fuses(BEFORE);
    do_daemons(AFTER);
    do_fuses(AFTER);
}
