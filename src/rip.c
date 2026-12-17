/*
 * File for the fun ends
 * Death or a total win
 *
 * @(#)rip.c	X.XX (Berkeley) XX/XX/XX
 */

#include <curses.h>
#include <time.h>
#include <signal.h>
#include <sys/types.h>
#ifndef _WIN32
#include <sys/resource.h>
#include <pwd.h>
#else
#include <io.h>
#include "windows/rogue_windows_storage.h"
#include "windows/rogue_windows_console.h"
#endif
#include <ctype.h>
#ifndef _WIN32
#include <term.h>
#endif
#include <stdlib.h>
#include "rogue.h"

#include <fcntl.h>
#include <string.h>
#include "jec/language.h"
#include "jec/unicode_text.h"

/* Score display only: preserve every valid UTF-8 scalar, including emoji.
 * Windows wchar_t has only 16 bits, so mbrtowc() cannot be used as the
 * validator for supplementary-plane characters. Never change SCORE on disk. */
static size_t
jec_score_utf8_scalar(const unsigned char *s, size_t left, unsigned int *cp)
{
    unsigned int value, lower;
    size_t count, i;
    if (!left) return 0;
    if (s[0] < 0x80) { *cp = s[0]; return 1; }
    if (s[0] >= 0xc2 && s[0] <= 0xdf)
        { count = 2; value = s[0] & 0x1fU; lower = 0x80U; }
    else if (s[0] >= 0xe0 && s[0] <= 0xef)
        { count = 3; value = s[0] & 0x0fU; lower = 0x800U; }
    else if (s[0] >= 0xf0 && s[0] <= 0xf4)
        { count = 4; value = s[0] & 0x07U; lower = 0x10000U; }
    else return 0;
    if (left < count) return 0;
    for (i = 1; i < count; ++i)
    {
        if ((s[i] & 0xc0U) != 0x80U) return 0;
        value = (value << 6) | (s[i] & 0x3fU);
    }
    if (value < lower || (value >= 0xd800U && value <= 0xdfffU) ||
        value > 0x10ffffU)
        return 0;
    *cp = value;
    return count;
}

static void
jec_score_display_name(const char *src, char *out, size_t size)
{
    size_t inpos = 0, used = 0, len;
    const unsigned char *bytes = (const unsigned char *)src;
    if (size == 0) return;
    len = strnlen(src, MAXSTR);
    while (inpos < len)
    {
        unsigned int cp = 0;
        size_t n = jec_score_utf8_scalar(bytes + inpos, len - inpos, &cp);
        if (!n || cp < 0x20U || cp == 0x7fU)
        {
            if (used + 1 >= size) break;
            out[used++] = '?';
            inpos += n ? n : 1;
        }
        else
        {
            if (n > size - used - 1) break;
            memcpy(out + used, src + inpos, n);
            used += n;
            inpos += n;
        }
    }
    out[used] = '\0';
}

static int sc_lock = -1;		/* the scores are locked: 1, or cannot be: 0 */
/* JEC: one acknowledgement on the visible final screen, before endwin(). */
static int final_screen_acknowledged = FALSE;

/* For 'preserve_list', place the prompt on a new line without covering
 * the last valuation entry.  Otherwise use the fixed last screen line. */
void
jec_acknowledge_final_screen(preserve_list)
int preserve_list;
{
    int ch, row, col;
#ifdef MASTER
    if (Wizard)
        return;                 /* Keep the original wizard score dialogue. */
#endif
    if (preserve_list)
    {
        getyx(stdscr, row, col);
        if (row >= LINES - 1)
        {
            /* Make room for the prompt rather than overwrite the last
             * inventory entry or the total gold amount. */
            scroll(stdscr);
            row = LINES - 1;
        }
        else
            row++;
        move(row, 0);
    }
    else
        move(LINES - 1, 0);
    addstr(JSTR("［リターンを押してください］", "[Press return to continue]"));
    clrtoeol();
    refresh();
    do {
        ch = getch();
    } while (ch != '\n' && ch != '\r' && ch != KEY_ENTER && ch != ERR);
    final_screen_acknowledged = TRUE;
}


