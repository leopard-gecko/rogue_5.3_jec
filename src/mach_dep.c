/*
 * Various installation dependent routines
 *
 * @(#)mach_dep.c	X.XX (Berkeley) XX/XX/XX
 */

/*
 * The various tuneable defines are:
 *
 *	SCOREFILE	Where/if the score file should live.
 *	ALLSCORES	Score file is top ten scores, not top ten
 *			players.  This is only useful when only a few
 *			people will be playing; otherwise the score file
 *			gets hogged by just a few people.
 *	NUMSCORES	Number of scores in the score file (default 10).
 *	NUMNAME		String version of NUMSCORES (first character
 *			should be capitalized) (default "Ten").
 *	MAXLOAD		What (if any) the maximum load average should be
 *			when people are playing.  Since it is divided
 *			by 10, to specify a load limit of 4.0, MAXLOAD
 *			should be "40".
 *	MAXUSERS	What (if any) the maximum user count should be
 *			when people are playing.  If defined, then
 *		UCOUNT		Should it use it's own routine to count
 *				users?
 *		UTMP		If so, where does the user list hide?
 *	CHECKTIME	How often/if it should check during the game
 *			for high load average.
 */

#include <curses.h>
#include "extern.h"
#include "jec/language.h"
#include <signal.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <string.h>
#ifdef _WIN32
#include "windows/rogue_windows_storage.h"
#endif

#ifdef SCOREFILE

#define LOCKFILE	"/tmp/.fredlock"
static char *Lockfile = LOCKFILE;
static int Sc_held;		/* the score file itself is locked */
static int Sc_busy;		/* another game keeps it locked */
static int Sc_tried;		/* hold_sc() has tried to lock it */

#endif

#ifndef NUMSCORES
#define NUMSCORES	10
#define NUMNAME		"Ten"
#endif

unsigned int numscores = NUMSCORES;
char *Numname = NUMNAME;

#ifdef ALLSCORES
bool Allscore = TRUE;
#else
bool Allscore = FALSE;
#endif

#ifdef CHECKTIME
static int Num_checks;		/* times we've gone over in checkout() */
#endif
int (*tstp_handler)();		/* what a stop is to do while the game is on the screen */

/*
 * init_check:
 *	Check out too see if it is proper to play the game now
 */
init_check()
{
#if defined(MAXLOAD) || defined(MAXUSERS)
    if (too_much())
    {
	printf(JSTR("%sさん、現在システムが混雑しています。\n",
                    "Sorry, %s, but the system is too loaded now.\n"), Whoami);
	if (jrogue_lang_is_japanese)
            printf("後ほどお試しください。それまで%sでもどうぞ。\n", Fruit);
        else
            printf("Try again later.  Meanwhile, why not enjoy a%s %s?\n",
                   vowelstr(Fruit), Fruit);
	if (author())
	    printf("%s", JSTR("ただし、特別に続行することもできます。\n",
			    "However, since you're a good guy, it's up to you\n"));
	else
	    exit(1);
    }
#endif
}

/*
 * The original 5.3 game expects make install to create the score file.
 * JEC runs from a user-owned directory instead, so safely prepare a fresh
 * private score file at the first launch.  Existing score data is untouched.
 * Do not follow links, replace unusual files, or create as an elevated uid.
 */
#if defined(SCOREFILE) && !defined(_WIN32)
#ifndef O_NOFOLLOW
#define O_NOFOLLOW 0  /* inode verification below still checks path races */
#endif
#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif
/* Keep the 5.3 original's distinct warning when the score file has more
 * than one hard-link name.  This flag describes only a diagnostic reason;
 * the existing no-follow, type, ownership and inode checks remain intact. */
