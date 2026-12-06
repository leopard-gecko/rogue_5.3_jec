/*
 * global variable initializaton
 *
 * @(#)init.c	X.XX (Berkeley) XX/XX/XX
 */

#include <curses.h>
#include <ctype.h>
#include "rogue.h"
#include "jec/language.h"
#include "jec/unicode_text.h"

/*
 * init_player:
 *	Roll her up
 */
init_player()
{
    register THING *obj;

    Pstats = Max_stats;
    Food_left = HUNGERTIME;
    /*
     * Give him some food
     */
    obj = new_item();
    obj->o_type = FOOD;
    obj->o_damage = obj->o_hurldmg = "0x0";
    obj->o_count = 1;
    add_pack(obj, TRUE);
    /*
     * And his suit of armor
     */
    obj = new_item();
    obj->o_type = ARMOR;
    obj->o_which = RING_MAIL;
    obj->o_damage = obj->o_hurldmg = "0x0";
    obj->o_arm = A_class[RING_MAIL] - 1;
    obj->o_flags |= ISKNOW;
    obj->o_count = 1;
    Cur_armor = obj;
    add_pack(obj, TRUE);
    /*
     * Give him his weaponry.  First a mace.
     */
    obj = new_item();
    init_weapon(obj, MACE);
    obj->o_hplus = 1;
    obj->o_dplus = 1;
    obj->o_flags |= ISKNOW;
    add_pack(obj, TRUE);
    Cur_weapon = obj;
    /*
     * Now a +1 bow
     */
    obj = new_item();
    init_weapon(obj, BOW);
    obj->o_hplus = 1;
    obj->o_flags |= ISKNOW;
    add_pack(obj, TRUE);
    /*
     * Now some arrows
     */
    obj = new_item();
    init_weapon(obj, ARROW);
    obj->o_count = rnd(15) + 25;
    obj->o_flags |= ISKNOW;
    add_pack(obj, TRUE);
}

/*
 * Contains defintions and functions for dealing with things like
 * potions and scrolls
 */

static char *Rainbow[] = {
    JSTR_STATIC("こはく色", "amber"),
    JSTR_STATIC("淡い青緑色", "aquamarine"),
    JSTR_STATIC("黒色", "black"),
    JSTR_STATIC("青色", "blue"),
    JSTR_STATIC("茶色", "brown"),
    JSTR_STATIC("透明", "clear"),
    JSTR_STATIC("深紅色", "crimson"),
    JSTR_STATIC("水色", "cyan"),
    JSTR_STATIC("ベージュ色", "ecru"),
    JSTR_STATIC("金色", "gold"),
    JSTR_STATIC("緑色", "green"),
    JSTR_STATIC("灰色", "grey"),
    JSTR_STATIC("赤紫色", "magenta"),
    JSTR_STATIC("オレンジ色", "orange"),
    JSTR_STATIC("ピンク色", "pink"),
    JSTR_STATIC("格子柄", "plaid"),
    JSTR_STATIC("紫色", "purple"),
    JSTR_STATIC("赤色", "red"),
    JSTR_STATIC("銀色", "silver"),
    JSTR_STATIC("淡い茶色", "tan"),
    JSTR_STATIC("みかん色", "tangerine"),
    JSTR_STATIC("淡褐色", "topaz"),
    JSTR_STATIC("青緑色", "turquoise"),
    JSTR_STATIC("朱色", "vermilion"),
    JSTR_STATIC("すみれ色", "violet"),
    JSTR_STATIC("白色", "white"),
    JSTR_STATIC("黄色", "yellow"),
};

#define NCOLORS (sizeof Rainbow / sizeof (char *))

