/*
 * global variable initializaton
 *
 * @(#)extern.c X.XX (Berkeley) XX/XX/XX
 */

#include <curses.h>
#include "rogue.h"
#include "jec/language.h"

bool After;				/* True if we want after daemons */
bool Noscore;				/* Was a wizard sometime */
bool Seenstairs;			/* Have seen the stairs (for lsd) */
bool Amulet = FALSE;			/* He found the amulet */
bool Door_stop = FALSE;			/* Stop running when we pass a door */
bool Fight_flush = FALSE;		/* True if toilet input */
bool Firstmove = FALSE;			/* First move after setting Door_stop */
#ifdef TIOCGLTC
bool Got_ltc = FALSE;			/* We have gotten the local tty chars */
#endif
bool Has_hit = FALSE;			/* Has a "hit" message pending in msg */
bool In_shell = FALSE;			/* True if executing a shell */
bool Inv_describe = TRUE;		/* Say which way items are being used */
bool Jump = FALSE;			/* Show running as series of jumps */
bool Kamikaze = FALSE;			/* To_death really to DEATH */
bool Lower_msg = FALSE;			/* Messages should start w/lower case */
bool Move_on = FALSE;			/* Next move shouldn't pick up items */
bool Msg_esc = FALSE;			/* Check for ESC from msg's --More-- */
bool Passgo = FALSE;			/* Follow passages */
bool Playing = TRUE;			/* True until he quits */
bool Q_comm = FALSE;			/* Are we executing a 'Q' command? */
bool Running = FALSE;			/* True if player is running */
bool Save_msg = TRUE;			/* Remember last msg */
bool See_floor = TRUE;			/* Show the lamp illuminated floor */
bool Stat_msg = FALSE;			/* Should status() print as a msg() */
bool Terse = FALSE;			/* True if we should be short */
bool To_death = FALSE;			/* Fighting is to the death! */
bool Tombstone = TRUE;			/* Print out tombstone at end */
#ifdef MASTER
bool Wizard = FALSE;			/* True if allows wizard commands */
#endif
bool Pack_used[26] = {			/* Is the character used in the pack? */
    FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE,
    FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE,
    FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE
};

char Dir_ch;				/* Direction from last get_dir() call */
char File_name[MAXPATH];		/* Save file name */
char Huh[MAXSTR];			/* The last message printed */
char *P_colors[MAXPOTIONS];		/* Colors of the potions */
char Prbuf[2*MAXSTR];			/* Buffer for sprintfs */
char *R_stones[MAXRINGS];		/* Stone settings of the rings */
char Runch;				/* Direction player is Running */
char *S_names[MAXSCROLLS];		/* English scroll titles: original 5.3 */
char *S_names_ja[MAXSCROLLS];		/* Japanese scroll titles: 5.4.5 JEC syllables */
int Jec_scroll_words[MAXSCROLLS];
int Jec_scroll_word_syllables[MAXSCROLLS][JEC_SCROLL_MAX_WORDS];
int Jec_scroll_syllable_ids[MAXSCROLLS][JEC_SCROLL_MAX_SYLLABLES];
char Take;				/* Thing she is taking */
char Whoami[MAXSTR];			/* Name of player */
char *Ws_made[MAXSTICKS];		/* What sticks are made of */
char *Ws_type[MAXSTICKS];		/* Is it a wand or a staff */
#ifdef TIOCSLTC
char Orig_dsusp;			/* Original dsusp char */
#endif
char Fruit[MAXSTR] =			/* Favorite fruit */
	{ 's', 'l', 'i', 'm', 'e', '-', 'm', 'o', 'l', 'd', '\0' };
char Home[MAXPATH] = { '\0' };		/* User's home directory */
char *Inv_t_name[] = {
    "Overwrite",
    "Slow",
    "Clear"
};
char *Tr_name[] = {			/* Names of the traps */
    JSTR_STATIC("落とし戸のわな", "a trapdoor"),
    JSTR_STATIC("矢のわな", "an arrow trap"),
    JSTR_STATIC("眠りガスのわな", "a sleeping gas trap"),
    JSTR_STATIC("とらばさみのわな", "a beartrap"),
    JSTR_STATIC("テレポートのわな", "a teleport trap"),
    JSTR_STATIC("毒投げ矢のわな", "a poison dart trap"),
    JSTR_STATIC("さびつきのわな", "a rust trap"),
};

