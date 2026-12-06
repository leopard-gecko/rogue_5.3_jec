/* Rogue 5.3 JEC: relocatable, pointer-free game state, version 3.
 * Original save UI, save consumption and score codec are retained.
 * This module is deliberately independent of ELF, Mach-O and ASLR.
 * Saves are data records rather than copies of the process address space.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <limits.h>
#include <errno.h>
#ifdef _WIN32
#include <io.h>
#include <process.h>
#include "windows/rogue_windows_storage.h"
#include "windows/rogue_windows_lifecycle.h"
#else
#include <unistd.h>
#endif
#include <fcntl.h>
#include <sys/stat.h>
#include <signal.h>
#include <time.h>
#include <curses.h>
/* Darwin fortified headers macro-expand these legacy declarations. */
#ifdef __APPLE__
#undef strcpy
#undef strcat
#endif
#include "rogue.h"
#include "jec/save_portable.h"
#include "jec/display_timing.h"
#include "jec/language.h"
#include "jec/unicode_text.h"
/* Appearance strings are saved in canonical English. */
extern const char *jrogue_save_appearance_english(const char *value, int kind);
/* Only this module uses the system allocator for temporary byte buffers.
 * Actual game objects and persisted strings use the original arena. */
#undef malloc
#undef calloc
#undef free
extern char *rg_alloc(), *rg_calloc();
extern const char encstr[], statlist[];
extern char Vf_dmg[];
extern int reset_sc(), setup(), playit();

#define JEC_SAVE_MAX (2u * 1024u * 1024u)
#define JEC_SAVE_MAGIC "R53JEC3\0"
#define JEC_NODE_LIMIT 512
#define JEC_STRING_LIMIT 4096

struct bytes { unsigned char *p; size_t len, cap, at; int err; };
static void wb(struct bytes *b, unsigned x) {
    if (b->err) return;
    if (b->len >= JEC_SAVE_MAX) { b->err = 1; return; }
    if (b->len == b->cap) {
        size_t cap = b->cap ? b->cap * 2 : 32768;
        unsigned char *q = realloc(b->p, cap);
        if (!q) { b->err = 1; return; }
        b->p = q; b->cap = cap;
    }
    b->p[b->len++] = (unsigned char)x;
}
static void w32(struct bytes *b, int32_t x) {
    uint32_t u = (uint32_t)x; int k;
    for (k = 0; k < 4; ++k) wb(b, (unsigned)(u >> (8 * k)));
}
static void w64(struct bytes *b, int64_t x) {
    uint64_t u = (uint64_t)x; int k;
    for (k = 0; k < 8; ++k) wb(b, (unsigned)(u >> (8 * k)));
}
static unsigned rb(struct bytes *b) {
    if (b->err || b->at >= b->len) { b->err = 1; return 0; }
    return b->p[b->at++];
}
static int32_t r32(struct bytes *b) {
    uint32_t x = 0; int k;
    for (k = 0; k < 4; ++k) x |= (uint32_t)rb(b) << (8 * k);
    return (int32_t)x;
}
static int64_t r64(struct bytes *b) {
    uint64_t x = 0; int k;
    for (k = 0; k < 8; ++k) x |= (uint64_t)rb(b) << (8 * k);
    return (int64_t)x;
}
/* Windows x64 uses a 32-bit long, unlike most 64-bit Unix builds.
 * Reject unrepresentable 64-bit values instead of silently wrapping an
 * otherwise valid R53JEC3 v3 save. The on-disk encoding is unchanged. */