static char *Sylls[] = {
    "a", "ab", "ag", "aks", "ala", "an", "app", "arg", "arze", "ash",
    "bek", "bie", "bit", "bjor", "blu", "bot", "bu", "byt", "comp",
    "con", "cos", "cre", "dalf", "dan", "den", "do", "e", "eep", "el",
    "eng", "er", "ere", "erk", "esh", "evs", "fa", "fid", "fri", "fu",
    "gan", "gar", "glen", "gop", "gre", "ha", "hyd", "i", "ing", "ip",
    "ish", "it", "ite", "iv", "jo", "kho", "kli", "klis", "la", "lech",
    "mar", "me", "mi", "mic", "mik", "mon", "mung", "mur", "nej",
    "nelg", "nep", "ner", "nes", "nes", "nih", "nin", "o", "od", "ood",
    "org", "orn", "ox", "oxy", "pay", "ple", "plu", "po", "pot",
    "prok", "re", "rea", "rhov", "ri", "ro", "rog", "rok", "rol", "sa",
    "san", "sat", "sef", "seh", "shu", "ski", "sna", "sne", "snik",
    "sno", "so", "sol", "sri", "sta", "sun", "ta", "tab", "tem",
    "ther", "ti", "tox", "trol", "tue", "turs", "u", "ulk", "um", "un",
    "uni", "ur", "val", "viv", "vly", "vom", "wah", "wed", "werg",
    "wex", "whon", "wun", "xo", "y", "yot", "yu", "zant", "zeb", "zim",
    "zok", "zon", "zum",
};

/* The Japanese spellings are adopted index-for-index from Rogue 5.4.5
 * JEC.  English syllables and all RNG draws remain those of original 5.3.
 * Save only syllable IDs and word lengths; regenerate display names on demand. */
static const char *Sylls_ja[] = {
    "ア", "アブ", "アグ", "アクス", "アラ", "アン", "アプ", "アーグ",
    "アーゼ", "アッシュ", "ベク", "ビー", "ビット", "ビジョー", "ブル", "ボット",
    "ブ", "バイト", "コンプ", "コン", "コス", "クレ", "ダルフ", "ダン",
    "デン", "ド", "エ", "イープ", "エル", "エング", "エー", "エレ",
    "イーク", "エッシュ", "エブス", "ファ", "フィッド", "フライ", "フー", "ガン",
    "ガー", "グレン", "ゴップ", "グレ", "ハー", "ヒド", "イ", "イング",
    "イップ", "イッシュ", "イット", "アイト", "イブ", "ジョー", "コー", "クリ",
    "クリス", "ラー", "レック", "マー", "メ", "マイ", "マイク", "ミク",
    "モン", "ムング", "マー", "ネジュ", "ネルグ", "ネップ", "ナー", "ネス",
    "ネス", "ニー", "ニン", "オ", "オッド", "オード", "オーグ", "オルン",
    "オックス", "オキシー", "ペイ", "プル", "プルー", "ポ", "ポット", "プロック",
    "リ", "レー", "ロブ", "リー", "ロ", "ログ", "ロク", "ロル",
    "サ", "サン", "サット", "セフ", "ゼー", "シュ", "スキ", "スネイ",
    "スネ", "スニック", "スノ", "ソ", "ソル", "スリ", "スタ", "サン",
    "タ", "タブ", "テム", "ザー", "ティ", "トックス", "トロール", "チュー",
    "ターズ", "ウ", "ウルク", "ウム", "ウン", "ウニ", "アー", "ヴァル",
    "ヴィヴ", "ヴライ", "ヴォム", "ワー", "ウェド", "ワーグ", "ウェックス", "ホン",
    "ウン", "クソー", "イ", "ヨット", "ユ", "ザント", "ゼブ", "ジム",
    "ゾック", "ゾン", "ズム",
};



typedef struct {
    char	*st_name;
    int		st_value;
} STONE;