int N_objs;				/* # items listed in inventory() call */
int Ntraps;				/* Number of traps on this level */
int Hungry_state = 0;			/* How hungry is he */
int Inpack = 0;				/* Number of things in pack */
int Inv_type = 0;			/* Type of inventory to use */
int Level = 1;				/* What level she is on */
int Max_hit;				/* Max damage done to her in To_death */
int Max_level;				/* Deepest player has gone */
int Mpos = 0;				/* Where cursor is on top line */
int No_food = 0;			/* Number of levels without food */
int Turn_left = 0;			/* Moves left in a turn saved part way */
int A_class[MAXARMORS] = {		/* Armor class for each armor type */
    8,      /* LEATHER */
    7,      /* RING_MAIL */
    7,      /* STUDDED_LEATHER */
    6,      /* SCALE_MAIL */
    5,      /* CHAIN_MAIL */
    4,      /* SPLINT_MAIL */
    4,      /* BANDED_MAIL */
    3,      /* PLATE_MAIL */
};

int Count = 0;				/* Number of times to repeat command */
int Fd;					/* File descriptor for score file */
int Food_left;				/* Amount of food in hero's stomach */
int Lastscore = -1;			/* Score before this turn */
int No_command = 0;			/* Number of turns asleep */
int No_move = 0;			/* Number of turns held in place */
int Purse = 0;				/* How much gold he has */
int Quiet = 0;				/* Number of quiet turns */
int Vf_hit = 0;				/* Number of time flytrap has hit */
int rg_lines, rg_cols;			/* Size of the screen */

long Dnum;				/* Dungeon number */
long Seed;				/* Random number seed */
long E_levels[] = {
        10L,
        20L,
        40L,
        80L,
       160L,
       320L,
       640L,
       1300L,
       2600L,
       5200L,
      13000L,
      26000L,
      50000L,
     100000L,
     200000L,
     400000L,
     800000L,
    2000000L,
    4000000L,
    8000000L,
          0L
};

coord Delta;				/* Change indicated to get_dir() */
coord Oldpos;				/* Position before last look() call */
coord Stairs;				/* Location of staircase */

PLACE Places[MAXLINES*MAXCOLS];		/* Level map */

THING *Cur_armor;			/* What he is wearing */
THING *Cur_ring[2];			/* Which rings are being worn */
THING *Cur_weapon;			/* Which weapon he is weilding */
THING *Lvl_obj = NULL;			/* List of objects on this level */
THING *Mlist = NULL;			/* List of monsters on the level */
THING Player;				/* His stats */
					/* restart of game */

WINDOW *Hw = NULL;			/* Used as a scratch window */
WINDOW *Kw = NULL;			/* A copy of the screen */

#define INIT_STATS { 16, 0, 1, 10, 12, "1x4", 12 }

struct stats Max_stats = INIT_STATS;	/* The maximum for the player */

struct room *Oldrp;			/* Roomin(&Oldpos) */
struct room Rooms[MAXROOMS];		/* One for each room -- A level */
struct room Passages[MAXPASS] =		/* One for each passage */
{
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, 0 },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, 0 },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, 0 },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, 0 },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, 0 },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, 0 },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, 0 },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, 0 },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, 0 },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, 0 },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, 0 },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, 0 }
};

char Vf_dmg[] = "%%%x0";