static int
jec_score_open_existing(int *multiple_names)
{
    struct stat before, after;
    int fd;

    *multiple_names = FALSE;
    if (lstat(SCOREFILE, &before) < 0)
        return -1;
    /* JEC scores are private to the current user, not a shared setuid
     * installation.  Reject foreign-owned or group/world-writable files
     * before obtaining a writable descriptor.  The existing error path
     * reports the failure without changing or replacing the file. */
    if (!S_ISREG(before.st_mode) || before.st_nlink != 1 ||
        before.st_uid != getuid() || (before.st_mode & 022) != 0) {
        if (S_ISREG(before.st_mode) && before.st_nlink != 1)
            *multiple_names = TRUE;
        errno = EPERM;
        return -1;
    }
    fd = open(SCOREFILE, O_RDWR | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0)
        return -1;
    if (fstat(fd, &after) < 0) {
        close(fd);
        errno = EPERM;
        return -1;
    }
    if (!S_ISREG(after.st_mode) || after.st_nlink != 1 ||
        after.st_uid != getuid() || (after.st_mode & 022) != 0 ||
        before.st_dev != after.st_dev || before.st_ino != after.st_ino) {
        if (S_ISREG(after.st_mode) && after.st_nlink != 1)
            *multiple_names = TRUE;
        close(fd);
        errno = EPERM;
        return -1;
    }
    return fd;
}

static int
jec_score_create_private(void)
{
    struct stat st;
    int fd;

    /* A setuid/setgid executable must not create a user-path file while
     * it has elevated privileges.  Keep the original privilege drop below. */
    if (geteuid() != getuid() || getegid() != getgid()) {
        errno = EPERM;
        return -1;
    }
    fd = open(SCOREFILE,
        O_RDWR | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0)
        return -1;
    if (fstat(fd, &st) < 0 || !S_ISREG(st.st_mode) ||
        st.st_nlink != 1 || st.st_uid != getuid()) {
        close(fd);
        errno = EPERM;
        return -1;
    }
    return fd;
}
#endif

/*
 * open_score:
 *     Open (or safely create) the optional score file; then drop IDs.
 *     Never prevent the game itself from running if the file is unusable.
 */
open_score()
{
    register int i;
#ifdef SCOREFILE
#ifndef _WIN32
    int create_errno;
#endif
    int multiple_names = FALSE;
#endif

#ifndef _WIN32
    while ((i = open("/dev/null", O_RDWR)) >= 0 && i < 3)
        continue;
    if (i >= 3)
        close(i);
#else
    (void)i;
#endif
#ifdef SCOREFILE
#ifdef _WIN32
    /* No Unix uid/inode emulation: CreateFileW opens a private-user file,
     * rejects reparse points / hard links, and creates with CREATE_NEW. */
    Fd = jec_win_score_open(SCOREFILE, &multiple_names);
#else
    Fd = jec_score_open_existing(&multiple_names);
    if (Fd < 0 && errno == ENOENT) {
        Fd = jec_score_create_private();
        create_errno = errno;
        /* Another instance may have won the exclusive creation race. */
        if (Fd < 0 && create_errno == EEXIST)
            Fd = jec_score_open_existing(&multiple_names);
    }
#endif
    if (Fd < 0) {
        if (multiple_names)
            fprintf(stderr, JSTR(
                "rogue: %s には複数の名前があります。スコアは記録されません。\n",
                "rogue: %s has more than one name; no scores are kept\n"),
                SCOREFILE);
        else if (jrogue_lang_is_japanese)
            fprintf(stderr, "スコアファイル（%s）を開けません：%s\n", SCOREFILE, strerror(errno));
        else
            perror(SCOREFILE);
        Fd = -1;
    }
#else
    Fd = -1;
#endif
#ifndef _WIN32
    if ((setregid(getgid(), getgid()) < 0 || setreuid(getuid(), getuid()) < 0)
        && (getegid() != getgid() || geteuid() != getuid()))
    {
        if (jrogue_lang_is_japanese)
            fprintf(stderr, "rogue: 権限を変更できません：%s\n", strerror(errno));
        else
            perror("rogue");
        exit(1);
    }
    setuid(getuid());
    setgid(getgid());
#endif /* _WIN32 */
}

/*
 * setup:
 *	Get starting setup for all games
 */