static STONE Stones[] = {
    { JSTR_STATIC("めのう", "agate"),		 25},
    { JSTR_STATIC("アレキサンドライト", "alexandrite"),	 40},
    { JSTR_STATIC("紫水晶", "amethyst"),	 50},
    { JSTR_STATIC("カーネリアン", "carnelian"),	 40},
    { JSTR_STATIC("ダイヤ", "diamond"),	300},
    { JSTR_STATIC("エメラルド", "emerald"),	300},
    { JSTR_STATIC("ゲルマニウム", "germanium"),	225},
    { JSTR_STATIC("御影石", "granite"),	  5},
    { JSTR_STATIC("ざくろ石", "garnet"),		 50},
    { JSTR_STATIC("ひすい", "jade"),		150},
    { JSTR_STATIC("クリプトナイト", "kryptonite"),	300},
    { JSTR_STATIC("るり", "lapis lazuli"),	 50},
    { JSTR_STATIC("月長石", "moonstone"),	 50},
    { JSTR_STATIC("黒曜石", "obsidian"),	 15},
    { JSTR_STATIC("オニキス", "onyx"),		 60},
    { JSTR_STATIC("オパール", "opal"),		200},
    { JSTR_STATIC("真珠", "pearl"),		220},
    { JSTR_STATIC("ペリドット", "peridot"),	 63},
    { JSTR_STATIC("ルビー", "ruby"),		350},
    { JSTR_STATIC("サファイア", "sapphire"),	285},
    { JSTR_STATIC("安タンタル石", "stibotantalite"),	200},
    { JSTR_STATIC("虎目石", "tiger eye"),	 50},
    { JSTR_STATIC("トパーズ", "topaz"),		 60},
    { JSTR_STATIC("トルコ石", "turquoise"),	 70},
    { JSTR_STATIC("ターフェアイト", "taaffeite"),	300},
    { JSTR_STATIC("ジルコン", "zircon"),		 80},
};

#define NSTONES (sizeof Stones / sizeof (STONE))

static char *Wood[] = {
    JSTR_STATIC("アボカド", "avocado wood"),
    JSTR_STATIC("バルサ", "balsa"),
    JSTR_STATIC("竹", "bamboo"),
    JSTR_STATIC("バニヤン", "banyan"),
    JSTR_STATIC("白樺", "birch"),
    JSTR_STATIC("杉", "cedar"),
    JSTR_STATIC("桜", "cherry"),
    JSTR_STATIC("辰砂", "cinnibar"),
    JSTR_STATIC("糸杉", "cypress"),
    JSTR_STATIC("ハナミズキ", "dogwood"),
    JSTR_STATIC("流木", "driftwood"),
    JSTR_STATIC("黒檀", "ebony"),
    JSTR_STATIC("楡", "elm"),
    JSTR_STATIC("ユーカリ", "eucalyptus"),
    JSTR_STATIC("堕落", "fall"),
    JSTR_STATIC("ツガ", "hemlock"),
    JSTR_STATIC("ヒイラギ", "holly"),
    JSTR_STATIC("鉄樹", "ironwood"),
    JSTR_STATIC("ククイノキ", "kukui wood"),
    JSTR_STATIC("マホガニー", "mahogany"),
    JSTR_STATIC("マンザニータ", "manzanita"),
    JSTR_STATIC("楓", "maple"),
    JSTR_STATIC("樫", "oaken"),
    JSTR_STATIC("柿", "persimmon wood"),
    JSTR_STATIC("ピーカン", "pecan"),
    JSTR_STATIC("松", "pine"),
    JSTR_STATIC("ポプラ", "poplar"),
    JSTR_STATIC("アメリカ杉", "redwood"),
    JSTR_STATIC("紫檀", "rosewood"),
    JSTR_STATIC("トウヒ", "spruce"),
    JSTR_STATIC("チーク", "teak"),
    JSTR_STATIC("胡桃", "walnut"),
    JSTR_STATIC("ゼブラウッド", "zebrawood"),
};

#define NWOOD (sizeof Wood / sizeof (char *))

