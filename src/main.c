/*
 * Exploring the dungeons of doom
 * Copyright (C) 1981 by Michael Toy, Ken Arnold, and Glenn Wichman
 * All rights reserved
 *
 * @(#)main.c	X.XX (Berkeley) XX/XX/XX
 */

#include <curses.h>
#include <signal.h>
#include <errno.h>
#ifndef _WIN32
#include <sys/wait.h>
#include <pwd.h>
#include <term.h>
#else
#include <process.h>
#endif
#include "rogue.h"
#include "jec/display_timing.h"
#include "jec/language.h"
#include "jec/unicode_text.h"
#ifdef _WIN32
#include "windows/rogue_windows_console.h"
#include "windows/rogue_windows.h"
#include "windows/rogue_windows_lifecycle.h"
#ifdef MASTER
#include "windows/rogue_windows_wizard.h"
#endif
#endif

/*
 * main:
 *	The main program, of course
 */
main(argc, argv, envp)
int argc;
char **argv;
char **envp;
{
    register char *env;
#ifndef _WIN32
    register struct passwd *pw;
#else
    char *win_text = NULL;
    char *win_arg = NULL;
    int win_menu;
    int seed_supplied = 0;
#endif
    register int lowtime;
#ifndef _WIN32
    int quit(), exit();
#else
    int quit();
#endif
#ifndef _WIN32
    char *getpass(), *crypt();
#endif

#ifdef _WIN32
    jec_win_console_prepare(); /* VT and Unicode console output before greeting. */
    jec_win_resize_direct_launch(); /* Also covers direct -d / -s invocations. */
#endif
    /* JEC 001 phase 2: select language before and after ROGUEOPTS. */
    jrogue_init_locale();
    jrogue_detect_language();
    jrogue_apply_language();

#ifndef DUMP
#ifndef _WIN32
    signal(SIGQUIT, exit);
#endif
    signal(SIGILL, exit);
#ifdef SIGTRAP
    signal(SIGTRAP, exit);
#endif
#ifdef SIGIOT
    signal(SIGIOT, exit);
#endif
#ifdef SIGEMT
    signal(SIGEMT, exit);
#endif
    signal(SIGFPE, exit);
#ifdef SIGBUS
    signal(SIGBUS, exit);
#endif
    signal(SIGSEGV, exit);
#ifdef SIGSYS
    signal(SIGSYS, exit);
#endif
#endif

#ifdef MASTER
    /*
     * Check to see if he is a wizard
     */
    if (argc >= 2 && argv[1][0] == '\0')
#ifdef _WIN32
	if ((env = jec_win_wizard_getpass("Wizard's password: ")) != NULL
	    && (env = jec_win_wizard_crypt(env, "mT")) != NULL
#else
	if ((env = getpass("Wizard's password: ")) != NULL
	    && (env = crypt(env, "mT")) != NULL
#endif
	    && strcmp(PASSWD, env) == 0)
	{
	    Wizard = TRUE;
	    Player.t_flags |= SEEMONST;
	    argv++;
	    argc--;
	}
#endif

    /*
     * get Home and options from environment
     */
#ifdef _WIN32
    win_text = jec_win_profile_utf8();
    if (win_text == NULL || *win_text == '\0') {
        fputs(JSTR("ユーザーフォルダを取得できませんでした。\n",
                   "Cannot determine the user profile directory.\n"), stderr);
        jec_win_free(win_text);
        my_exit(1);
    }
    strncpy(Home, win_text, MAXPATH - MAXSTR);
    jec_win_free(win_text); win_text = NULL;
#else
    if ((env = getenv("HOME")) != NULL)
	strncpy(Home, env, MAXPATH - MAXSTR);
    else if ((pw = getpwuid(getuid())) != NULL)
	strncpy(Home, pw->pw_dir, MAXPATH - MAXSTR);
#endif
    Home[MAXPATH - MAXSTR] = '\0';
    if (strlen(Home) >= MAXPATH - MAXSTR)
    {
	printf("%s", JSTR("ホームディレクトリ名が長すぎます。\n",
			    "Sorry, the name of your home directory is too long.\n"));
	exit(1);
    }
    strcat(Home, "/");

    strcpy(File_name, Home);
    strcat(File_name, "rogue53.save");

#ifdef _WIN32
    win_text = jec_win_env_utf8(L"ROGUEOPTS");
    env = win_text;
    if (env != NULL) parse_opts(env);
    jrogue_apply_language();
    jec_win_free(win_text); win_text = NULL;
    if (Whoami[0] == '\0') {
        size_t length;
        win_text = jec_win_username_utf8();
        if (win_text == NULL) {
            fputs(JSTR("プレイヤー名を取得できませんでした。\n",
                       "Cannot determine player name.\n"), stderr);
            my_exit(1);
        }
        length = jrogue_text_prefix(win_text, MAXSTR - 1);
        memcpy(Whoami, win_text, length);
        Whoami[length] = '\0';
        jec_win_free(win_text); win_text = NULL;
    }
#else
    if ((env = getenv("ROGUEOPTS")) != NULL)
	parse_opts(env);
    jrogue_apply_language();
    if (env == NULL || Whoami[0] == '\0')
	if ((pw = getpwuid(getuid())) == NULL)
	{
	    printf("%s", JSTR("プレイヤー名を取得できませんでした。\n",
			    "Say, who the hell are you?\n"));
	    exit(1);
	}
	else
	    strucpy(Whoami, pw->pw_name, strlen(pw->pw_name));
#endif

    lowtime = (int) time(NULL);
#ifdef _WIN32
    win_text = jec_win_env_utf8(L"SEED");
    env = win_text;
#else
    env = getenv("SEED");
#endif

    if (env)
	Seed = atoi(env);
    else
	Seed = 0;

#ifdef _WIN32
    seed_supplied = env != NULL;
    jec_win_free(win_text); win_text = NULL;
    env = NULL;
#endif
    if (Seed > 0)
	Dnum = Seed;
    else
#ifdef _WIN32
	Dnum = lowtime + _getpid();
#else
	Dnum = lowtime + getpid();
#endif
    Seed = Dnum;

    /*
     * check for print-score option
     */
    open_score();
    if (argc == 2)
	if (strcmp(argv[1], "-s") == 0)
	{
	    Noscore = TRUE;
	    score(0, -1, 0);
#ifdef _WIN32
            my_exit(0);
#else
	    exit(0);
#endif
	}
	else if (strcmp(argv[1], "-d") == 0)
	{
	    Dnum = rnd(100);	/* throw away some rnd()s to break patterns */
	    while (--Dnum > 0)
		rnd(100);
	    Purse = rnd(100) + 1;
	    Level = rnd(100) + 1;
	    initscr();
#ifdef _WIN32
            jec_win_console_enable_vt();
            jec_win_retry_direct_launch_resize();
#endif
	    getmaxyx(stdscr, LINES, COLS);
	    getltchars();
	    death(death_monst());
#ifdef _WIN32
            my_exit(0);
#else
	    exit(0);
#endif
	}

#ifdef _WIN32
    /* A save dropped onto the EXE is supplied as UTF-16 on Windows. */
    jec_win_resize_direct_launch();
    if (argc == 1) {
        win_menu = jec_win_select_saved_game(File_name, &win_arg);
        if (win_menu < 0) { jec_win_console_restore(); exit(0); }
    } else if (argc == 2) {
        win_arg = jec_win_arg_utf8(1);
        if (!win_arg) { my_exit(1); }
    }
#endif
    init_check();			/* check for legal startup */
#ifdef _WIN32
    if (win_arg != NULL) {
        if (!restore(win_arg, envp)) my_exit(1);
    }
#else
    if (argc == 2)
	if (!restore(argv[1], envp))	/* Note: restore will never return */
	    my_exit(1);
#endif
#ifdef MASTER
#ifdef _WIN32
    if (Wizard || seed_supplied)
#else
    if (Wizard || env)
#endif
#else
#ifdef _WIN32
    if (seed_supplied)
#else
    if (env)
#endif
#endif
    {
        char welcome[2 * MAXSTR + 160];
        char suffix[128];
        const char *prefix = JSTR("やあ、", "Hello ");
        snprintf(suffix, sizeof suffix,
                 JSTR("。#%dのダンジョンへようこそ・・・",
                      ", welcome to dungeon #%d\n"), Dnum);
        snprintf(welcome, sizeof welcome, "%s", prefix);
        /* Keep the complete 5.4.5 wording; shorten only the displayed
         * player name if the full greeting would overflow 80 columns. */
        jrogue_text_append_labeled(welcome, sizeof welcome, NUMCOLS - 1,
                                   "", Whoami, suffix);
        fputs(welcome, stdout);
    }
    else
    {
        char welcome[2 * MAXSTR + 160];
        const char *prefix = JSTR("やあ、", "Hello ");
        const char *suffix = JSTR(
            "。 ダンジョンを掘っている間、ちょっと待っててね...",
            ", just a moment while I dig the dungeon...\n");
        snprintf(welcome, sizeof welcome, "%s", prefix);
        jrogue_text_append_labeled(welcome, sizeof welcome, NUMCOLS - 1,
                                   "", Whoami, suffix);
        fputs(welcome, stdout);
    }
    fflush(stdout);
    /* Keep the original greeting legible before curses switches screens.
     * Match the established one-second startup notice in other JEC ports. */
    jec_notice_pause();

    initscr();				/* Start up cursor package */
#ifdef _WIN32
    jec_win_console_enable_vt();
    jec_win_retry_direct_launch_resize();
#endif
    getmaxyx(stdscr, LINES, COLS);
    init_probs();			/* Set up prob tables for objects */
    init_player();			/* Set up initial Player stats */
    init_names();			/* Set up names of scrolls */
    init_colors();			/* Set up colors of potions */
    init_stones();			/* Set up stone settings of rings */
    init_materials();			/* Set up materials of wands */
    setup();

    /*
     * The screen must be at least NUMLINES x NUMCOLS
     */
    if (LINES < NUMLINES || COLS < NUMCOLS)
    {
	printf(JSTR("\nごめん！ 画面の大きさは最低 %dx%d なんだ。\n", "\Sorry, the screen must be at least %dx%d\n"), NUMLINES, NUMCOLS);
	endwin();
	my_exit(1);
    }

    /*
     * Set up windows
     */
    Hw = newwin(LINES, COLS, 0, 0);
#ifdef MASTER
    Noscore = Wizard;
#endif
    new_level();			/* Draw current level */
    /*
     * Start up daemons and fuses
     */
    start_daemon(runners, 0, AFTER);
    start_daemon(doctor, 0, AFTER);
    fuse(swander, 0, WANDERTIME, AFTER);
    start_daemon(stomach, 0, AFTER);
    playit();
}

/*
 * endit:
 *	Exit the program abnormally.
 */
endit(sig)
int sig;
{
    fatal(JSTR("それでは、またね。\n", "Okay, bye bye!\n"));
}

/*
 * fatal:
 *	Exit the program, printing a message.
 */
fatal(s)
char *s;
{
    /* Do not leave the only error message in the alternate screen. */
    if (stdscr != NULL && !isendwin()) endwin();
#ifdef _WIN32
    jec_win_console_restore_cursor();
#endif
    fputs(s, stderr);
    fflush(stderr);
    my_exit(0);
}

/*
 * rnd:
 *	Pick a very random number.
 */
rnd(range)
register int range;
{
    return range == 0 ? 0 : abs((int) RN) % range;
}

/*
 * roll:
 *	Roll a number of dice
 */
roll(number, sides)
register int number, sides;
{
    register int dtotal = 0;

    while (number--)
	dtotal += rnd(sides)+1;
    return dtotal;
}

/*
 * playit:
 *	The main loop of the program.  Loop until the game is over,
 *	refreshing things and looking at the proper times.
 */
playit()
{
    register char *opts;

    /*
     * set up defaults for slow terminals
     */

#ifndef _WIN32
    if (baudrate() <= 1200)
    {
	Terse = TRUE;
	Jump = TRUE;
	See_floor = FALSE;
    }
    if (tigetstr("el") == NULL)
	Inv_type = INV_CLEAR;
#endif

    /*
     * parse environment declaration of options
     */
#ifdef _WIN32
    opts = jec_win_env_utf8(L"ROGUEOPTS");
#else
    opts = getenv("ROGUEOPTS");
#endif
    if (opts != NULL) parse_opts(opts);
#ifdef _WIN32
    jec_win_free(opts);
#endif
    jrogue_apply_language();  /* Keep default fruit in sync after re-parsing. */

    Oldpos = Hero;
    Oldrp = roomin(&Hero);
    while (Playing)
	command();			/* Command execution */
    endit();
}

/*
 * quit:
 *	Have player make certain, then exit.
 */
quit(sig)
int sig;
{
    register int oy, ox;

    /*
     * Reset the signal in case we got here via an interrupt
     */
    if (!Q_comm)
	Mpos = 0;
    getyx(curscr, oy, ox);
    msg(JSTR("本当に終了してよいのですか？ y/n ", "really quit?"));
    if (readchar() == 'y')
    {
	signal(SIGINT, leave);
	clear();
	mvprintw(LINES - 2, 0, JSTR("所持金は＄%d", "You quit with %d gold pieces"), Purse);
	jec_acknowledge_final_screen(FALSE);
	score(Purse, 1, 0);
	my_exit(0);
    }
    else
    {
	move(0, 0);
	clrtoeol();
	status();
	move(oy, ox);
	refresh();
	Mpos = 0;
	Count = 0;
	To_death = FALSE;
    }
}

/*
 * leave:
 *	Leave quickly, but curteously
 */
leave(sig)
int sig;
{
    static char buf[BUFSIZ];

    setbuf(stdout, buf);	/* throw away pending output */
    if (stdscr != NULL && !isendwin())
    {
#ifndef _WIN32
	mvcur(0, COLS - 1, LINES - 1, 0);
#endif
	endwin();
    }
#ifdef _WIN32
    jec_win_console_restore_cursor();
#endif
    putchar('\n');
    my_exit(0);
}

/*
 * shell:
 *	Let them escape for a while
 */
shell()
{
#ifndef _WIN32
    register int pid;
    register char *sh;
    extern int (*tstp_handler)();
    int ret_status;
#endif

    /*
     * Set the terminal back to original mode
     */
    move(LINES-1, 0);
    refresh();
    endwin();
#ifdef TIOCGLTC
    Ltc.t_dsuspc = Orig_dsusp;
    ioctl(1, TIOCSLTC, &Ltc);
#endif
    putchar('\n');
#ifdef SIGTSTP
    signal(SIGTSTP, tstp_handler == (int (*)()) SIG_IGN ? SIG_IGN : SIG_DFL);
#endif
    In_shell = TRUE;
    After = FALSE;
#ifndef _WIN32
    sh = getenv("SHELL");
#endif
    fflush(stdout);
    /*
     * Fork and do a shell
     */
#ifdef _WIN32
    /* A child cmd.exe inherits this console, not a new window. The parent
     * continues only after the shell exits. */
    jec_win_console_restore();
    if (jec_win_shell_escape() < 0)
        fputs(JSTR("シェルを起動できません。\n", "Could not start shell.\n"), stderr);
    jec_win_console_prepare();
    jec_win_console_enable_vt();
    printf("%s", JSTR("\n［リターンを押してください］",
                       "\n[Press return to continue]"));
    fflush(stdout);
    In_shell = FALSE;
    wait_for('\n');
    reset_prog_mode();
    noecho();
    crmode();
    clearok(stdscr, TRUE);
    clearok(curscr, TRUE);
    touchwin(stdscr);
    refresh();
    jec_win_console_restore_cursor();
#else
    if ((pid = fork()) < 0)
	perror(JSTR("シェルを起動できません", "No shelly"));
    if (pid == 0)
    {
	close(Fd);
#ifdef SIGXFSZ
	signal(SIGXFSZ, SIG_DFL);
#endif
	signal(SIGINT, SIG_DFL);
	execl(sh == NULL ? "/bin/sh" : sh, "shell", "-i", (char *) 0);
	perror(JSTR("シェルを起動できません", "No shelly"));
	exit(-1);
    }
    else
    {
	signal(SIGINT, SIG_IGN);
	signal(SIGQUIT, SIG_IGN);
	while (pid > 0 && waitpid(pid, &ret_status, 0) != pid
	    && errno != ECHILD)
	    continue;
#ifdef notdef
	signal(SIGINT, quit);
#else
	signal(SIGINT, SIG_IGN);
#endif
	signal(SIGQUIT, endit);
#ifdef SIGTSTP
	signal(SIGTSTP, tstp_handler);
#endif
	printf("%s", JSTR("\n［リターンを押してください］",
			  "\n[Press return to continue]"));
	fflush(stdout);
	noecho();
	crmode();
#ifdef TIOCGLTC
	Ltc.t_dsuspc = Ltc.t_suspc;
	ioctl(1, TIOCSLTC, &Ltc);
#endif
	In_shell = FALSE;
	wait_for('\n');
	clearok(stdscr, TRUE);
    }
#endif /* _WIN32 */
}

/*
 * my_exit:
 *	Leave the process properly
 */
my_exit(st)
int st;
{
#ifdef TIOCGLTC
    if (Got_ltc)
    {
	Ltc.t_dsuspc = Orig_dsusp;
	ioctl(1, TIOCSLTC, &Ltc);
    }
#endif
#ifdef _WIN32
    /* score() may already have endwin()'d and freed its windows.  Never
     * dereference PDCurses' old stdscr/curscr pointers here.  The original
     * exit paths own their endwin() calls; this hook restores Win32 only. */
    jec_win_console_restore_cursor();
    /* Keep UTF-8 output active until the direct-launch prompt is printed. */
    jec_win_wait_before_exit();
    jec_win_console_restore();
#endif
    exit(st);
}