#define ___ 1
#define XX 10
struct monster Monsters[26] =
    {
/* Name		 CARRY	FLAG    str, exp, lvl, amr, hpt, dmg */
{ JSTR_STATIC("水の怪物", "aquator"),	   0,	ISMEAN,	{ XX, 20,   5,   2, ___, "0x0/0x0" } },
{ JSTR_STATIC("こうもり", "bat"),	   0,	ISFLY,	{ XX,  1,   1,   3, ___, "1x2" } },
{ JSTR_STATIC("ケンタウロス", "centaur"),	  15,	0,	{ XX, 17,   4,   4, ___, "1x2/1x5/1x5" } },
{ JSTR_STATIC("ドラゴン", "dragon"),	 100,	ISMEAN,	{ XX,5000, 10,  -1, ___, "1x8/1x8/3x10" } },
{ JSTR_STATIC("エミュー", "emu"),	   0,	ISMEAN,	{ XX,  2,   1,   7, ___, "1x2" } },
{ JSTR_STATIC("ハエトリグサ", "venus flytrap"), 0,	ISMEAN,	{ XX, 80,   8,   3, ___, Vf_dmg } },
	/* NOTE: the damage is %%% so that xstr won't merge this */
	/* string with others, since it is written on in the program */
{ JSTR_STATIC("グリフィン", "griffin"),	  20,	ISMEAN|ISFLY|ISREGEN, { XX,2000, 13,   2, ___, "4x3/3x5" } },
{ JSTR_STATIC("ホブゴブリン", "hobgoblin"),	   0,	ISMEAN,	{ XX,  3,   1,   5, ___, "1x8" } },
{ JSTR_STATIC("氷の怪物", "ice monster"),   0,	0,	{ XX,  5,   1,   9, ___, "0x0" } },
{ JSTR_STATIC("ジャバウォック", "jabberwock"),   70,	0,	{ XX,3000, 15,   6, ___, "2x12/2x4" } },
{ JSTR_STATIC("はやぶさ", "kestrel"),	   0,	ISMEAN|ISFLY,	{ XX,  1,   1,   7, ___, "1x4" } },
{ JSTR_STATIC("レプラコーン", "leprechaun"),	   0,	0,	{ XX, 10,   3,   8, ___, "1x1" } },
{ JSTR_STATIC("メデューサ", "medusa"),	  40,	ISMEAN,	{ XX,200,   8,   2, ___, "3x4/3x4/2x5" } },
{ JSTR_STATIC("ニンフ", "nymph"),	 100,	0,	{ XX, 37,   3,   9, ___, "0x0" } },
{ JSTR_STATIC("オーク", "orc"),	  15,	ISGREED,{ XX,  5,   1,   6, ___, "1x8" } },
{ JSTR_STATIC("幽霊", "phantom"),	   0,	ISINVIS,{ XX,120,   8,   3, ___, "4x4" } },
{ JSTR_STATIC("半シマウマ", "quagga"),	   0,	ISMEAN,	{ XX, 15,   3,   3, ___, "1x5/1x5" } },
{ JSTR_STATIC("がらがらへび", "rattlesnake"),   0,	ISMEAN,	{ XX,  9,   2,   3, ___, "1x6" } },
{ JSTR_STATIC("へび", "snake"),	   0,	ISMEAN,	{ XX,  2,   1,   5, ___, "1x3" } },
{ JSTR_STATIC("トロル", "troll"),	  50,	ISREGEN|ISMEAN,{ XX, 120, 6, 4, ___, "1x8/1x8/2x6" } },
{ JSTR_STATIC("黒ユニコーン", "black unicorn"), 0,	ISMEAN,	{ XX,190,   7,  -2, ___, "1x9/1x9/2x9" } },
{ JSTR_STATIC("ヴァンパイア", "vampire"),	  20,	ISREGEN|ISMEAN,{ XX,350,   8,   1, ___, "1x10" } },
{ JSTR_STATIC("死霊", "wraith"),	   0,	0,	{ XX, 55,   5,   4, ___, "1x6" } },
{ JSTR_STATIC("ゼロック", "xeroc"),	  30,	0,	{ XX,100,   7,   7, ___, "4x4" } },
{ JSTR_STATIC("イエティ", "yeti"),	  30,	0,	{ XX, 50,   4,   6, ___, "1x6/1x6" } },
{ JSTR_STATIC("ゾンビ", "zombie"),	   0,	ISMEAN,	{ XX,  6,   2,   8, ___, "1x8" } }
    };
#undef ___
#undef XX

struct obj_info Things[NUMTHINGS] = {
    { 0,			26 },	/* potion */
    { 0,			36 },	/* scroll */
    { 0,			16 },	/* food */
    { 0,			 7 },	/* weapon */
    { 0,			 7 },	/* armor */
    { 0,			 4 },	/* ring */
    { 0,			 4 },	/* stick */
};