static char *Metal[] = {
    JSTR_STATIC("アルミニウム", "aluminum"),
    JSTR_STATIC("ベリリウム", "beryllium"),
    JSTR_STATIC("骨", "bone"),
    JSTR_STATIC("真ちゅう", "brass"),
    JSTR_STATIC("青銅", "bronze"),
    JSTR_STATIC("銅", "copper"),
    JSTR_STATIC("琥珀金", "electrum"),
    JSTR_STATIC("金", "gold"),
    JSTR_STATIC("鉄", "iron"),
    JSTR_STATIC("鉛", "lead"),
    JSTR_STATIC("マグネシウム", "magnesium"),
    JSTR_STATIC("水銀", "mercury"),
    JSTR_STATIC("ニッケル", "nickel"),
    JSTR_STATIC("ピューター", "pewter"),
    JSTR_STATIC("プラチナ", "platinum"),
    JSTR_STATIC("鋼鉄", "steel"),
    JSTR_STATIC("銀", "silver"),
    JSTR_STATIC("シリコン", "silicon"),
    JSTR_STATIC("すず", "tin"),
    JSTR_STATIC("チタン", "titanium"),
    JSTR_STATIC("タングステン", "tungsten"),
    JSTR_STATIC("亜鉛", "zinc"),
};

#define NMETAL (sizeof Metal / sizeof (char *))

/* Bilingual raw materials. Source words and ordering follow 5.4.5 JEC. */
struct jec_name_pair { const char *ja; const char *en; };
static const struct jec_name_pair jec_rainbow[] = {
    {"こはく色", "amber"},
    {"淡い青緑色", "aquamarine"},
    {"黒色", "black"},
    {"青色", "blue"},
    {"茶色", "brown"},
    {"透明", "clear"},
    {"深紅色", "crimson"},
    {"水色", "cyan"},
    {"ベージュ色", "ecru"},
    {"金色", "gold"},
    {"緑色", "green"},
    {"灰色", "grey"},
    {"赤紫色", "magenta"},
    {"オレンジ色", "orange"},
    {"ピンク色", "pink"},
    {"格子柄", "plaid"},
    {"紫色", "purple"},
    {"赤色", "red"},
    {"銀色", "silver"},
    {"淡い茶色", "tan"},
    {"みかん色", "tangerine"},
    {"淡褐色", "topaz"},
    {"青緑色", "turquoise"},
    {"朱色", "vermilion"},
    {"すみれ色", "violet"},
    {"白色", "white"},
    {"黄色", "yellow"},
};
static const struct jec_name_pair jec_stones[] = {
    {"めのう", "agate"},
    {"アレキサンドライト", "alexandrite"},
    {"紫水晶", "amethyst"},
    {"カーネリアン", "carnelian"},
    {"ダイヤ", "diamond"},
    {"エメラルド", "emerald"},
    {"ゲルマニウム", "germanium"},
    {"御影石", "granite"},
    {"ざくろ石", "garnet"},
    {"ひすい", "jade"},
    {"クリプトナイト", "kryptonite"},
    {"るり", "lapis lazuli"},
    {"月長石", "moonstone"},
    {"黒曜石", "obsidian"},
    {"オニキス", "onyx"},
    {"オパール", "opal"},
    {"真珠", "pearl"},
    {"ペリドット", "peridot"},
    {"ルビー", "ruby"},
    {"サファイア", "sapphire"},
    {"安タンタル石", "stibotantalite"},
    {"虎目石", "tiger eye"},
    {"トパーズ", "topaz"},
    {"トルコ石", "turquoise"},
    {"ターフェアイト", "taaffeite"},
    {"ジルコン", "zircon"},
};
static const struct jec_name_pair jec_wood[] = {
    {"アボカド", "avocado wood"},
    {"バルサ", "balsa"},
    {"竹", "bamboo"},
    {"バニヤン", "banyan"},
    {"白樺", "birch"},
    {"杉", "cedar"},
    {"桜", "cherry"},
    {"辰砂", "cinnibar"},
    {"糸杉", "cypress"},
    {"ハナミズキ", "dogwood"},
    {"流木", "driftwood"},
    {"黒檀", "ebony"},
    {"楡", "elm"},
    {"ユーカリ", "eucalyptus"},
    {"堕落", "fall"},
    {"ツガ", "hemlock"},
    {"ヒイラギ", "holly"},
    {"鉄樹", "ironwood"},
    {"ククイノキ", "kukui wood"},
    {"マホガニー", "mahogany"},
    {"マンザニータ", "manzanita"},
    {"楓", "maple"},
    {"樫", "oaken"},
    {"柿", "persimmon wood"},
    {"ピーカン", "pecan"},
    {"松", "pine"},
    {"ポプラ", "poplar"},
    {"アメリカ杉", "redwood"},
    {"紫檀", "rosewood"},
    {"トウヒ", "spruce"},
    {"チーク", "teak"},
    {"胡桃", "walnut"},
    {"ゼブラウッド", "zebrawood"},
};
static const struct jec_name_pair jec_metal[] = {
    {"アルミニウム", "aluminum"},
    {"ベリリウム", "beryllium"},
    {"骨", "bone"},
    {"真ちゅう", "brass"},
    {"青銅", "bronze"},
    {"銅", "copper"},
    {"琥珀金", "electrum"},
    {"金", "gold"},
    {"鉄", "iron"},
    {"鉛", "lead"},
    {"マグネシウム", "magnesium"},
    {"水銀", "mercury"},
    {"ニッケル", "nickel"},
    {"ピューター", "pewter"},
    {"プラチナ", "platinum"},
    {"鋼鉄", "steel"},
    {"銀", "silver"},
    {"シリコン", "silicon"},
    {"すず", "tin"},
    {"チタン", "titanium"},
    {"タングステン", "tungsten"},
    {"亜鉛", "zinc"},
};