static char *Rip[] = {
"                       __________\n",
"                      /          \\\n",
"                     /    REST    \\\n",
"                    /      IN      \\\n",
"                   /     PEACE      \\\n",
"                  /                  \\\n",
"                  |                  |\n",
"                  |                  |\n",
"                  |   killed by a    |\n",
"                  |                  |\n",
"                  |       1980       |\n",
"                 *|     *  *  *      | *\n",
"         ________)/\\\\_//(\\/(/\\)/\\//\\/|_)_______\n",
    0
};

/* The Japanese outline has precisely the same slashes and bars as the
 * original English artwork; the English inscriptions are left blank. */
static char *Rip_ja[] = {
"                       __________\n",
"                      /          \\\n",
"                     /            \\\n",
"                    /              \\\n",
"                   /                \\\n",
"                  /                  \\\n",
"                  |                  |\n",
"                  |                  |\n",
"                  |                  |\n",
"                  |                  |\n",
"                  |       1980       |\n",
"                 *|     *  *  *      | *\n",
"         ________)/\\\\_//(\\/(/\\)/\\//\\/|_)_______\n",
    0
};

/*
 * score:
 *	Figure score and post it.
 */
/* VARARGS2 */
score(amount, flags, monst)
int amount;
int flags;
char monst;
{
    register SCORE *scp;
    register int i;
    register SCORE *sc2;
    register SCORE *top_ten, *endp;
    extern int (*tstp_handler)();
    register FILE *outf;
    register char *why = NULL;
#ifdef MASTER
    int prflags = 0;
#endif
    int uid;
    char *reason[] = {
	JSTR("により死す", "killed"),
	JSTR("逃亡す", "quit"),
	JSTR("完全勝利者", "A total winner"),
	JSTR("により死す", "killed with Amulet")
    };

    start_score();

    if (flags >= 0)
    {
	endwin();
#ifdef TIOCGLTC
	Ltc.t_dsuspc = Orig_dsusp;
	ioctl(1, TIOCSLTC, &Ltc);
#endif
	/*
	 * free up space to "guarantee" there is space for the top_ten
	 */
	delwin(stdscr);
	delwin(curscr);
	if (Hw != NULL)
	    delwin(Hw);
    }

    /* Score persistence is optional: failure to create/open the file must
     * not prevent a player from seeing the final scoreboard or exit prompt.
     * The in-memory table remains empty when no valid file is available. */
    outf = NULL;
    if (Fd >= 0)
    {
        outf = fdopen(Fd, "w");
        if (outf == NULL)
        {
#ifdef _WIN32
            _close(Fd);
#else
            close(Fd);
#endif
            Fd = -1;
        }
    }
#ifdef _WIN32
    if (flags >= 0)
        jec_win_console_score_clear();
#else
    /* endwin() has returned to the normal terminal screen.  That screen
     * may still contain the startup greeting.  Clear it before printing
     * the final score table, leaving the greeting and tombstone untouched.
     * Do not change the stand-alone `-s` score listing. */
    if (flags >= 0 && isatty(STDOUT_FILENO))
    {
        char *clear_seq = tigetstr("clear");
        if (clear_seq != NULL && clear_seq != (char *)-1)
        {
            fflush(stdout);
            putp(clear_seq);
            fflush(stdout);
        }
    }
#endif
    top_ten = (SCORE *) malloc(numscores * sizeof (SCORE));
    if (top_ten == NULL)
    {
        if (outf != NULL) fclose(outf);
        fputs(JSTR("スコア表示用のメモリを確保できませんでした。\n",
                   "Cannot allocate memory for the score list.\n"), stderr);
        return;
    }
    endp = &top_ten[numscores];
    for (scp = top_ten; scp < endp; scp++)
    {
	scp->sc_score = 0;
	for (i = 0; i < MAXSTR; i++)
	    scp->sc_name[i] = rnd(255);
	scp->sc_flags = RN;
	scp->sc_level = RN;
	scp->sc_monster = RN;
	scp->sc_uid = RN;
    }

    File_name[0] = '\0';
    signal(SIGINT, SIG_DFL);
#ifdef SIGWINCH
    signal(SIGWINCH, SIG_IGN);
#endif
#ifdef SIGTSTP
    signal(SIGTSTP, tstp_handler == (int (*)()) SIG_IGN ? SIG_IGN : SIG_DFL);
#endif
#ifdef MASTER
    if (Wizard)
    {
	printf("%s", JSTR("［リターンを押してください］", "[Press return to continue]"));
	fflush(stdout);
	if (fgets(Prbuf, MAXSTR, stdin) == NULL)
	    Prbuf[0] = '\0';
	Prbuf[strcspn(Prbuf, "\n")] = '\0';
    }
    if (Wizard)
	if (strcmp(Prbuf, "names") == 0)
	    prflags = 1;
	else if (strcmp(Prbuf, "edit") == 0)
	    prflags = 2;
#endif
    sc_lock = -1;
    if (outf != NULL && !Noscore)
	sc_lock = lock_sc();
    i = outf != NULL ? rd_score(top_ten, Fd) : 0;
    if (i < 0 && sc_lock > 0)
    {
	unlock_sc();
	sc_lock = 0;
	why = "could not be read";
    }
    for (scp = sc2 = top_ten; scp < endp; scp++)
	if ((char *) (scp + 1) - (char *) top_ten <= i && scp->sc_score != 0
	    && scp->sc_flags <= 3)
		*sc2++ = *scp;
    while (sc2 < endp)
	sc2++->sc_score = 0;
    /*
     * Insert her in list if need be
     */
    sc2 = NULL;
    if (!Noscore && sc_lock > 0)
    {
#ifdef _WIN32
        uid = (int)jec_win_score_user_id();
#else
        uid = getuid();
#endif
	for (scp = top_ten; scp < endp; scp++)
	    if (amount > scp->sc_score)
		break;
	    else if (!Allscore &&	/* only one score per nowin uid */
		flags != 2 && scp->sc_uid == uid && scp->sc_flags != 2)
		    scp = endp;
	if (scp < endp)
	{
	    if (flags != 2 && !Allscore)
	    {
		for (sc2 = scp; sc2 < endp; sc2++)
		{
		    if (sc2->sc_uid == uid && sc2->sc_flags != 2)
			break;
		}
		if (sc2 >= endp)
		    sc2 = endp - 1;
	    }
	    else
		sc2 = endp - 1;
	    while (sc2 > scp)
	    {
		*sc2 = sc2[-1];
		sc2--;
	    }
	    scp->sc_score = amount;
	    strncpy(scp->sc_name, Whoami, MAXSTR);
	    scp->sc_flags = flags;
	    if (flags == 2)
		scp->sc_level = Max_level;
	    else
		scp->sc_level = Level;
	    scp->sc_monster = monst;
	    scp->sc_uid = uid;
	    sc2 = scp;
	}
    }
#ifdef MASTER
    if (prflags != 2)
#endif
	if (outf != NULL)
            put_scores(top_ten, outf, sc2 != NULL);
    if (flags >= 0 && !final_screen_acknowledged
#ifdef MASTER
	    && !Wizard
#endif
	)
    {
	printf("%s", JSTR("［リターンを押してください］", "[Press return to continue]"));
	fflush(stdout);
	if (fgets(Prbuf, MAXSTR, stdin) == NULL)
	    Prbuf[0] = '\0';
    }
    /*
     * Print the list
     */
    if (flags != -1)
	putchar('\n');
    if (Fd < 0)
        printf("%s", JSTR("スコアファイルを開けなかったため、過去のスコアを読み込めませんでした。\n",
                          "The score file could not be opened; no saved scores are available.\n"));
    else if (!Noscore && sc_lock <= 0)
	printf(JSTR("スコアファイルを%sため、この得点は記録されませんでした。\n",
                 "The score file %s, and this score is not in it.\n"),
            jrogue_lang_is_japanese
                ? (why == NULL ? "ロックできなかった" : "読み込めなかった")
                : (why == NULL ? "was kept locked" : why));
    printf(JSTR("トップ%s %s:\n", "Top %s %s:\n"),
        jrogue_lang_is_japanese && strcmp(Numname, "Ten") == 0 ? "テン" : Numname,
        Allscore ? JSTR("スコア", "Scores") : JSTR("冒険者", "Rogueists"));
    printf("%s", JSTR("    得点 名前\n", "Rank\tScore\tName\n"));
    for (scp = top_ten; scp < endp; scp++)
    {
	if (scp->sc_score) {
            char safe_name[4 * MAXSTR + 1];
            char score_prefix[64];
            char score_suffix[256];
            const char *killer;
            scp->sc_name[MAXSTR - 1] = '\0';
            jec_score_display_name(scp->sc_name, safe_name, sizeof safe_name);
#ifdef _WIN32
            if (sc2 == scp) jec_win_console_score_reverse(1);
#else
	    if (sc2 == scp && tigetstr("smso") != NULL)
		putp(tigetstr("smso"));
#endif
            if (jrogue_lang_is_japanese)
            {
                snprintf(score_prefix, sizeof score_prefix, "%2d %5d ",
                         (int)(scp - top_ten) + 1, scp->sc_score);
                if (scp->sc_flags == 0 || scp->sc_flags == 3)
                {
                    killer = killname((char)scp->sc_monster, FALSE);
                    snprintf(score_suffix, sizeof score_suffix,
                        ": 地下%d階にて%s%s%s", scp->sc_level,
                        scp->sc_flags == 3 ? "魔除けを手に、" : "",
                        killer,
                        isupper((unsigned char)scp->sc_monster)
                            ? "と戦いて死す" : "により死す");
                }
                else
                    snprintf(score_suffix, sizeof score_suffix,
                        ": 地下%d階にて%s", scp->sc_level,
                        reason[scp->sc_flags]);
                /* As in the original score listing, print the entire
                 * player name even when the entry wraps on the terminal. */
                printf("%s%s%s", score_prefix, safe_name, score_suffix);
            }
            else
            {
                /* Original 5.3 English score sentence and field order. */
                printf("%d\t%d\t%s: %s on level %d",
                    (int)(scp - top_ten) + 1, scp->sc_score, safe_name,
                    reason[scp->sc_flags], scp->sc_level);
                if (scp->sc_flags == 0 || scp->sc_flags == 3)
                    printf(" by %s", killname((char)scp->sc_monster, TRUE));
            }
#ifdef MASTER
	    if (prflags == 1)
	    {
#ifdef _WIN32
                /* Windows scores are tied to the current user's file ACL. */
                printf(" (%u)", scp->sc_uid);
#else
                struct passwd *pp, *getpwuid();
                if ((pp = getpwuid(scp->sc_uid)) == NULL)
                    printf(" (%d)", scp->sc_uid);
                else
                    printf(" (%s)", pp->pw_name);
#endif
		putchar('\n');
	    }
	    else if (prflags == 2)
	    {
		fflush(stdout);
		if (fgets(Prbuf, 10, stdin) == NULL)
		    Prbuf[0] = '\0';
		else if (Prbuf[strcspn(Prbuf, "\n")] == '\0')
		    while ((i = getchar()) != '\n' && i != EOF)
			continue;
		if (Prbuf[0] == 'd')
		{
		    for (sc2 = scp; sc2 < endp - 1; sc2++)
			*sc2 = *(sc2 + 1);
		    sc2 = endp - 1;
		    sc2->sc_score = 0;
		    for (i = 0; i < MAXSTR; i++)
			sc2->sc_name[i] = rnd(255);
		    sc2->sc_flags = RN;
		    sc2->sc_level = RN;
		    sc2->sc_monster = RN;
		    scp--;
		}
	    }
	    else
#endif
		printf("%s", JSTR("。\n", ".\n"));
#ifdef _WIN32
            if (sc2 == scp) jec_win_console_score_reverse(0);
#else
	    if (sc2 == scp && tigetstr("rmso") != NULL)
		putp(tigetstr("rmso"));
#endif
	}
	else
	    break;
    }
#ifdef MASTER
    if (prflags == 2 && outf != NULL)
	put_scores(top_ten, outf, sc2 != NULL);
#endif
}