static long jec_read_long(struct bytes *b) {
    int64_t value = r64(b);
    if (value < (int64_t)LONG_MIN || value > (int64_t)LONG_MAX) {
        b->err = 1;
        return 0;
    }
    return (long)value;
}
static void wstring(struct bytes *b, const char *s) {
    size_t i, n = s ? strlen(s) : 0;
    if (n > JEC_STRING_LIMIT) { b->err = 1; return; }
    w32(b, s ? (int)n : -1);
    for (i = 0; i < n; ++i) wb(b, (unsigned char)s[i]);
}
static char *rstring(struct bytes *b) {
    int32_t n = r32(b); char *p; int i;
    if (n == -1) return NULL;
    if (n < 0 || n > JEC_STRING_LIMIT || (size_t)n > b->len - b->at) {
        b->err = 1; return NULL;
    }
    p = rg_alloc((unsigned)n + 1);
    if (!p) { b->err = 1; return NULL; }
    for (i = 0; i < n; ++i) p[i] = (char)rb(b);
    p[n] = '\0';
    return p;
}
static void rfixed(struct bytes *b, char *p, size_t cap) {
    char *s = rstring(b);
    if (b->err || !s) { b->err = 1; return; }
    if (strlen(s) >= cap) { b->err = 1; return; }
    strcpy(p, s);
    rg_free(s);
}
static void wcoord(struct bytes *b, coord p) { w32(b, p.x); w32(b, p.y); }
static coord rcoord(struct bytes *b) { coord p; p.x = r32(b); p.y = r32(b); return p; }
static void wstats(struct bytes *b, const struct stats *s) {
    w32(b, s->s_str); w64(b, s->s_exp); w32(b, s->s_lvl);
    w32(b, s->s_arm); w32(b, s->s_hpt); w32(b, s->s_maxhp);
    wstring(b, s->s_dmg);
}
static void rstats(struct bytes *b, struct stats *s) {
    s->s_str = (str_t)r32(b); s->s_exp = jec_read_long(b);
    s->s_lvl = r32(b); s->s_arm = r32(b);
    s->s_hpt = r32(b); s->s_maxhp = r32(b);
    s->s_dmg = rstring(b);
    if (s->s_lvl < 0 || s->s_lvl > 2000 || s->s_hpt < -10000 || s->s_maxhp < 0 ||
        s->s_maxhp > 10000 || !s->s_dmg || strlen(s->s_dmg) > 128) b->err = 1;
}
static void wroom(struct bytes *b, const struct room *r) {
    int k; wcoord(b, r->r_pos); wcoord(b, r->r_max); wcoord(b, r->r_gold);
    w32(b, r->r_goldval); w32(b, r->r_flags); w32(b, r->r_nexits);
    for (k = 0; k < 12; ++k) wcoord(b, r->r_exit[k]);
}
static void rroom(struct bytes *b, struct room *r) {
    int k; r->r_pos = rcoord(b); r->r_max = rcoord(b); r->r_gold = rcoord(b);
    r->r_goldval = r32(b); r->r_flags = r32(b); r->r_nexits = r32(b);
    for (k = 0; k < 12; ++k) r->r_exit[k] = rcoord(b);
    if (r->r_nexits < 0 || r->r_nexits > 12) b->err = 1;
}
static int roomid(const struct room *r) {
    int i; if (!r) return 0;
    for (i = 0; i < MAXROOMS; ++i) if (r == &Rooms[i]) return 1 + i;
    for (i = 0; i < MAXPASS; ++i) if (r == &Passages[i]) return 1 + MAXROOMS + i;
    return -1;
}
static struct room *roomptr(int i) {
    if (i == 0) return NULL;
    if (i >= 1 && i <= MAXROOMS) return &Rooms[i-1];
    if (i > MAXROOMS && i <= MAXROOMS + MAXPASS) return &Passages[i-1-MAXROOMS];
    return NULL;
}
struct nodemap { THING *p[JEC_NODE_LIMIT+1]; int kind[JEC_NODE_LIMIT+1]; int n; };
static int nodeid(const struct nodemap *m, const THING *p) {
    int i; if (!p) return 0;
    for (i=1;i<=m->n;++i) if (m->p[i]==p) return i;
    return -1;
}
static void addlist(struct nodemap *m, THING *p, int kind, struct bytes *b) {
    THING *prevp=NULL;
    while (p && !b->err) {
        int id=nodeid(m,p);
        if (id != -1 || m->n >= JEC_NODE_LIMIT || p->l_prev != prevp) {
            b->err = 1; return;
        }
        m->p[++m->n]=p; m->kind[m->n]=kind;
        prevp=p; p=next(p);
    }
}
static void mapnodes(struct nodemap *m, struct bytes *b) {
    int i;
    memset(m,0,sizeof *m);
    addlist(m,Pack,1,b); addlist(m,Lvl_obj,1,b); addlist(m,Mlist,2,b);
    for (i=1;i<=m->n && !b->err;++i)
        if (m->kind[i] == 2) addlist(m,m->p[i]->t_pack,1,b);
}
/* Encoded dest: 0=null, 1=hero, 2.. room gold, 1000+object ID. */
static int destid(const struct nodemap *m, const coord *p) {
    int i; if (!p) return 0;
    if (p == &Hero) return 1;
    for(i=0;i<MAXROOMS;++i) if(p==&Rooms[i].r_gold) return 2+i;
    for(i=0;i<MAXPASS;++i) if(p==&Passages[i].r_gold) return 2+MAXROOMS+i;
    for(i=1;i<=m->n;++i) if(m->kind[i]==1 && p==&m->p[i]->o_pos) return 1000+i;
    return -1;
}
static coord *destptr(const struct nodemap *m, int id) {
    if (id==0) return NULL;
    if (id==1) return &Hero;
    if (id>=2 && id<2+MAXROOMS) return &Rooms[id-2].r_gold;
    if (id>=2+MAXROOMS && id<2+MAXROOMS+MAXPASS)
        return &Passages[id-2-MAXROOMS].r_gold;
    if (id>=1001 && id<=1000+m->n && m->kind[id-1000]==1)
        return &m->p[id-1000]->o_pos;
    return NULL;
}
static void wnode(struct bytes *b, const struct nodemap *m, int i) {
    THING *p=m->p[i]; int id;
    w32(b,m->kind[i]); w32(b,nodeid(m,next(p)));
    if(m->kind[i]==1) {
        w32(b,p->o_type); wcoord(b,p->o_pos);
        w32(b,p->o_launch); w32(b,p->o_packch);
        wstring(b,p->o_damage); wstring(b,p->o_hurldmg);
        w32(b,p->o_count); w32(b,p->o_which); w32(b,p->o_hplus);
        w32(b,p->o_dplus); w32(b,p->o_arm); w32(b,p->o_flags);
        w32(b,p->o_group); wstring(b,p->o_label);
    } else {
        wcoord(b,p->t_pos); w32(b,p->t_turn); w32(b,p->t_type);
        w32(b,p->t_disguise); w32(b,p->t_oldch);
        id=destid(m,p->t_dest); if(id<0) b->err=1; w32(b,id);
        w32(b,p->t_flags); wstats(b,&p->t_stats);
        id=roomid(p->t_room); if(id<0)b->err=1; w32(b,id);
        id=nodeid(m,p->t_pack); if(id<0)b->err=1; w32(b,id);
    }
}
static int validitem(const THING *p) {
    switch(p->o_type) {
    case POTION: return p->o_which>=0 && p->o_which<MAXPOTIONS;
    case SCROLL: return p->o_which>=0 && p->o_which<MAXSCROLLS;
    case FOOD: return 1;
    case WEAPON: return p->o_which>=0 && p->o_which<=MAXWEAPONS;
    case ARMOR: return p->o_which>=0 && p->o_which<MAXARMORS;
    case RING: return p->o_which>=0 && p->o_which<MAXRINGS;
    case STICK: return p->o_which>=0 && p->o_which<MAXSTICKS;
    case AMULET: case GOLD: return 1;
    default: return 0;
    }
}
static void rnode(struct bytes *b, struct nodemap *m, int i, int *nextid, int *dest, int *packid) {
    THING *p=m->p[i];
    m->kind[i]=r32(b); nextid[i]=r32(b);
    if(m->kind[i]==1) {
        p->o_type=r32(b); p->o_pos=rcoord(b);
        p->o_launch=r32(b); p->o_packch=r32(b);
        p->o_damage=rstring(b); p->o_hurldmg=rstring(b);
        p->o_count=r32(b); p->o_which=r32(b); p->o_hplus=r32(b);
        p->o_dplus=r32(b); p->o_arm=r32(b); p->o_flags=r32(b);
        p->o_group=r32(b); p->o_label=rstring(b);
        if (!validitem(p) ||
            ((p->o_type != GOLD) && (!p->o_damage || !p->o_hurldmg)) ||
            p->o_count<0 || p->o_count>100000 ||
            nextid[i]<0 || nextid[i]>m->n) b->err=1;
    } else if(m->kind[i]==2) {
        p->t_pos=rcoord(b); p->t_turn=r32(b); p->t_type=r32(b);
        p->t_disguise=r32(b); p->t_oldch=r32(b); dest[i]=r32(b);
        p->t_flags=r32(b); rstats(b,&p->t_stats);
        { int ri=r32(b); p->t_room=roomptr(ri); if(ri && !p->t_room)b->err=1; }
        packid[i]=r32(b);
        if(p->t_type<'A'||p->t_type>'Z'||nextid[i]<0||nextid[i]>m->n||
            packid[i]<0||packid[i]>m->n) b->err=1;
    } else b->err=1;
}
static uint64_t checksum(const unsigned char *p, size_t n) {
    uint64_t h=UINT64_C(14695981039346656037); size_t i;
    for (i=0;i<n;++i) { h ^= p[i]; h *= UINT64_C(1099511628211); }
    return h;
}
#define W(x) w32(&b,(int32_t)(x))
#define R(x) do { (x)=r32(&b); } while(0)
#define WL(x) w64(&b,(int64_t)(x))
#define RL(x) do { (x)=jec_read_long(&b); } while(0)
/* Player state, including original option flags and turn counters. */
#define FLAGS(X) \
 X(After) X(Amulet) X(Door_stop) X(Fight_flush) X(Firstmove) \
 X(Has_hit) X(Inv_describe) X(Jump) X(Kamikaze) X(Lower_msg) \
 X(Move_on) X(Msg_esc) X(Noscore) X(Passgo) X(Playing) \
 X(Q_comm) X(Running) X(Save_msg) X(See_floor) X(Seenstairs) \
 X(Stat_msg) X(Terse) X(To_death) X(Tombstone)
