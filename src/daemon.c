/*
 * Contains functions for dealing with things that happen in the
 * future.
 *
 * @(#)daemon.c X.XX (Berkeley) XX/XX/XX
 */

#include <curses.h>
#include "rogue.h"

#define EMPTY 0
#define DAEMON -1
#define MAXDAEMONS 20

#define _X_ { EMPTY }

struct delayed_action {
    int d_type;
    int (*d_func)();
    int d_arg;
    int d_time;
} d_list[MAXDAEMONS] = {
    _X_, _X_, _X_, _X_, _X_, _X_, _X_, _X_, _X_, _X_,
    _X_, _X_, _X_, _X_, _X_, _X_, _X_, _X_, _X_, _X_,
};

/*
 * d_slot:
 *	Find an empty slot in the daemon/fuse list
 */
struct delayed_action *
d_slot()
{
    register struct delayed_action *dev;

    for (dev = d_list; dev < &d_list[MAXDAEMONS]; dev++)
	if (dev->d_type == EMPTY)
	    return dev;
#ifdef MASTER
    debug("Ran out of fuse slots");
#endif
    return NULL;
}

/*
 * find_slot:
 *	Find a particular slot in the table
 */
struct delayed_action *
find_slot(func)
register int (*func)();
{
    register struct delayed_action *dev;

    for (dev = d_list; dev < &d_list[MAXDAEMONS]; dev++)
	if (dev->d_type != EMPTY && func == dev->d_func)
	    return dev;
    return NULL;
}

/*
 * start_daemon:
 *	Start a daemon, takes a function.
 */
start_daemon(func, arg, type)
int (*func)(), arg, type;
{
    register struct delayed_action *dev;

    if ((dev = d_slot()) == NULL)
	return;
    dev->d_type = type;
    dev->d_func = func;
    dev->d_arg = arg;
    dev->d_time = DAEMON;
}

/*
 * kill_daemon:
 *	Remove a daemon from the list
 */
kill_daemon(func)
int (*func)();
{
    register struct delayed_action *dev;

    if ((dev = find_slot(func)) == NULL)
	return;
    /*
     * Take it out of the list
     */
    dev->d_type = EMPTY;
}

/*
 * do_daemons:
 *	Run all the daemons that are active with the current flag,
 *	passing the argument to the function.
 */
do_daemons(flag)
register int flag;
{
    register struct delayed_action *dev;

    /*
     * Loop through the devil list
     */
    for (dev = d_list; dev < &d_list[MAXDAEMONS]; dev++)
	/*
	 * Executing each one, giving it the proper arguments
	 */
	if (dev->d_type == flag && dev->d_time == DAEMON)
	    (*dev->d_func)(dev->d_arg);
}

/*
 * fuse:
 *	Start a fuse to go off in a certain number of turns
 */
fuse(func, arg, time, type)
int (*func)(), arg, time, type;
{
    register struct delayed_action *wire;

    if ((wire = d_slot()) == NULL)
	return;
    wire->d_type = type;
    wire->d_func = func;
    wire->d_arg = arg;
    wire->d_time = time;
}

/*
 * lengthen:
 *	Increase the time until a fuse goes off
 */
lengthen(func, xtime)
int (*func)();
int xtime;
{
    register struct delayed_action *wire;

    if ((wire = find_slot(func)) == NULL)
	return;
    wire->d_time += xtime;
}

/*
 * extinguish:
 *	Put out a fuse
 */
extinguish(func)
int (*func)();
{
    register struct delayed_action *wire;

    if ((wire = find_slot(func)) == NULL)
	return;
    wire->d_type = EMPTY;
}

/*
 * do_fuses:
 *	Decrement counters and start needed fuses
 */
do_fuses(flag)
register int flag;
{
    register struct delayed_action *wire;

    /*
     * Step though the list
     */
    for (wire = d_list; wire < &d_list[MAXDAEMONS]; wire++)
	/*
	 * Decrementing counters and starting things we want.  We also need
	 * to remove the fuse from the list once it has gone off.
	 */
	if (flag == wire->d_type && wire->d_time > 0 && --wire->d_time == 0)
	{
	    wire->d_type = EMPTY;
	    (*wire->d_func)(wire->d_arg);
	}
}

#ifdef JEC_PORTABLE_SAVE
/* Save callback IDs, never pointers.  No change to daemon scheduling. */
#include "jec/save_portable.h"
static int (*const jec_saved_callbacks[])() = {
    come_down, doctor, land, nohaste, rollwand, runners, sight,
    stomach, swander, turn_see, unconfuse, unsee, visuals
};
int jec_get_daemons(struct jec_delayed_action out[JEC_MAX_DAEMONS])
{
    int i, j;
    for (i = 0; i < JEC_MAX_DAEMONS; i++) {
        out[i].type = d_list[i].d_type;
        out[i].arg = d_list[i].d_arg;
        out[i].time = d_list[i].d_time;
        out[i].callback = 0;
        if (d_list[i].d_type == EMPTY)
            continue;
        for (j = 0; j < (int)(sizeof jec_saved_callbacks / sizeof jec_saved_callbacks[0]); j++)
            if (d_list[i].d_func == jec_saved_callbacks[j]) {
                out[i].callback = j + 1;
                break;
            }
        if (!out[i].callback)
            return 0;
    }
    return 1;
}
int jec_set_daemons(const struct jec_delayed_action in[JEC_MAX_DAEMONS])
{
    int i, n = sizeof jec_saved_callbacks / sizeof jec_saved_callbacks[0];
    for (i = 0; i < JEC_MAX_DAEMONS; i++) {
        if ((in[i].type != EMPTY && in[i].type != BEFORE && in[i].type != AFTER)
            || in[i].callback < 0 || in[i].callback > n
            || (in[i].type != EMPTY && in[i].callback == 0)
            || (in[i].type == EMPTY && in[i].callback != 0)
            || in[i].time < -1 || in[i].time > 1000000)
            return 0;
    }
    for (i = 0; i < JEC_MAX_DAEMONS; i++) {
        d_list[i].d_type = in[i].type;
        d_list[i].d_func = in[i].callback ? jec_saved_callbacks[in[i].callback - 1] : NULL;
        d_list[i].d_arg = in[i].arg;
        d_list[i].d_time = in[i].time;
    }
    return 1;
}
#endif