/*
 * put_scores:
 *	Update the list file: write the table back over the score file,
 *	with the file locked, and close it.
 */
put_scores(top_ten, outf, changed)
SCORE *top_ten;
FILE *outf;
int changed;
{
    register int (*fp)();
#ifndef _WIN32
    struct rlimit lim;
    sigset_t set, oset;
#endif

    fseek(outf, 0L, 0);
#ifndef _WIN32
    if (getrlimit(RLIMIT_FSIZE, &lim) == 0
        && lim.rlim_cur < numscores * sizeof (SCORE))
        changed = FALSE;
#endif
    if (sc_lock < 0 && changed)
	sc_lock = lock_sc();
    if (!changed && sc_lock > 0)
	unlock_sc();
    if (changed && sc_lock > 0)
    {
	fp = signal(SIGINT, SIG_IGN);
#ifndef _WIN32
        sigfillset(&set);
        sigprocmask(SIG_BLOCK, &set, &oset);
#endif
        wr_score(top_ten, outf);
#ifdef _WIN32
        if (!jec_win_score_sync(outf))
            fprintf(stderr, "%s", JSTR("スコアの保存に失敗しました。\n", "Could not write the score file.\n"));
#else
        fflush(outf);
#endif
        unlock_sc();
#ifndef _WIN32
        sigprocmask(SIG_SETMASK, &oset, (sigset_t *) NULL);
#endif
	signal(SIGINT, fp);
    }
    fclose(outf);
}