#define COUNTERS(X) \
 X(Count) X(Food_left) X(Hungry_state) X(Inpack) X(Inv_type) \
 X(Lastscore) X(Level) X(Max_hit) X(Max_level) X(Mpos) \
 X(N_objs) X(No_command) X(No_food) X(No_move) X(Ntraps) \
 X(Purse) X(Quiet) X(Turn_left) X(Vf_hit)
#define WX(x) W(x);
#define RX(x) R(x);
static void write_info(struct bytes *b, struct obj_info *v, int n) {
    int i;
    for(i=0;i<n;++i) { w32(b,v[i].oi_prob); w32(b,v[i].oi_worth);
        w32(b,v[i].oi_know); wstring(b,v[i].oi_guess); }
}
static void read_info(struct bytes *b, struct obj_info *v, int n) {
    int i;
    for(i=0;i<n;++i) { v[i].oi_prob=r32(b); v[i].oi_worth=r32(b);
        v[i].oi_know=r32(b); v[i].oi_guess=rstring(b);
        if(v[i].oi_prob<0 || v[i].oi_prob>100000 ||
           v[i].oi_worth<0 || v[i].oi_worth>1000000) b->err=1; }
}
#define WINFO(v,n) write_info(&b,(v),(n))
#define RINFO(v,n) read_info(&b,(v),(n))
static int save_payload(struct bytes *unused, struct bytes *result) {
    struct bytes b={0}; struct nodemap *m; struct jec_delayed_action dl[JEC_MAX_DAEMONS];
    int i,j,ri,di;
    (void)unused;
    m=calloc(1,sizeof *m);
    if(!m) return 0;
    mapnodes(m,&b);
    if(!jec_get_daemons(dl)) b.err=1;
    W(5); W(3); /* Game version 5.3; independent save header version below. */
#define FWRITE(x) WX(x)
    FLAGS(FWRITE);
    COUNTERS(FWRITE);
#undef FWRITE
#ifdef MASTER
    W(Wizard);
#else
    W(0);
#endif
    WL(Dnum); WL(Seed);
    W(Dir_ch); W(Runch); W(Take);
    wstring(&b,Whoami); wstring(&b,Fruit); wstring(&b,Huh);
    for(i=0;i<26;++i) W(Pack_used[i]);
    wcoord(&b,Delta); wcoord(&b,Oldpos); wcoord(&b,Stairs);
    wstats(&b,&Max_stats);
    wcoord(&b,Player.t_pos); W(Player.t_turn); W(Player.t_type);
    W(Player.t_disguise); W(Player.t_oldch); W(Player.t_flags);
    wstats(&b,&Player.t_stats);
    ri=roomid(Player.t_room); if(ri<0)b.err=1; W(ri);
    ri=roomid(Oldrp); if(ri<0)b.err=1; W(ri);
    WINFO(Things,NUMTHINGS); WINFO(Arm_info,MAXARMORS);
    WINFO(Pot_info,MAXPOTIONS); WINFO(Ring_info,MAXRINGS);
    WINFO(Scr_info,MAXSCROLLS); WINFO(Weap_info,MAXWEAPONS+1);
    WINFO(Ws_info,MAXSTICKS);
    /* 5.4.5-style symbolic scroll titles: save IDs and word boundaries,
     * not translated strings. The word lengths additionally preserve the
     * original 5.3 possibility of a zero-syllable final word. */
    for(i=0;i<MAXSCROLLS;++i) {
        int w, k, total=0;
        W(Jec_scroll_words[i]);
        if(Jec_scroll_words[i]<2 || Jec_scroll_words[i]>JEC_SCROLL_MAX_WORDS)
            {b.err=1;break;}
        for(w=0;w<Jec_scroll_words[i];++w) {
            int n=Jec_scroll_word_syllables[i][w];
            if(n<0 || n>3 || total+n>JEC_SCROLL_MAX_SYLLABLES)
                {b.err=1;break;}
            W(n); total+=n;
        }
        if(total==0)b.err=1;
        for(k=0;k<total;++k) {
            int id=Jec_scroll_syllable_ids[i][k];
            if(id<0 || id>=jrogue_scroll_syllable_count())b.err=1;
            W(id);
        }
    }
    for(i=0;i<MAXPOTIONS;++i) wstring(&b,jrogue_save_appearance_english(P_colors[i],1));
    for(i=0;i<MAXRINGS;++i) wstring(&b,jrogue_save_appearance_english(R_stones[i],2));
    for(i=0;i<MAXSTICKS;++i) { wstring(&b,jrogue_save_appearance_english(Ws_made[i],3)); wstring(&b,jrogue_save_appearance_english(Ws_type[i],4)); }
    for(i=0;i<MAXROOMS;++i) wroom(&b,&Rooms[i]);
    for(i=0;i<MAXPASS;++i) wroom(&b,&Passages[i]);
    for(i=0;i<MAXLINES*MAXCOLS;++i) {
        W(Places[i].p_ch); W(Places[i].p_flags);
        di=nodeid(m,Places[i].p_monst); if(di<0)b.err=1; W(di);
    }
    for(i=0;i<8;++i) W(A_class[i]);
    for(i=0;i<26;++i) { W(Monsters[i].m_carry); W(Monsters[i].m_flags); }
    wstring(&b,Vf_dmg);
    W(jec_get_weapon_group());
    W(m->n);
    for(i=1;i<=m->n;++i) wnode(&b,m,i);
    di=nodeid(m,Pack); if(di<0)b.err=1; W(di);
    di=nodeid(m,Lvl_obj); if(di<0)b.err=1; W(di);
    di=nodeid(m,Mlist); if(di<0)b.err=1; W(di);
    di=nodeid(m,Cur_weapon); if(di<0)b.err=1; W(di);
    di=nodeid(m,Cur_armor); if(di<0)b.err=1; W(di);
    for(i=0;i<2;++i) { di=nodeid(m,Cur_ring[i]);if(di<0)b.err=1;W(di); }
    for(i=0;i<JEC_MAX_DAEMONS;++i) {
        W(dl[i].type); W(dl[i].callback); W(dl[i].arg); W(dl[i].time);
    }
    W(LINES); W(COLS);
    for(i=0;i<LINES && i<MAXLINES;++i)
        for(j=0;j<COLS && j<MAXCOLS;++j)
            w32(&b,(int32_t)mvinch(i,j));
    free(m);
    if(b.err) { free(b.p); return 0; }
    *result=b; return 1;
}
static int load_payload(struct bytes *src, unsigned int *saved_screen, int *sy, int *sx) {
    struct bytes b=*src; struct nodemap *m; struct jec_delayed_action dl[JEC_MAX_DAEMONS];
    int *nx,*de,*pk; int i,j,k,id,ri,group,magic,ver;
    m=calloc(1,sizeof *m); nx=calloc(JEC_NODE_LIMIT+1,sizeof(int));
    de=calloc(JEC_NODE_LIMIT+1,sizeof(int)); pk=calloc(JEC_NODE_LIMIT+1,sizeof(int));
    if(!m || !nx || !de || !pk) { free(m);free(nx);free(de);free(pk);return 0; }
    R(magic); R(ver); if(magic!=5 || ver!=3)b.err=1;
#define FREAD(x) RX(x)
    FLAGS(FREAD);
    COUNTERS(FREAD);
#undef FREAD
#ifdef MASTER
    R(Wizard);
#else
    { int iswiz; R(iswiz); if(iswiz)b.err=1; }
#endif
    RL(Dnum); RL(Seed);
    R(Dir_ch); R(Runch); R(Take);
    rfixed(&b,Whoami,MAXSTR); rfixed(&b,Fruit,MAXSTR);
    rfixed(&b,Huh,MAXSTR);
    for(i=0;i<26;++i) R(Pack_used[i]);
    Delta=rcoord(&b); Oldpos=rcoord(&b); Stairs=rcoord(&b);
    rstats(&b,&Max_stats);
    Player.t_pos=rcoord(&b); R(Player.t_turn); R(Player.t_type);
    R(Player.t_disguise); R(Player.t_oldch); R(Player.t_flags);
    rstats(&b,&Player.t_stats);
    R(ri); Player.t_room=roomptr(ri); if(ri && !Player.t_room)b.err=1;
    R(ri); Oldrp=roomptr(ri); if(ri && !Oldrp)b.err=1;
    RINFO(Things,NUMTHINGS); RINFO(Arm_info,MAXARMORS);
    RINFO(Pot_info,MAXPOTIONS); RINFO(Ring_info,MAXRINGS);
    RINFO(Scr_info,MAXSCROLLS); RINFO(Weap_info,MAXWEAPONS+1);
    RINFO(Ws_info,MAXSTICKS);
    /* Rebuild the display strings only after the entire save is validated.
     * Invalid counts/IDs cannot index the syllable table. */
    for(i=0;i<MAXSCROLLS;++i) {
        int w, k, total=0;
        R(Jec_scroll_words[i]);
        if(Jec_scroll_words[i]<2 || Jec_scroll_words[i]>JEC_SCROLL_MAX_WORDS)
            {b.err=1;break;}
        for(w=0;w<Jec_scroll_words[i];++w) {
            int n;
            R(n);
            if(n<0 || n>3 || total+n>JEC_SCROLL_MAX_SYLLABLES)
                {b.err=1;break;}
            Jec_scroll_word_syllables[i][w]=n;
            total+=n;
        }
        if(b.err || total==0) {b.err=1;break;}
        for(k=0;k<total;++k) {
            int id;
            R(id);
            if(id<0 || id>=jrogue_scroll_syllable_count())
                {b.err=1;break;}
            Jec_scroll_syllable_ids[i][k]=id;
        }
        if(b.err)break;
    }
    for(i=0;i<MAXPOTIONS;++i) P_colors[i]=rstring(&b);
    for(i=0;i<MAXRINGS;++i) R_stones[i]=rstring(&b);
    for(i=0;i<MAXSTICKS;++i) { Ws_made[i]=rstring(&b); Ws_type[i]=rstring(&b); }
    for(i=0;i<MAXROOMS;++i) rroom(&b,&Rooms[i]);
    for(i=0;i<MAXPASS;++i) rroom(&b,&Passages[i]);
    /* Read map monster IDs first; pointers are linked after nodes. */
    { int *mid=calloc(MAXLINES*MAXCOLS,sizeof(int));
      if(!mid)b.err=1;
      if(mid) {
          for(i=0;i<MAXLINES*MAXCOLS;++i) {
              R(Places[i].p_ch); R(Places[i].p_flags); R(mid[i]);
              if(mid[i]<0 || mid[i]>JEC_NODE_LIMIT)b.err=1;
          }
      }
      for(i=0;i<8;++i) R(A_class[i]);
      for(i=0;i<26;++i) { R(Monsters[i].m_carry); R(Monsters[i].m_flags); }
      { char *fly=rstring(&b); if(!fly||strlen(fly)>5)b.err=1;
        else strcpy(Vf_dmg,fly); }
      R(group); if(!jec_set_weapon_group(group))b.err=1;
      R(m->n); if(m->n<0 || m->n>JEC_NODE_LIMIT)b.err=1;
      if(!b.err) {
          for(i=1;i<=m->n;++i) {
              m->p[i]=(THING *)rg_calloc(1,sizeof (THING));
              if(!m->p[i]) {b.err=1;break;}
          }
      }
      if(!b.err) for(i=1;i<=m->n;++i) rnode(&b,m,i,nx,de,pk);
      /* Build linked-list edges with explicit forward and inverse checks. */
      if(!b.err) {
          for(i=1;i<=m->n;++i) {
              id=nx[i];
              if(id && (id>m->n || m->kind[id]!=m->kind[i] ||
                  m->p[id]->l_prev)) { b.err=1;break; }
              m->p[i]->l_next=id>0 && id<=m->n ? m->p[id] : NULL;
              if(id)m->p[id]->l_prev=m->p[i];
              if(m->kind[i]==2) {
                  /* All Venus flytraps share the mutable original damage
                   * string.  A private copy would silently alter combat. */
                  if(m->p[i]->t_type=='F')
                      m->p[i]->t_stats.s_dmg=Monsters['F'-'A'].m_stats.s_dmg;
                  m->p[i]->t_dest=destptr(m,de[i]);
                  m->p[i]->t_pack=pk[i]?m->p[pk[i]]:NULL;
                  if((de[i] && !m->p[i]->t_dest) ||
                     (pk[i] && (pk[i]>m->n || m->kind[pk[i]]!=1))) b.err=1;
              }
          }
      }
      R(id); if(id<0||id>m->n||(id&&m->kind[id]!=1))b.err=1;
      Pack=id>0 && id<=m->n ? m->p[id] : NULL;
      R(id); if(id<0||id>m->n||(id&&m->kind[id]!=1))b.err=1;
      Lvl_obj=id>0 && id<=m->n ? m->p[id] : NULL;
      R(id); if(id<0||id>m->n||(id&&m->kind[id]!=2))b.err=1;
      Mlist=id>0 && id<=m->n ? m->p[id] : NULL;
      R(id); if(id<0||id>m->n||(id&&m->kind[id]!=1))b.err=1;
      Cur_weapon=id>0 && id<=m->n ? m->p[id] : NULL;
      R(id); if(id<0||id>m->n||(id&&m->kind[id]!=1))b.err=1;
      Cur_armor=id>0 && id<=m->n ? m->p[id] : NULL;
      for(i=0;i<2;++i) {
          R(id);if(id<0||id>m->n||(id&&m->kind[id]!=1))b.err=1;
          Cur_ring[i]=id>0 && id<=m->n ? m->p[id] : NULL;
      }
      if(mid) for(i=0;i<MAXLINES*MAXCOLS;++i) {
          id=mid[i];
          if(id && (id>m->n || m->kind[id]!=2))b.err=1;
          Places[i].p_monst=id>0 && id<=m->n ? m->p[id] : NULL;
      }
      free(mid);
    }
    for(i=0;i<JEC_MAX_DAEMONS;++i) {
        R(dl[i].type); R(dl[i].callback); R(dl[i].arg); R(dl[i].time);
    }
    R(*sy); R(*sx);
    if(*sy<NUMLINES || *sy>MAXLINES || *sx<NUMCOLS || *sx>MAXCOLS)b.err=1;
    if(!b.err) for(i=0;i<*sy;++i)
        for(j=0;j<*sx;++j) saved_screen[i*MAXCOLS+j]=(unsigned int)r32(&b);
    if(!jec_set_daemons(dl) || b.at!=b.len)b.err=1;
    if(Level<1 || Level>100000 || Inpack<0 || Inpack>10000 ||
       Pstats.s_hpt<=0 || !Player.t_room || !Pack || m->n<1)b.err=1;
    if(!b.err && !jrogue_rebuild_scroll_names())b.err=1;
    free(m);free(nx);free(de);free(pk);
    return !b.err;
}
static int write_save(FILE *f) {
    struct bytes p={0}, h={0}; unsigned long long hash;
    int ok;
    if(!save_payload(NULL,&p))return 0;
    hash=checksum(p.p,p.len);
    { int k; for(k=0;k<8;++k)wb(&h,JEC_SAVE_MAGIC[k]); }
    w32(&h,3); w32(&h,(int32_t)p.len); w64(&h,(int64_t)hash);
    ok=!h.err && fwrite(h.p,1,h.len,f)==h.len &&
        fwrite(p.p,1,p.len,f)==p.len && fflush(f)==0 && !ferror(f);
    free(p.p);free(h.p);return ok;
}
static int read_save(int fd, unsigned int *saved_screen, int *sy, int *sx) {
    struct stat st; struct bytes b={0},payload={0};
    int i,version; size_t sz; uint64_t h;
    if(fstat(fd,&st)!=0 || st.st_size<24 || st.st_size>JEC_SAVE_MAX+24)return 0;
    sz=(size_t)st.st_size;
    b.p=malloc(sz);
    if(!b.p)return 0;
    b.len=sz; b.cap=sz;
    for(i=0;i<(int)sz;) {
        ssize_t n=read(fd,b.p+i,sz-i);
        if(n<=0) {free(b.p);return 0;}
        i+=(int)n;
    }
    if(memcmp(b.p,JEC_SAVE_MAGIC,8)!=0) { free(b.p);return 0; }
    b.at=8; version=r32(&b); i=r32(&b);h=(uint64_t)r64(&b);
    if(b.err || version!=3 || i!=(int)(sz-24) ||
       checksum(b.p+24,sz-24)!=h) {free(b.p);return 0;}
    payload.p=b.p+24;payload.len=sz-24;payload.cap=payload.len;
    i=load_payload(&payload,saved_screen,sy,sx);
    free(b.p);return i;
}
/* The original 5.3 confirmation event and exact English prompt are kept.
 * Fit the Japanese prompt into one 79-cell message line, shortening only the
 * displayed pathname (never the actual save destination).  This follows the
 * established 5.4.5 JEC display policy. */