struct obj_info Arm_info[MAXARMORS] = {
    { JSTR_STATIC("革のよろい", "leather armor"),		 20,	 20, NULL, FALSE },
    { JSTR_STATIC("鉄環のよろい", "ring mail"),		 15,	 25, NULL, FALSE },
    { JSTR_STATIC("鋲つき革のよろい", "studded leather armor"),	 15,	 20, NULL, FALSE },
    { JSTR_STATIC("鱗のよろい", "scale mail"),		 13,	 30, NULL, FALSE },
    { JSTR_STATIC("鎖のよろい", "chain mail"),		 12,	 75, NULL, FALSE },
    { JSTR_STATIC("鉄片のよろい", "splint mail"),		 10,	 80, NULL, FALSE },
    { JSTR_STATIC("帯金のよろい", "banded mail"),		 10,	 90, NULL, FALSE },
    { JSTR_STATIC("全身のよろい", "plate mail"),		  5,	150, NULL, FALSE },
};
struct obj_info Pot_info[MAXPOTIONS] = {
    { JSTR_STATIC("頭が混乱する", "confusion"),		 7,   5, NULL, FALSE },
    { JSTR_STATIC("幻覚をおこす", "hallucination"),		 8,   5, NULL, FALSE },
    { JSTR_STATIC("毒の", "poison"),			 8,   5, NULL, FALSE },
    { JSTR_STATIC("強さが増す", "gain strength"),		13, 150, NULL, FALSE },
    { JSTR_STATIC("見えないものが見える", "see invisible"),		 3, 100, NULL, FALSE },
    { JSTR_STATIC("傷を治す", "healing"),		13, 130, NULL, FALSE },
    { JSTR_STATIC("怪物探知の", "monster detection"),	 6, 130, NULL, FALSE },
    { JSTR_STATIC("魔法探知の", "magic detection"),	 6, 105, NULL, FALSE },
    { JSTR_STATIC("レベルが上がる", "raise level"),		 2, 250, NULL, FALSE },
    { JSTR_STATIC("とてもよく傷を治す", "extra healing"),		 5, 200, NULL, FALSE },
    { JSTR_STATIC("素早くなる", "haste self"),		 5, 190, NULL, FALSE },
    { JSTR_STATIC("強さが元にもどる", "restore strength"),	13, 130, NULL, FALSE },
    { JSTR_STATIC("目が見えなくなる", "blindness"),		 5,   5, NULL, FALSE },
    { JSTR_STATIC("空中に浮きあがる", "levitation"),		 6,  75, NULL, FALSE },
};
struct obj_info Ring_info[MAXRINGS] = {
    { JSTR_STATIC("守りの", "protection"),		 9, 400, NULL, FALSE },
    { JSTR_STATIC("強さが増す", "add strength"),		 9, 400, NULL, FALSE },
    { JSTR_STATIC("強さが減らない", "sustain strength"),	 5, 280, NULL, FALSE },
    { JSTR_STATIC("探索の", "searching"),		10, 420, NULL, FALSE },
    { JSTR_STATIC("見えないものが見える", "see invisible"),		10, 310, NULL, FALSE },
    { JSTR_STATIC("飾りものの", "adornment"),		 1,  10, NULL, FALSE },
    { JSTR_STATIC("怪物を怒らせる", "aggravate monster"),	10,  10, NULL, FALSE },
    { JSTR_STATIC("機敏になる", "dexterity"),		 8, 440, NULL, FALSE },
    { JSTR_STATIC("ダメージを増やす", "increase damage"),	 8, 400, NULL, FALSE },
    { JSTR_STATIC("再生の", "regeneration"),		 4, 460, NULL, FALSE },
    { JSTR_STATIC("消化が遅くなる", "slow digestion"),		 9, 240, NULL, FALSE },
    { JSTR_STATIC("テレポートする", "teleportation"),		 5,  30, NULL, FALSE },
    { JSTR_STATIC("身を隠す", "stealth"),		 7, 470, NULL, FALSE },
    { JSTR_STATIC("よろいが丈夫になる", "maintain armor"),		 5, 380, NULL, FALSE },
};
struct obj_info Scr_info[MAXSCROLLS] = {
    { JSTR_STATIC("怪物を混乱させる", "monster confusion"),		 7, 140, NULL, FALSE },
    { JSTR_STATIC("魔法の地図の", "magic mapping"),			 4, 150, NULL, FALSE },
    { JSTR_STATIC("怪物を封じこめる", "hold monster"),			 2, 180, NULL, FALSE },
    { JSTR_STATIC("眠りにおちる", "sleep"),				 3,   5, NULL, FALSE },
    { JSTR_STATIC("よろいに魔法をかける", "enchant armor"),			 7, 160, NULL, FALSE },
    { JSTR_STATIC("水薬の種類がわかる", "identify potion"),		10,  80, NULL, FALSE },
    { JSTR_STATIC("巻き物の種類がわかる", "identify scroll"),		10,  80, NULL, FALSE },
    { JSTR_STATIC("武器の種類がわかる", "identify weapon"),		 6,  80, NULL, FALSE },
    { JSTR_STATIC("よろいの種類がわかる", "identify armor"),		 	 7, 100, NULL, FALSE },
    { JSTR_STATIC("指輪とつえと魔法の棒の種類がわかる", "identify ring, wand or staff"),	10, 115, NULL, FALSE },
    { JSTR_STATIC("怪物を怖がらせる", "scare monster"),			 3, 200, NULL, FALSE },
    { JSTR_STATIC("食べ物を見つける", "food detection"),			 2,  60, NULL, FALSE },
    { JSTR_STATIC("テレポートする", "teleportation"),			 5, 165, NULL, FALSE },
    { JSTR_STATIC("武器に魔法をかける", "enchant weapon"),			 8, 150, NULL, FALSE },
    { JSTR_STATIC("怪物を作りだす", "create monster"),			 4,  75, NULL, FALSE },
    { JSTR_STATIC("のろいを解く", "remove curse"),			 7, 105, NULL, FALSE },
    { JSTR_STATIC("怪物を怒らせる", "aggravate monsters"),		 3,  20, NULL, FALSE },
    { JSTR_STATIC("よろいを守る", "protect armor"),			 2, 250, NULL, FALSE },
};
struct obj_info Weap_info[MAXWEAPONS + 1] = {
    { JSTR_STATIC("つちほこ", "mace"),				11,   8, NULL, FALSE },
    { JSTR_STATIC("長い剣", "long sword"),			11,  15, NULL, FALSE },
    { JSTR_STATIC("短弓", "short bow"),			12,  15, NULL, FALSE },
    { JSTR_STATIC("矢", "arrow"),				12,   1, NULL, FALSE },
    { JSTR_STATIC("短剣", "dagger"),				 8,   3, NULL, FALSE },
    { JSTR_STATIC("両手持ちの剣", "two handed sword"),		10,  75, NULL, FALSE },
    { JSTR_STATIC("投げ矢", "dart"),				12,   2, NULL, FALSE },
    { JSTR_STATIC("手裏剣", "shuriken"),			12,   5, NULL, FALSE },
    { JSTR_STATIC("やり", "spear"),				12,   5, NULL, FALSE },
    { NULL, 0 },	/* DO NOT REMOVE: fake entry for dragon's breath */
};
struct obj_info Ws_info[MAXSTICKS] = {
    { JSTR_STATIC("灯りの", "light"),			12, 250, NULL, FALSE },
    { JSTR_STATIC("怪物を見えなくする", "invisibility"),		 6,   5, NULL, FALSE },
    { JSTR_STATIC("いなずまの", "lightning"),		 3, 330, NULL, FALSE },
    { JSTR_STATIC("火の", "fire"),			 3, 330, NULL, FALSE },
    { JSTR_STATIC("冷気の", "cold"),			 3, 330, NULL, FALSE },
    { JSTR_STATIC("変身させる", "polymorph"),		15, 310, NULL, FALSE },
    { JSTR_STATIC("魔法のミサイルの", "magic missile"),		10, 170, NULL, FALSE },
    { JSTR_STATIC("怪物を素早くする", "haste monster"),		10,   5, NULL, FALSE },
    { JSTR_STATIC("怪物を遅くする", "slow monster"),		11, 350, NULL, FALSE },
    { JSTR_STATIC("いのちを削る", "drain life"),		 9, 300, NULL, FALSE },
    { JSTR_STATIC("役に立たない", "nothing"),		 1,   5, NULL, FALSE },
    { JSTR_STATIC("怪物を遠くに飛ばす", "teleport away"),		 6, 340, NULL, FALSE },
    { JSTR_STATIC("怪物を引き寄せる", "teleport to"),		 6,  50, NULL, FALSE },
    { JSTR_STATIC("魔力を封じる", "cancellation"),		 5, 280, NULL, FALSE },
};