/* Draw inside the gravestone, never over its ASCII frame.  UTF-8 text
 * must be measured in terminal columns, not bytes.  Long names and death
 * causes are clipped at complete characters; the frame stays intact. */
static void
jec_grave_text(int row, int left, int right, const char *text)
{
    char shortened[256];
    int width = right - left + 1, cells, i;
    size_t n, maxbytes;
    const char *display = text ? text : "";

    if (jrogue_text_width(display) > width)
    {
        n = jrogue_text_prefix_cells(display, width - 3);
        maxbytes = jrogue_text_prefix(display, sizeof shortened - 4);
        if (n > maxbytes)
            n = maxbytes;
        memcpy(shortened, display, n);
        memcpy(shortened + n, "...", 4);
        display = shortened;
    }
    cells = jrogue_text_width(display);
    move(row, left);
    for (i = 0; i < width; ++i)
        addch(' ');
    mvaddstr(row, left + (width - cells) / 2, display);
}

/*
 * death:
 *	Do something really fun when he dies
 */
death(monst)
char monst;
{
    register char **dp, *killer;
    register struct tm *lt;
    static time_t date;
    int name_col;
    struct tm *localtime();

    File_name[0] = '\0';
    signal(SIGINT, SIG_IGN);
    Purse -= Purse / 10;
    signal(SIGINT, leave);
    clear();
    killer = killname(monst, FALSE);
    if (!Tombstone)
    {
	if (jrogue_lang_is_japanese)
	{
	    mvprintw(LINES - 2, 0, "%s%s死す。 ＄%d", killer,
	        isupper((unsigned char)monst) ? "と戦いて" : "により", Purse);
	}
	else
	{
	    mvprintw(LINES - 2, 0, "Killed by ");
	    killer = killname(monst, FALSE);
	    if (monst != 's' && monst != 'h')
	        printw("a%s ", vowelstr(killer));
	    printw("%s with %d gold", killer, Purse);
	}
    }
    else
    {
	time(&date);
	lt = localtime(&date);
	move(8, 0);
	dp = jrogue_lang_is_japanese ? Rip_ja : Rip;
	while (*dp)
	    addstr(*dp++);
        name_col = center(Whoami);
        if (name_col < 0) name_col = 0;
        if (jrogue_lang_is_japanese)
        {
            /* The two inscription rows are centered inside the slopes. */
            jec_grave_text(11, 21, 34, "安らかに");
            jec_grave_text(12, 20, 35, "眠れ");
            /* The original tombstone prints the full player name across
             * its frame.  Keep that behavior in Japanese mode too. */
            mvaddstr(14, name_col, Whoami);
            /* killname() can return Prbuf.  Use its value BEFORE the gold
             * sprintf overwrites that shared buffer. */
            jec_grave_text(16, 19, 36, killer);
            sprintf(Prbuf, "＄%d", Purse);
            jec_grave_text(15, 19, 36, Prbuf);
            /* Original two-line death cause, but Japanese word order:
             * monster first, then the death verb.  The ASCII frame is
             * never overwritten even for a long translated monster. */
            jec_grave_text(17, 19, 36,
                isupper((unsigned char)monst) ? "と戦いて死す" : "により死す");
            sprintf(Prbuf, "%4d", 1900 + lt->tm_year);
            jec_grave_text(18, 19, 36, Prbuf);
        }
        else
        {
            mvaddstr(17, center(killer), killer);
            if (monst == 's' || monst == 'h')
                mvaddch(16, 32, ' ');
            else
                mvaddstr(16, 33, vowelstr(killer));
            /* Do not lose names longer than the original centered area. */
            mvaddstr(14, name_col, Whoami);
            sprintf(Prbuf, "%d Au", Purse);
            move(15, center(Prbuf));
            addstr(Prbuf);
            sprintf(Prbuf, "%4d", 1900 + lt->tm_year);
            mvaddstr(18, 26, Prbuf);
        }
    }
    /* Tombstone and notombstone screens both need to stay visible until
     * Return.  The score routine must not request a second Return. */
    jec_acknowledge_final_screen(FALSE);
    refresh();
    score(Purse, Amulet ? 3 : 0, monst);
    my_exit(0);
}