static char *jec_remap_name(const char *old, const struct jec_name_pair *names, int count)
{
    int i;
    if (old == NULL) return NULL;
    for (i = 0; i < count; i++)
        if (strcmp(old, names[i].ja) == 0 || strcmp(old, names[i].en) == 0)
            return (char *)JSTR(names[i].ja, names[i].en);
    return (char *)old;  /* Preserve unknown labels from older saved games. */
}
#define NAMES_N(a) ((int)(sizeof(a)/sizeof((a)[0])))

void
jrogue_apply_init_language(void)
{
    int i;
    for (i = 0; i < NAMES_N(jec_rainbow); ++i)
        Rainbow[i] = (char *)JSTR(jec_rainbow[i].ja, jec_rainbow[i].en);
    for (i = 0; i < NAMES_N(jec_stones); ++i)
        Stones[i].st_name = (char *)JSTR(jec_stones[i].ja, jec_stones[i].en);
    for (i = 0; i < NAMES_N(jec_wood); ++i)
        Wood[i] = (char *)JSTR(jec_wood[i].ja, jec_wood[i].en);
    for (i = 0; i < NAMES_N(jec_metal); ++i)
        Metal[i] = (char *)JSTR(jec_metal[i].ja, jec_metal[i].en);
    for (i = 0; i < MAXPOTIONS; ++i)
        P_colors[i] = jec_remap_name(P_colors[i], jec_rainbow, NAMES_N(jec_rainbow));
    for (i = 0; i < MAXRINGS; ++i)
        R_stones[i] = jec_remap_name(R_stones[i], jec_stones, NAMES_N(jec_stones));
    for (i = 0; i < MAXSTICKS; ++i) {
        if (Ws_type[i] != NULL) {
            if (strcmp(Ws_type[i], "staff") == 0 || strcmp(Ws_type[i], "つえ") == 0)
                Ws_type[i] = (char *)JSTR("つえ", "staff");
            else if (strcmp(Ws_type[i], "wand") == 0 || strcmp(Ws_type[i], "魔法の棒") == 0)
                Ws_type[i] = (char *)JSTR("魔法の棒", "wand");
            if (strcmp(Ws_type[i], JSTR("つえ", "staff")) == 0)
                Ws_made[i] = jec_remap_name(Ws_made[i], jec_wood, NAMES_N(jec_wood));
            else
                Ws_made[i] = jec_remap_name(Ws_made[i], jec_metal, NAMES_N(jec_metal));
        }
    }
}
/* Keep version-1 portable saves identical across display languages.
 * Only appearance strings are canonicalized to original 5.3 English;
 * the original record layout, order and item probabilities are unchanged. */