setup()
{
    int quit(), endit(), tstp();
#ifndef _WIN32
    struct sigaction jec_terminate;
#endif
#ifdef CHECKTIME
    int checkout();
    sigset_t set;
#endif

    sprintf(Prbuf, "%d", LINES);
#ifdef _WIN32
    _putenv_s("LINES", Prbuf);
#else
    setenv("LINES", Prbuf, 1);
#endif
    sprintf(Prbuf, "%d", COLS);
#ifdef _WIN32
    _putenv_s("COLUMNS", Prbuf);
#else
    setenv("COLUMNS", Prbuf, 1);
#endif
#ifdef NCURSES_VERSION
    resizeterm(LINES, COLS);
#endif

#ifdef _WIN32
    /* Windows has no POSIX sigaction/SIGHUP/SIGQUIT.  The Windows console
     * close event and terminal lifecycle are handled in the next phase. */
    signal(SIGTERM, auto_save);
    signal(SIGINT, SIG_IGN);
#else
    /* An interrupted tty read must return EINTR: the handler only sets
     * an atomic flag and readchar() restores the terminal before exit. */
    memset(&jec_terminate, 0, sizeof(jec_terminate));
    sigemptyset(&jec_terminate.sa_mask);
    jec_terminate.sa_handler = auto_save;
    jec_terminate.sa_flags = 0;
    sigaction(SIGHUP, &jec_terminate, NULL);
#ifndef DUMP
    sigaction(SIGTERM, &jec_terminate, NULL);
    signal(SIGILL, auto_save);
    signal(SIGTRAP, auto_save);
    signal(SIGIOT, auto_save);
#ifdef SIGEMT
    signal(SIGEMT, auto_save);
#endif
    signal(SIGFPE, auto_save);
    signal(SIGBUS, auto_save);
    signal(SIGSEGV, auto_save);
    signal(SIGSYS, auto_save);
#endif

#ifdef notdef
    signal(SIGINT, quit);
#else
    signal(SIGINT, SIG_IGN);
#endif
#ifndef DUMP
    signal(SIGQUIT, endit);
#endif
#ifdef SIGXFSZ
    signal(SIGXFSZ, SIG_IGN);
#endif
#ifdef CHECKTIME
    signal(SIGALRM, checkout);
    sigemptyset(&set);
    sigaddset(&set, SIGALRM);
    sigprocmask(SIG_UNBLOCK, &set, (sigset_t *) NULL);
    alarm(CHECKTIME * 60);
    Num_checks = 0;
#endif
#ifdef SIGTSTP
    tstp_handler = signal(SIGTSTP, SIG_IGN);
    signal(SIGTSTP, tstp_handler);
#endif
#endif /* !_WIN32 */
    crmode();				/* Cbreak mode */
    noecho();				/* Echo off */
#ifdef TIOCGLTC
    getltchars();			/* get the local tty chars */
#endif
}

/*
 * getltchars:
 *	Get the local tty chars for later use
 */
getltchars()
{
#ifdef TIOCGLTC
    ioctl(1, TIOCGLTC, &Ltc);
    Got_ltc = TRUE;
    Orig_dsusp = Ltc.t_dsuspc;
    Ltc.t_dsuspc = Ltc.t_suspc;
    ioctl(1, TIOCSLTC, &Ltc);
#endif
}

/*
 * start_score:
 *	Start the scoring sequence
 */
start_score()
{
#ifdef CHECKTIME
    signal(SIGALRM, SIG_IGN);
#endif
}

/*
 * is_symlink:
 *	See if the file has a symbolic link
 */
is_symlink(sp)
char *sp;
{
#ifdef S_IFLNK
    struct stat sbuf2;

    if (lstat(sp, &sbuf2) < 0)
	return FALSE;
    else
	return ((sbuf2.st_mode & S_IFMT) != S_IFREG);
#else
    return FALSE;
#endif
}

#if defined(MAXLOAD) || defined(MAXUSERS)
/*
 * too_much:
 *	See if the system is being used too much for this game
 */
too_much()
{
#ifdef MAXLOAD
    double avec[3];
#else
    register int cnt;
#endif

#ifdef MAXLOAD
    loadav(avec);
    if (avec[1] > (MAXLOAD / 10.0))
	return TRUE;
#endif
#ifdef MAXUSERS
    if (ucount() > MAXUSERS)
	return TRUE;
#endif
    return FALSE;
}

/*
 * author:
 *	See if a user is an author of the program
 */