/*
 * center:
 *	Return the index to center the given string
 */
int
center(str)
char *str;
{
    return 28 - ((jrogue_text_width(str) + 1) / 2);
}

/*
 * total_winner:
 *	Code for a winner
 */
static int endsig;

static void
endwait(sig)
int sig;
{
    endsig = sig;
}

total_winner()
{
    register THING *obj;
    register struct obj_info *op;
    register int worth;
    register int oldpurse;
    char ch;
#ifndef _WIN32
    struct sigaction sa, ohup, oterm;
#endif

    File_name[0] = '\0';
    clear();
    standout();
    addstr("                                                               \n");
    addstr("  @   @               @   @           @          @@@  @     @  \n");
    addstr("  @   @               @@ @@           @           @   @     @  \n");
    addstr("  @   @  @@@  @   @   @ @ @  @@@   @@@@  @@@      @  @@@    @  \n");
    addstr("   @@@@ @   @ @   @   @   @     @ @   @ @   @     @   @     @  \n");
    addstr("      @ @   @ @   @   @   @  @@@@ @   @ @@@@@     @   @     @  \n");
    addstr("  @   @ @   @ @  @@   @   @ @   @ @   @ @         @   @  @     \n");
    addstr("   @@@   @@@   @@ @   @   @  @@@@  @@@@  @@@     @@@   @@   @  \n");
    addstr("                                                               \n");
    addstr(JSTR("     おめでとう！  君はようやく太陽の光のもとにたどりついた。  \n", "     Congratulations, you have made it to the light of day!    \n"));
    standend();
    addstr(JSTR("\n     そして、運命の洞窟から生きて戻った精鋭の一人となった。    \n", "\nYou have joined the elite ranks of those who have escaped the\n"));
    addstr(JSTR("     君は故郷へ帰り、すべての戦利品を売って大金を手に入れ、    \n", "Dungeons of Doom alive.  You journey home and sell all your loot at\n"));
    addstr(JSTR("     戦士ギルドに迎え入れられたということである・・・。        \n", "a great profit and are admitted to the Fighters' Guild.\n"));
    mvaddstr(LINES - 1, 0, JSTR("--スペースを押してください--", "--Press space to continue--"));
    refresh();
#ifdef _WIN32
    /* Leave signal handling and console lifecycle to the Windows layer.
     * The existing Unicode input bridge supplies the same space key. */
    while ((ch = (char)readchar()) != ' ' && ch != 0)
        continue;
#else
    sa.sa_handler = endwait;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGHUP, &sa, &ohup);
    sigaction(SIGTERM, &sa, &oterm);
    while (read(0, &ch, 1) == 1 && ch != ' ')
        continue;
    sigaction(SIGHUP, &ohup, NULL);
    sigaction(SIGTERM, &oterm, NULL);
    if (endsig != 0)
    {
        close(0);
        open("/dev/null", O_RDONLY);
    }