static const char *
jec_appearance_en(const char *value, const struct jec_name_pair *names, int count)
{
    int i;
    if (value == NULL) return NULL;
    for (i = 0; i < count; ++i)
        if (strcmp(value, names[i].ja) == 0 || strcmp(value, names[i].en) == 0)
            return names[i].en;
    return value;
}

const char *
jrogue_save_appearance_english(const char *value, int kind)
{
    if (kind == 1) return jec_appearance_en(value, jec_rainbow, NAMES_N(jec_rainbow));
    if (kind == 2) return jec_appearance_en(value, jec_stones, NAMES_N(jec_stones));
    if (kind == 3) {
        const char *wood = jec_appearance_en(value, jec_wood, NAMES_N(jec_wood));
        if (wood != value) return wood;
        return jec_appearance_en(value, jec_metal, NAMES_N(jec_metal));
    }
    if (kind == 4) {
        if (value == NULL) return NULL;
        if (strcmp(value, "つえ") == 0 || strcmp(value, "staff") == 0) return "staff";
        if (strcmp(value, "魔法の棒") == 0 || strcmp(value, "wand") == 0) return "wand";
    }
    return value;
}

#undef NAMES_N

#define MAX3(a,b,c)	(a > b ? (a > c ? a : c) : (b > c ? b : c))

static bool Used[MAX3(NCOLORS, NSTONES, NWOOD)];

/*
 * init_colors:
 *	Initialize the potion color scheme for this time
 */
init_colors()
{
    register int i, j;

    for (i = 0; i < NCOLORS; i++)
	Used[i] = FALSE;
    for (i = 0; i < MAXPOTIONS; i++)
    {
	do
	    j = rnd(NCOLORS);
	until (!Used[j]);
	Used[j] = TRUE;
	P_colors[i] = Rainbow[j];
    }
}

/*
 * init_names:
 *	Generate the names of the various scrolls
 */
#define MAXNAME	40	/* Max number of characters in a name */

/* Recreate exactly the original 5.3 English title, including empty
 * suffix words (if its 40-character syllable limit was exhausted). The
 * Japanese title follows the phase18 shared-ID katakana prefix rule and
 * stops only at syllable boundaries before reaching 30 terminal cells.
 * This function never draws any random numbers. */
int
jrogue_scroll_syllable_count(void)
{
    return (int)(sizeof Sylls / sizeof Sylls[0]);
}