author()
{
#ifdef MASTER
    if (Wizard)
	return TRUE;
#endif
    switch (getuid())
    {
	case -1:
	    return TRUE;
	default:
	    return FALSE;
    }
}
#endif

#ifdef CHECKTIME
/*
 * checkout:
 *	Check each CHECKTIME seconds to see if the load is too high
 */
checkout()
{
    char *msgs[] = {
        JSTR("システム負荷が高いため、あと%0.1f分以内に終了してください。",
             "The load is too high to be playing.  Please leave in %0.1f minutes"),
        JSTR("ゲームを保存してください。残り%0.1f分です。",
             "Please save your game.  You have %0.1f minutes"),
        JSTR("最後の警告です。残り%0.1f分以内に終了してください。",
             "Last warning.  You have %0.1f minutes to leave"),
    };
    int checktime, n;
    sigset_t set;

    signal(SIGALRM, checkout);
    sigemptyset(&set);
    sigaddset(&set, SIGALRM);
    sigprocmask(SIG_UNBLOCK, &set, (sigset_t *) NULL);
    if (too_much())
    {
	if (author())
	{
	    n = Num_checks = 1;
	    chmsg(JSTR("システム負荷が高くなっています。", "The load is rather high, O exaulted one"));
	}
	else if ((n = ++Num_checks) > 3)
	    fatal(JSTR("時間切れのため終了します。\n", "Sorry.  You took too long.  You are dead\n"));
	checktime = (CHECKTIME * 60) / n;
	alarm(checktime);
	chmsg(msgs[n - 1], ((double) checktime / 60.0));
    }
    else
    {
	if (Num_checks)
	{
	    Num_checks = 0;
	    chmsg(JSTR("システム負荷が下がりました。ゲームを続けられます。",
		   "The load has dropped back down.  You have a reprieve"));
	}
	alarm(CHECKTIME * 60);
    }
}

/*
 * chmsg:
 *	checkout()'s version of msg.  If we are in the middle of a
 *	shell, do a printf instead of a msg to avoid the refresh.
 */
/* VARARGS1 */
chmsg(fmt, arg)
char *fmt;
double arg;
{
    if (!In_shell)
	msg(fmt, arg);
    else
    {
	printf(fmt, arg);
	putchar('\n');
	fflush(stdout);
    }
}
#endif

#ifdef MAXLOAD
/*
 * loadav:
 *	Get the load average from the system, which calls it
 *	getloadavg() now
 */
loadav(avg)
register double *avg;
{
    if (getloadavg(avg, 3) < 3)
    {
	avg[0] = 0.0;
	avg[1] = 0.0;
	avg[2] = 0.0;
    }
}
#endif

#ifdef UCOUNT
/*
 * ucount:
 *	Count number of users on the system
 */
#include <utmp.h>

struct utmp buf;

ucount()
{
    register struct utmp *up;
    register FILE *utmp;
    register int count;

    if ((utmp = fopen(UTMP, "r")) == NULL)
	return 0;

    up = &buf;
    count = 0;

    while (fread(up, 1, sizeof (*up), utmp) > 0)
#ifdef USER_PROCESS
	if (buf.ut_type != USER_PROCESS)
	    continue;
	else
#endif
	if (buf.ut_name[0] != '\0')
	    count++;
    fclose(utmp);
    return count;
}
#endif

#if defined(MAXUSERS) && !defined(UCOUNT)
/*
 * ucount:
 *	Count number of users on the system, from the system's own
 *	record of them
 */
#include <utmpx.h>

ucount()
{
    register struct utmpx *up;
    register int count;

    count = 0;
    setutxent();
    while ((up = getutxent()) != NULL)
	if (up->ut_type == USER_PROCESS)
	    count++;
    endutxent();
    return count;
}
#endif

/*
 * hold_sc:
 *	Lock the score file itself.  The lock goes when the file is
 *	closed.  Return TRUE if the file could be locked.
 */