struct h_list Helpstr[] = {
    '?',	"	prints help",				TRUE,
    '/',	"	identify object",			TRUE,
    'h',	"	left",					TRUE,
    'j',	"	down",					TRUE,
    'k',	"	up",					TRUE,
    'l',	"	right",					TRUE,
    'y',	"	up & left",				TRUE,
    'u',	"	up & right",				TRUE,
    'b',	"	down & left",				TRUE,
    'n',	"	down & right",				TRUE,
    'H',	"	run left",				FALSE,
    'J',	"	run down",				FALSE,
    'K',	"	run up",				FALSE,
    'L',	"	run right",				FALSE,
    'Y',	"	run up & left",				FALSE,
    'U',	"	run up & right",			FALSE,
    'B',	"	run down & left",			FALSE,
    'N',	"	run down & right",			FALSE,
    CTRL('H'),	"	run left until adjacent",		FALSE,
    CTRL('J'),	"	run down until adjacent",		FALSE,
    CTRL('K'),	"	run up until adjacent",			FALSE,
    CTRL('L'),	"	run right until adjacent",		FALSE,
    CTRL('Y'),	"	run up & left until adjacent",		FALSE,
    CTRL('U'),	"	run up & right until adjacent",		FALSE,
    CTRL('B'),	"	run down & left until adjacent",	FALSE,
    CTRL('N'),	"	run down & right until adjacent",	FALSE,
    '\0',	"	<SHIFT><dir>: run that way",		TRUE,
    '\0',	"	<CTRL><dir>: run till adjacent",	TRUE,
    'f',	"<dir>	fight till death or near death",	TRUE,
    'F',	"<dir>	fight till either of you dies",		TRUE,
    't',	"<dir>	throw something",			TRUE,
    'm',	"<dir>	move onto without picking up",		TRUE,
    'z',	"<dir>	zap a wand in a direction",		TRUE,
    '^',	"<dir>	identify trap type",			TRUE,
    's',	"	search for trap/secret door",		TRUE,
    '>',	"	go down a staircase",			TRUE,
    '<',	"	go up a staircase",			TRUE,
    '.',	"	rest for a while",			TRUE,
    'i',	"	inventory",				TRUE,
    'I',	"	inventory single item",			TRUE,
    'q',	"	quaff potion",				TRUE,
    'r',	"	read paper",				TRUE,
    'e',	"	eat food",				TRUE,
    'w',	"	wield a weapon",			TRUE,
    'W',	"	wear armor",				TRUE,
    'T',	"	take armor off",			TRUE,
    'P',	"	put on ring",				TRUE,
    'R',	"	remove ring",				TRUE,
    'd',	"	drop object",				TRUE,
    'c',	"	call object",				TRUE,
    ')',	"	print current weapon",			TRUE,
    ']',	"	print current armor",			TRUE,
    '=',	"	print current rings",			TRUE,
    '@',	"	print current stats",			TRUE,
    'D',	"	recall what's been discovered",		TRUE,
    'o',	"	examine/set options",			TRUE,
    CTRL('R'),	"	redraw screen",				TRUE,
    CTRL('P'),	"	repeat last message",			TRUE,
    ESCAPE,	"	cancel command",			TRUE,
    '!',	"	shell escape",				TRUE,
    'S',	"	save game",				TRUE,
    'Q',	"	quit",					TRUE,
    'v',	"	print version number",			FALSE,
    0,		NULL
};

#ifdef TIOCGLTC
struct ltchars Ltc;		/* needed to change ^Y to not be suspchar */
#endif