int
jrogue_rebuild_scroll_names(void)
{
    int i, w, k, id, used, ja_cells, stopped, ja_words, word_started;
    char english[MAXNAME + JEC_SCROLL_MAX_WORDS + 2];
    char japanese[256];
    char *ep, *jp, *en, *ja;
    const char *sp, *kana;
    size_t nbytes;

    for (i = 0; i < MAXSCROLLS; ++i)
    {
        int words = Jec_scroll_words[i];
        if (words == 0) continue; /* Before initial creation. */
        if (words < 2 || words > JEC_SCROLL_MAX_WORDS) return FALSE;
        ep = english;
        jp = japanese;
        used = 0;
        ja_cells = 0;
        stopped = FALSE;
        ja_words = 0;
        for (w = 0; w < words; ++w)
        {
            int n = Jec_scroll_word_syllables[i][w];
            if (n < 0 || n > 3 || used + n > JEC_SCROLL_MAX_SYLLABLES)
                return FALSE;
            word_started = FALSE;
            for (k = 0; k < n; ++k)
            {
                id = Jec_scroll_syllable_ids[i][used++];
                if (id < 0 || id >= jrogue_scroll_syllable_count())
                    return FALSE;
                sp = Sylls[id];
                nbytes = strlen(sp);
                if (ep + nbytes >= english + sizeof english) return FALSE;
                memcpy(ep, sp, nbytes);
                ep += nbytes;
                if (!stopped)
                {
                    int cells;
                    kana = Sylls_ja[id];
                    nbytes = strlen(kana);
                    cells = jrogue_text_width(kana);
                    if (ja_cells + cells +
                        (ja_words && !word_started ? 1 : 0) > 30 ||
                        (size_t)(jp - japanese) + nbytes + 2 >= sizeof japanese)
                        stopped = TRUE;
                    else
                    {
                        if (ja_words && !word_started)
                        {
                            *jp++ = ' ';
                            ++ja_cells;
                        }
                        memcpy(jp, kana, nbytes);
                        jp += nbytes;
                        ja_cells += cells;
                        word_started = TRUE;
                    }
                }
            }
            if (word_started) ++ja_words;
            if (ep >= english + sizeof english - 1) return FALSE;
            *ep++ = ' '; /* Exactly as original 5.3, even an empty word. */
        }
        if (used == 0) return FALSE;
        *--ep = '\0'; /* Original 5.3 removes the final separator only. */
        *jp = '\0';
        en = (char *)malloc((unsigned)strlen(english) + 1);
        ja = (char *)malloc((unsigned)strlen(japanese) + 1);
        if (en == NULL || ja == NULL)
        {
            if (en) free(en);
            if (ja) free(ja);
            return FALSE;
        }
        strcpy(en, english);
        strcpy(ja, japanese);
        if (S_names[i]) free(S_names[i]);
        if (S_names_ja[i]) free(S_names_ja[i]);
        S_names[i] = en;
        S_names_ja[i] = ja;
    }
    return TRUE;
}

/* Generate IDs while executing the ORIGINAL 5.3 sequence of RNG calls and
 * buffer-length decisions. Rebuilding the two display strings is deterministic
 * and deliberately happens only after all the draws. */
init_names()
{
    register int nsyl;
    register char *cp, *sp;
    register int i, nwords, syll_id, w, used;

    for (i = 0; i < MAXSCROLLS; i++)
    {
        cp = Prbuf;
        used = 0;
        nwords = rnd(4) + 2; /* Original 5.3, NOT 5.4.5's rnd(3). */
        Jec_scroll_words[i] = nwords;
        for (w = 0; w < nwords; ++w)
        {
            nsyl = rnd(3) + 1;
            Jec_scroll_word_syllables[i][w] = 0;
            while (nsyl--)
            {
                syll_id = rnd((sizeof Sylls) / (sizeof (char *)));
                sp = Sylls[syll_id];
                if (&cp[strlen(sp)] > &Prbuf[MAXNAME])
                    break;
                Jec_scroll_syllable_ids[i][used++] = syll_id;
                ++Jec_scroll_word_syllables[i][w];
                while (*sp) *cp++ = *sp++;
            }
            *cp++ = ' ';
        }
        *--cp = '\0';
    }
    (void)jrogue_rebuild_scroll_names();
}

/*
 * init_stones:
 *	Initialize the ring stone setting scheme for this time
 */
init_stones()
{
    register int i, j;

    for (i = 0; i < NSTONES; i++)
	Used[i] = FALSE;
    for (i = 0; i < MAXRINGS; i++)
    {
	do
	    j = rnd(NSTONES);
	until (!Used[j]);
	Used[j] = TRUE;
	R_stones[i] = Stones[j].st_name;
	Ring_info[i].oi_worth += Stones[j].st_value;
    }
}

