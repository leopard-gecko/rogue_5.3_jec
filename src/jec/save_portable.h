#ifndef ROGUE53_JEC_PORTABLE_SAVE_H
#define ROGUE53_JEC_PORTABLE_SAVE_H
/* Stable identifiers for Rogue 5.3's original daemon/fuse callbacks. */
#define JEC_MAX_DAEMONS 20
struct jec_delayed_action {
    int type;
    int callback;
    int arg;
    int time;
};
int jec_get_daemons(struct jec_delayed_action out[JEC_MAX_DAEMONS]);
int jec_set_daemons(const struct jec_delayed_action in[JEC_MAX_DAEMONS]);
/* Terminate on soft external signals at a safe input boundary. */
int jec_signal_exit_pending(void);
void jec_check_pending_signal_exit(void);
void jec_exit_without_saving(void);
int jec_get_weapon_group(void);
int jec_set_weapon_group(int group);
#endif