static void
jec_confirm_save_name(const char *path)
{
    const char *before = JSTR("ファイル名（", "save file (");
    const char *after = JSTR("）でセーブしますか？", ")? ");
    const char *shown = path;
    const char *slash;
    char prompt[256];
    const int maxcells = NUMCOLS - 1;
    const int room = maxcells - jrogue_text_width(before)
                              - jrogue_text_width(after);

    if (room < 1)
    {
        msg(JSTR("このファイルにセーブしますか？", "Save to the current file?"));
        return;
    }
    if (jrogue_text_width(path) > room)
    {
        slash = strrchr(path, '/');
#ifdef _WIN32
        { const char *backslash = strrchr(path, '\\');
          if (backslash && (!slash || backslash > slash)) slash = backslash; }
#endif
        if (slash != NULL && slash[1] != '\0')
            shown = slash + 1;
    }
    prompt[0] = '\0';
    jrogue_text_append_labeled(prompt, sizeof prompt, maxcells,
                               before, shown, after);
    msg("%s", prompt);
}

/* Original dialogue structure and last-file semantics. */
save_game()
{
    char buf[MAXPATH], previous[MAXPATH], temporary[MAXPATH];
    int c,ok; FILE *f;
#ifndef _WIN32
    int fd;
#endif
    Mpos=0;
again:
    if(File_name[0]) {
        for(;;) {
            jec_confirm_save_name(File_name); c=readchar(); Mpos=0;
            if(c==ESCAPE) {msg("");return 0;}
            if(c=='y'||c=='Y'||c=='n'||c=='N')break;
            msg(JSTR("YかNで答えてください。", "please answer Y or N"));
        }
        if(c=='y'||c=='Y') {
            /* Rogue 5.3 save.c echoes "Yes\n" only for confirmation of
             * the proposed default file name.  Match its event/placement;
             * use the 5.4.5 JEC Japanese wording (without newline) and a short display-only
             * pause so modern terminal teardown cannot hide the echo. */
            addstr(JSTR("はい", "Yes\n"));
            refresh();
            jec_display_pause(JEC_SAVE_CONFIRM_MS);
            strcpy(buf,File_name); goto got;
        }
    }
    Mpos=0;msg(JSTR("ファイル名：", "file name: "));buf[0]='\0';
    if(get_str(buf,stdscr)==QUIT) {msg("");return 0;}
    Mpos=0;
got:
    if(!buf[0]) {msg(JSTR("ファイル名が空です。", "file name is empty"));goto again;}
#ifdef _WIN32
    if(jec_win_path_exists(buf)) {
#else
    if(access(buf,F_OK)==0) {
#endif
        for(;;) {
            msg(JSTR("そのファイルは存在します。上書きしますか？", "File exists.  Do you wish to overwrite it?"));Mpos=0;
            c=readchar();
            if(c==ESCAPE){msg("");return 0;}
            if(c=='y'||c=='Y')break;
            if(c=='n'||c=='N')goto again;
            msg(JSTR("YかNで答えてください。", "Please answer Y or N"));
        }
        /* Original 5.3 echoes "file name: %s" after overwrite approval.
         * Keep that event, with 5.4.5 JEC's Japanese label; allow a brief
         * display-only pause before the atomic save clears the screen. */
        Mpos=0;
        msg(JSTR("ファイル名：%s", "file name: %s"),buf);
        jec_display_pause(JEC_SAVE_CONFIRM_MS);
    }
    /* Write to a same-directory temporary file and atomically rename.
     * An interrupted/failed save must not destroy an existing saved game. */
#ifdef _WIN32
    /* Secure, unpredictable CREATE_NEW file in the target directory.
     * Save files rely on per-user ACLs, not POSIX read-only mode bits. */
    if(strlen(buf)+sizeof ".jec-tmp-1234567890abcdef" >= sizeof temporary) {
        msg(JSTR("セーブファイル名が長すぎます。", "save file name is too long")); return 0;
    }
    f=jec_win_save_begin(buf,temporary,sizeof temporary);
    if(!f) {msg(JSTR("セーブファイルを作成できません。", "could not create save file"));return 0;}
#else
    if(strlen(buf)+sizeof ".jec-tmp-XXXXXX" >= sizeof temporary) {
        msg(JSTR("セーブファイル名が長すぎます。", "save file name is too long")); return 0;
    }
    snprintf(temporary,sizeof temporary,"%s.jec-tmp-XXXXXX",buf);
    fd=mkstemp(temporary);
    if(fd<0) {msg(JSTR("セーブファイルを作成できません。", "could not create save file"));return 0;}
    fchmod(fd,0400);
    if(!(f=fdopen(fd,"wb"))) {
        close(fd);unlink(temporary);msg(JSTR("セーブファイルを開けません。", "could not open save file"));return 0;
    }
#endif
    strcpy(previous,File_name);
    strncpy(File_name,buf,MAXPATH-1);File_name[MAXPATH-1]='\0';
    ok=write_save(f);
#ifdef _WIN32
    if(ok) ok=jec_win_save_sync(f);
#else
    if(ok) ok=(fsync(fileno(f))==0);
#endif
    if(fclose(f)!=0)ok=0;
#ifdef _WIN32
    if(ok)ok=jec_win_save_commit(temporary,buf);
#else
    if(ok)ok=(rename(temporary,buf)==0);
#endif
    if(ok) {
        /* Rogue 5.3 original: a successful save ends the game silently.
         * Keep atomic write/rename safeguards, but do not add a JEC-only
         * success notification or delay. */
        endwin();
        exit(0);
    }
#ifdef _WIN32
    jec_win_save_discard(temporary);
#else
    unlink(temporary);
#endif
    strcpy(File_name,previous);
    msg(JSTR("セーブファイルに書き込めません。", "could not write save file"));return 0;
}

/* Original-version audit (see JEC_AUTOSAVE_LINEAGE_PHASE16_README_ja.md):
 * 3.6, 5.2 and 5.3 unconditionally clear the emergency-save filename,
 * so their auto_save() never writes data; 5.4 does not.  Keep 5.3's
 * effective behavior: no save and exit status 0.
 *
 * POSIX does not make curses endwin() async-signal-safe.  In JEC, SIGHUP
 * and SIGTERM merely mark a flag (and use sigaction without SA_RESTART);
 * readchar() sees the interrupted read, restores curses/tty in ordinary
 * program context, and then exits.  Fatal synchronous signals retain the
 * original _exit(0) emergency route, where tty restoration is not assured.
 */
static volatile sig_atomic_t jec_soft_exit_requested = 0;

int
jec_signal_exit_pending(void)
{
    return jec_soft_exit_requested != 0;
}

void
jec_exit_without_saving(void)
{
    if (stdscr != NULL && !isendwin())
        endwin();
    exit(0);
}

void
jec_check_pending_signal_exit(void)
{
    if (jec_signal_exit_pending())
        jec_exit_without_saving();
}

void
auto_save(int sig)
{
#ifdef _WIN32
    if (sig == SIGTERM)
#else
    if (sig == SIGHUP || sig == SIGTERM)
#endif
    {
        jec_soft_exit_requested = 1;
        return;
    }
    _exit(0);
}
/*
 * use_up_save: original Rogue 5.3's one-use restore semantics.
 *
 * The original use_up() opens the save for writing, checks that this is
 * the SAME inode as the game it just read, unlinks the name, then truncates
 * the now-unlinked inode.  This prevents a second process that opened the
 * file beforehand from using its old bytes after a successful restart.
 *
 * A simple unlink() alone (our former JEC implementation) leaves the
 * contents available to already-open file descriptors.  Recheck the path
 * and inode before unlinking, and do not follow a symlink on the writable
 * reopen.  A platform-independent path-based unlink cannot completely
 * eliminate concurrent rename races; this preserves the original checks.
 * On failure before unlink, restore the original file mode and leave the
 * saved game intact so the player can try again.
 */
#ifndef _WIN32
static int
use_up_save(const char *name, int input, const struct stat *original)
{
    struct stat current, path_stat, output_stat;
    int output, flags;

    if (fstat(input, &current) != 0 ||
        !S_ISREG(current.st_mode) || current.st_nlink != 1 ||
        current.st_dev != original->st_dev ||
        current.st_ino != original->st_ino ||
        lstat(name, &path_stat) != 0 ||
        !S_ISREG(path_stat.st_mode) || path_stat.st_nlink != 1 ||
        path_stat.st_dev != original->st_dev ||
        path_stat.st_ino != original->st_ino)
        return 0;

    /* Original 5.3 makes the opened file writable before consuming it. */
    if (fchmod(input, 0600) != 0)
        return 0;
    flags = O_WRONLY | O_NONBLOCK;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
    output = open(name, flags);
    if (output < 0)
        goto restore_mode;
    if (fstat(output, &output_stat) != 0 ||
        !S_ISREG(output_stat.st_mode) || output_stat.st_nlink != 1 ||
        output_stat.st_dev != original->st_dev ||
        output_stat.st_ino != original->st_ino ||
        lstat(name, &path_stat) != 0 ||
        !S_ISREG(path_stat.st_mode) || path_stat.st_nlink != 1 ||
        path_stat.st_dev != original->st_dev ||
        path_stat.st_ino != original->st_ino)
        goto close_output;
    if (unlink(name) != 0)
        goto close_output;

    /* Original use_up() truncates after unlink, while the inode is held.
     * As in the original, the successful unlink is the commit point; a
     * truncate failure cannot restore the removed path. */
    (void) ftruncate(output, 0);
    close(output);
    return 1;

close_output:
    close(output);
restore_mode:
    (void) fchmod(input, original->st_mode & 07777);
    return 0;
}
#endif /* !_WIN32 */

restore(file,envp)
char *file;char **envp;
{
    struct stat st; int fd,y,x,sy=0,sx=0,scorefd=Fd;
    unsigned int *screen; int ok; char name[MAXPATH];
    char restore_notice[NUMCOLS * 4];
    const char *saved_date;
    struct tm *saved_local_time;
    char saved_date_ja[64];
    const char *short_name;
    (void)envp;
    if(strcmp(file,"-r")==0)file=File_name;
    if(strlen(file)>=sizeof name){fprintf(stderr,"%s",JSTR("セーブファイルのパスが長すぎます。\n", "Saved game path is too long.\n"));return 0;}
    strcpy(name,file);
#ifdef _WIN32
    fd=jec_win_save_open(name);
#else
    fd=open(name,O_RDONLY|O_NONBLOCK);
#endif
    if(fd<0||fstat(fd,&st)!=0){
        int saved_errno=errno;
        if(jrogue_lang_is_japanese)
            fprintf(stderr,"セーブファイルを開けません（%s）：%s\n", name, strerror(saved_errno));
        else {
            errno=saved_errno;
            perror(name);
        }
        if(fd>=0)close(fd);
        return 0;
    }
#ifdef _WIN32
    if(!jec_win_save_validate(name,fd)) {
#else
    if(!S_ISREG(st.st_mode) || st.st_uid!=getuid() || (st.st_mode&022)!=0 ||
       st.st_nlink!=1 || is_symlink(name)) {
#endif
        fprintf(stderr,"%s",JSTR("安全でないファイル、またはリンクされたセーブファイルからは再開できません。\n", "Cannot restore from an unsafe or linked save file.\n"));close(fd);return 0;
    }
    screen=calloc(MAXLINES*MAXCOLS,sizeof(unsigned int));
    if(!screen){close(fd);return 0;}
    ok=read_save(fd,screen,&sy,&sx);
    if(!ok){fprintf(stderr,"%s",JSTR("セーブファイルが壊れているか、形式が古くなっています。\n", "Sorry, saved game is damaged or out of date.\n"));free(screen);close(fd);return 0;}
    Fd=scorefd; reset_sc();
    jrogue_apply_language();  /* Rebind saved item appearances, not save format. */
    initscr();
#ifdef _WIN32
    jec_win_console_enable_vt();
    jec_win_retry_direct_launch_resize();
#endif
    getmaxyx(stdscr,y,x);
    if(y<sy||x<sx) {
        endwin(); fprintf(stderr,JSTR("このセーブファイルの再開には%d行×%d列以上の画面が必要です。\n", "Sorry, this saved game needs a terminal with %d lines and %d columns.\n"),sy,sx);
        free(screen);close(fd);return 0;
    }
    LINES=sy;COLS=sx;
    Hw=newwin(LINES,COLS,0,0);Kw=NULL;
    for(y=0;y<sy;++y)for(x=0;x<sx;++x) mvaddch(y,x,screen[y*MAXCOLS+x]);
    free(screen);
    /* The saved game is consumed on restart, like original Rogue 5.3. */
#ifdef MASTER
    if(!Wizard)
#endif
    {
#ifdef _WIN32
        if(!jec_win_save_consume(name,fd)) {endwin();fprintf(stderr,"%s",JSTR("セーブファイルを削除できません。\n", "Cannot unlink save file.\n"));close(fd);return 0;}
#else
        if(!use_up_save(name,fd,&st)) {endwin();fprintf(stderr,"%s",JSTR("セーブファイルを削除できません。\n", "Cannot unlink save file.\n"));close(fd);return 0;}
#endif
    }
    close(fd);
    strncpy(File_name,name,MAXPATH-1);File_name[MAXPATH-1]='\0';
    setup();clearok(curscr,TRUE);
#ifdef _WIN32
    srand(_getpid());
#else
    srand(getpid());
#endif
    /* The original timestamp was overwritten before any screen refresh.
     * Display and flush it first, while preserving the restored dungeon,
     * then show the original file-name notice.  Bound both to 80 columns. */
    saved_date=ctime(&st.st_mtime);
    if(saved_date==NULL) saved_date="unknown date";
    if(jrogue_lang_is_japanese) {
        /* Translate the restore timestamp without depending on the OS locale.
         * Fit by terminal cells, not bytes; keep the real filename untouched. */
        saved_local_time=localtime(&st.st_mtime);
        if(saved_local_time!=NULL &&
           strftime(saved_date_ja,sizeof saved_date_ja,
                    "%Y年%m月%d日 %H:%M",saved_local_time)!=0) {
            char dated_suffix[96];
            snprintf(dated_suffix,sizeof dated_suffix,"）：%s",saved_date_ja);
            short_name=strrchr(name,'/');
#ifdef _WIN32
            { const char *backslash = strrchr(name, '\\');
              if (backslash && (!short_name || backslash > short_name)) short_name = backslash; }
#endif
            short_name=short_name ? short_name+1 : name;
            restore_notice[0]='\0';
            jrogue_text_append_labeled(restore_notice,sizeof restore_notice,
                                       NUMCOLS-1,"保存（",short_name,dated_suffix);
        } else
            snprintf(restore_notice,sizeof restore_notice,"保存したゲームを再開します。");
    } else
        snprintf(restore_notice,sizeof restore_notice,"%.45s: %.24s",name,saved_date);
    Mpos=0;
    /* The Japanese line was already clipped by DISPLAY CELLS above;
     * mvaddnstr(..., 79) would instead clip UTF-8 BYTES mid-character. */
    if (jrogue_lang_is_japanese)
        mvaddstr(0,0,restore_notice);
    else
        mvaddnstr(0,0,restore_notice,NUMCOLS-1);
    clrtoeol();
    refresh();
    jec_notice_pause();
    Mpos=0;
    if(jrogue_lang_is_japanese) {
        char name_notice[NUMCOLS * 4];
        name_notice[0]='\0';
        jrogue_text_append_labeled(name_notice,sizeof name_notice,
                                   NUMCOLS-1,"ファイル名：",name,"");
        msg("%s",name_notice);
    } else
        msg("file name: %.*s",55,name);
    playit();
    return 1;
}
/* Score file compatibility with original version 5.3 (unchanged codec). */
static char Frob;
encwrite(start,size,outf)
char *start;unsigned int size;FILE *outf;
{
    register char *e1,*e2;register int temp;char fb;
    e1=(char *)encstr;e2=(char *)statlist;fb=Frob;
    while(size--) {
        putc(*start++ ^ *e1 ^ *e2 ^ fb,outf);
        temp=*e1++;fb+=temp * *e2++;
        if(!*e1)e1=(char *)encstr;if(!*e2)e2=(char *)statlist;
    }
}
encread(start,size,inf)
char *start;unsigned int size;int inf;
{
    register char *e1,*e2;register int temp,got=0;unsigned int read_size;char fb;
    fb=Frob;
    for(read_size=0;read_size<size;read_size+=got)
        if((got=read(inf,start+read_size,size-read_size))<=0)break;
    if(read_size==0)return got;
    e1=(char *)encstr;e2=(char *)statlist;
    while(size--) {
        *start++ ^= *e1 ^ *e2 ^ fb;
        temp=*e1++;fb+=temp * *e2++;
        if(!*e1)e1=(char *)encstr;if(!*e2)e2=(char *)statlist;
    }
    return read_size;
}
rd_score(top_ten,fd)
SCORE *top_ten;int fd;
{ return encread((char *)top_ten,numscores*sizeof(SCORE),fd); }
wr_score(top_ten,outf)
SCORE *top_ten;FILE *outf;
{ encwrite((char *)top_ten,numscores*sizeof(SCORE),outf); }