/*
 * init_materials:
 *	Initialize the construction materials for wands and staffs
 */
init_materials()
{
    register int i, j;
    register char *str;
    static bool metused[NMETAL];

    for (i = 0; i < NWOOD; i++)
	Used[i] = FALSE;
    for (i = 0; i < NMETAL; i++)
	metused[i] = FALSE;
    for (i = 0; i < MAXSTICKS; i++)
    {
	for (;;)
	    if (rnd(2) == 0)
	    {
		j = rnd(NMETAL);
		if (!metused[j])
		{
		    Ws_type[i] = (char *)JSTR("魔法の棒", "wand");
		    str = Metal[j];
		    metused[j] = TRUE;
		    break;
		}
	    }
	    else
	    {
		j = rnd(NWOOD);
		if (!Used[j])
		{
		    Ws_type[i] = (char *)JSTR("つえ", "staff");
		    str = Wood[j];
		    Used[j] = TRUE;
		    break;
		}
	    }
	Ws_made[i] = str;
    }
}

#ifdef MASTER
#define	NT	NUMTHINGS, "things"
#define	MP	MAXPOTIONS, "potions"
#define	MS	MAXSCROLLS, "scrolls"
#define	MR	MAXRINGS, "rings"
#define	MWS	MAXSTICKS, "sticks"
#define	MW	MAXWEAPONS, "weapons"
#define	MA	MAXARMORS, "armor"
#else
#define	NT	NUMTHINGS
#define	MP	MAXPOTIONS
#define	MS	MAXSCROLLS
#define	MR	MAXRINGS
#define	MWS	MAXSTICKS
#define	MW	MAXWEAPONS
#define	MA	MAXARMORS
#endif

/*
 * init_probs:
 *	Initialize the probabilities for the various items
 */
init_probs()
{
    sumprobs(Things, NT);
    sumprobs(Pot_info, MP);
    sumprobs(Scr_info, MS);
    sumprobs(Ring_info, MR);
    sumprobs(Ws_info, MWS);
    sumprobs(Weap_info, MW);
    sumprobs(Arm_info, MA);
}

/*
 * sumprobs:
 *	Sum up the probabilities for items appearing
 */
sumprobs(info, bound
#ifdef MASTER
    , name
#endif
)
register struct obj_info *info;
int bound;
#ifdef MASTER
char *name;
#endif
{
    register int i;
    register struct obj_info *endp, *start;

    start = info;
    endp = info + bound;
    while (++info < endp)
	info->oi_prob += (info - 1)->oi_prob;
#ifdef MASTER
    badcheck(name, start, bound);
#endif
}

#ifdef MASTER
/*
 * badcheck:
 *	Check to see if a series of probabilities sums to 100
 */
badcheck(name, info, bound)
char *name;
register struct obj_info *info;
int bound;
{
    register struct obj_info *end;
    register int ch;

    if (info[bound - 1].oi_prob == 100)
	return;
    printf(JSTR("\n%sの出現確率が不正です（対象数：%d）：\n", "\nBad percentages for %s (bound = %d):\n"), name, bound);
    for (end = &info[bound]; info < end; info++)
	printf("%3d%% %s\n", info->oi_prob, info->oi_name);
    printf("%s",JSTR("［リターンを押してください］", "[hit RETURN to continue]"));
    fflush(stdout);
    while ((ch = getchar()) != '\n' && ch != EOF)
	continue;
}
#endif

/*
 * pick_color:
 *	If he is halucinating, pick a random color name and return it,
 *	otherwise return the given color.
 */
char *
pick_color(col)
char *col;
{
    return (on(Player, ISHALU) ? Rainbow[rnd(NCOLORS)] : col);
}