#endif
    clear();
    mvaddstr(0, 0, JSTR("    価値  持ちもの\n", "   Worth  Item\n"));
    oldpurse = Purse;
    for (obj = Pack; obj != NULL; obj = next(obj))
    {
	switch (obj->o_type)
	{
	    when FOOD:
		worth = 2 * obj->o_count;
	    when WEAPON:
		worth = Weap_info[obj->o_which].oi_worth;
		worth *= 3 * (obj->o_hplus + obj->o_dplus) + obj->o_count;
		obj->o_flags |= ISKNOW;
	    when ARMOR:
		worth = Arm_info[obj->o_which].oi_worth;
		worth += (9 - obj->o_arm) * 100;
		worth += (10 * (A_class[obj->o_which] - obj->o_arm));
		obj->o_flags |= ISKNOW;
	    when SCROLL:
		worth = Scr_info[obj->o_which].oi_worth;
		worth *= obj->o_count;
		op = &Scr_info[obj->o_which];
		if (!op->oi_know)
		    worth /= 2;
		op->oi_know = TRUE;
	    when POTION:
		worth = Pot_info[obj->o_which].oi_worth;
		worth *= obj->o_count;
		op = &Pot_info[obj->o_which];
		if (!op->oi_know)
		    worth /= 2;
		op->oi_know = TRUE;
	    when RING:
		op = &Ring_info[obj->o_which];
		worth = op->oi_worth;
		if (obj->o_which == R_ADDSTR || obj->o_which == R_ADDDAM ||
		    obj->o_which == R_PROTECT || obj->o_which == R_ADDHIT)
			if (obj->o_arm > 0)
			    worth += obj->o_arm * 100;
			else
			    worth = 10;
		if (!(obj->o_flags & ISKNOW))
		    worth /= 2;
		obj->o_flags |= ISKNOW;
		op->oi_know = TRUE;
	    when STICK:
		op = &Ws_info[obj->o_which];
		worth = op->oi_worth;
		worth += 20 * obj->o_charges;
		if (!(obj->o_flags & ISKNOW))
		    worth /= 2;
		obj->o_flags |= ISKNOW;
		op->oi_know = TRUE;
	    when AMULET:
		worth = 1000;
	}
	if (worth < 0)
	    worth = 0;
        if (jrogue_lang_is_japanese)
        {
            /* A valuation line has a 10+ cell price/letter prefix;
             * inv_name() alone may use 76 cells.  Fit the total into
             * 79 terminal cells without breaking UTF-8 graphemes.  Keep
             * the worn/wielded ring/armor/weapon annotation complete:
             * equipment status matters even when a label is truncated.
             * English retains the original Rogue 5.3 output. */
            char line[1024];
            char prefix[64];
            char base[1024];
            const char *name = inv_name(obj, FALSE);
            const char *marker = "";
            size_t name_len, marker_len;

            if (Inv_describe)
            {
                if (obj == Cur_armor) marker = "（着ている）";
                else if (obj == Cur_weapon) marker = "（使っている）";
                else if (obj == Cur_ring[LEFT]) marker = "（左手）";
                else if (obj == Cur_ring[RIGHT]) marker = "（右手）";
            }
            name_len = strlen(name);
            marker_len = strlen(marker);
            if (marker_len > 0 && name_len >= marker_len &&
                strcmp(name + name_len - marker_len, marker) == 0 &&
                name_len - marker_len < sizeof base)
            {
                memcpy(base, name, name_len - marker_len);
                base[name_len - marker_len] = '\0';
                name = base;
            }
            else
                marker = "";

            snprintf(prefix, sizeof prefix, "%c) %5d  ", obj->o_packch, worth);
            line[0] = '\0';
            jrogue_text_append_labeled(line, sizeof line, NUMCOLS - 1,
                                       prefix, name, marker);
            addstr(line);
            addch('\n');
        }
        else
            printw("%c) %5d  %s\n", obj->o_packch, worth, inv_name(obj, FALSE));
	Purse += worth;
    }
    printw(JSTR("   %5d  金塊          ", "   %5d  Gold Pieces          "), oldpurse);
    /* A modern alternate-screen terminal would otherwise discard the
     * complete valuation list as soon as score() calls endwin(). */
    jec_acknowledge_final_screen(TRUE);
    score(Purse, 2, 0);
    my_exit(0);
}

