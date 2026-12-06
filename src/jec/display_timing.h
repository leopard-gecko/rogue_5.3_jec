/* Rogue 5.3 JEC: display-only timing for modern terminals. */
#ifndef ROGUE53_JEC_DISPLAY_TIMING_H
#define ROGUE53_JEC_DISPLAY_TIMING_H

/* These calls must not consume RNG or game turns. */
#define JEC_MOVE_FRAME_MS   32
#define JEC_MISSILE_FRAME_MS 24
#define JEC_BOLT_FRAME_MS   50
/* Human-readable lifecycle notices (no game turns or RNG consumed). */
#define JEC_NOTICE_MS 1000
/* Match 5.4.5 JEC: keep the original save-name Yes echo visible briefly. */
#define JEC_SAVE_CONFIRM_MS 200
void jec_display_pause(unsigned int milliseconds);
/* Shared wait for startup and restore notices only; successful save is silent. */
void jec_notice_pause(void);

#endif