hold_sc()
{
#ifdef SCOREFILE
    register int cnt;

    if (Sc_tried)
        return Sc_held;
    Sc_tried = TRUE;
#ifdef _WIN32
    /* Lock the score file, not a fixed global /tmp lock path. */
    return (Sc_held = jec_win_score_lock(Fd));
#else
    lseek(Fd, 0L, 0);
    for (cnt = 0; lockf(Fd, F_TLOCK, 0L) < 0; cnt++)
    {
	if (cnt == 5 || (errno != EAGAIN && errno != EACCES))
	{
	    Sc_busy = (errno == EAGAIN || errno == EACCES);
	    return (Sc_held = FALSE);
	}
	sleep(1);
    }
    return (Sc_held = TRUE);
#endif /* _WIN32 */
#endif
}

/*
 * reset_sc:
 *	Forget what a restored game says about the scores and the lock
 */
reset_sc()
{
    numscores = NUMSCORES;
    Numname = NUMNAME;
#ifdef ALLSCORES
    Allscore = TRUE;
#else
    Allscore = FALSE;
#endif
#ifdef SCOREFILE
    Lockfile = LOCKFILE;
    Sc_held = Sc_busy = Sc_tried = FALSE;
#endif
}

/*
 * lock_sc:
 *	lock the score file.  If it takes too long, ask the user if
 *	they care to wait.  Return TRUE if the lock is successful.
 */
lock_sc()
{
#ifdef SCOREFILE
    register int cnt;
    static struct stat sbuf;
    time_t time();

    if (hold_sc())
        return TRUE;
#ifdef _WIN32
    /* No stale lockfile fallback: the actual file handle owns the lock. */
    return FALSE;
#else
    if (Sc_busy)
        return FALSE;
over:
    close(8);	/* just in case there are no files left */
    if (open(Lockfile, O_WRONLY|O_CREAT|O_EXCL, 0000) >= 0)
	return TRUE;
    for (cnt = 0; cnt < 5; cnt++)
    {
	sleep(1);
	if (open(Lockfile, O_WRONLY|O_CREAT|O_EXCL, 0000) >= 0)
	    return TRUE;
    }
    if (lstat(Lockfile, &sbuf) < 0)
    {
	if (open(Lockfile, O_WRONLY|O_CREAT|O_EXCL, 0000) >= 0
	    || lstat(Lockfile, &sbuf) < 0)
		return TRUE;
    }
    if (time(NULL) - sbuf.st_mtime > 10 || sbuf.st_mtime - time(NULL) > 10)
    {
	if (unlink(Lockfile) < 0)
	    return FALSE;
	goto over;
    }
    else
    {
	printf("%s", JSTR("スコアファイルが使用中です。もう少し待ちますか？\n",
			    "The score file is very busy.  Do you want to wait longer\n"));
	if (!jrogue_lang_is_japanese)
            printf("for it to become free so your score can get posted?\n");
	printf("%s", JSTR("待つ場合は \"y\" を入力してください。\n",
			    "If so, type \"y\"\n"));
	if (fgets(Prbuf, MAXSTR, stdin) != NULL && Prbuf[0] == 'y')
	    for (;;)
	    {
		if (open(Lockfile, O_WRONLY|O_CREAT|O_EXCL, 0000) >= 0)
		    return TRUE;
		if (lstat(Lockfile, &sbuf) < 0)
		{
		    if (open(Lockfile, O_WRONLY|O_CREAT|O_EXCL, 0000) >= 0
			|| lstat(Lockfile, &sbuf) < 0)
			    return TRUE;
		}
		if (time(NULL) - sbuf.st_mtime > 10 || sbuf.st_mtime - time(NULL) > 10)
		{
		    if (unlink(Lockfile) < 0)
			return FALSE;
		}
		sleep(1);
	    }
	else
	    return FALSE;
    }
#endif /* _WIN32 */
#endif
}

/*
 * unlock_sc:
 *	Unlock the score file
 */
unlock_sc()
{
#ifdef SCOREFILE
#ifdef _WIN32
    if (Sc_held)
        jec_win_score_unlock(Fd);
    Sc_held = Sc_tried = Sc_busy = FALSE;
#else
    if (!Sc_held)
        unlink(Lockfile);
#endif
#endif
}

/*
 * flush_type:
 *	Flush typeahead for traps, etc.
 */
flush_type()
{
    crmode();
}