/*
 * killname:
 *	Convert a code to a monster name
 */
char *
killname(monst, doart)
char monst;
bool doart;
{
    register struct h_list *hp;
    register char *sp;
    bool article;
    struct h_list nlist[] = {
	'a',	JSTR("矢", "arrow"),		TRUE,
	'b',	JSTR("ボルト", "bolt"),		TRUE,
	'd',	JSTR("毒投げ矢", "dart"),		TRUE,
	'h',	JSTR("寒さ", "hypothermia"),	FALSE,
	's',	JSTR("飢え", "starvation"),	FALSE,
	'\0'
    };

    if (isupper(monst))
    {
	sp = Monsters[monst-'A'].m_name;
	article = TRUE;
    }
    else
    {
	sp = JSTR("驚くべきアナグマのウォリー", "Wally the Wonder Badger");
	article = FALSE;
	for (hp = nlist; hp->h_ch; hp++)
	    if (hp->h_ch == monst)
	    {
		sp = hp->h_desc;
		article = hp->h_print;
		break;
	    }
    }
    if (!jrogue_lang_is_japanese && doart && article)
	snprintf(Prbuf, 2 * MAXSTR, "a%s ", vowelstr(sp));
    else
	Prbuf[0] = '\0';
    strncat(Prbuf, sp, 2 * MAXSTR - strlen(Prbuf) - 1);
    return Prbuf;
}

/*
 * death_monst:
 *	Return a monster appropriate for a random death.
 */
char
death_monst()
{
    static char poss[] =
    {
	'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L',
	'M', 'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X',
	'Y', 'Z', 'a', 'b', 'h', 'd', 's',
	' '	/* This is provided to generate the "Wally the Wonder Badger"
		 * message for killer */
    };

    return poss[rnd(sizeof poss / sizeof (char))];
}
