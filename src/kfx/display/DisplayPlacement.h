/** @file DisplayPlacement.h
 *     Where a picture goes inside a target area. Pure maths, no state. */
#ifndef KFX_DISPLAY_DISPLAYPLACEMENT_H
#define KFX_DISPLAY_DISPLAYPLACEMENT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct DisplayRect {
    int32_t x, y, w, h;
};

/** Aspect-correct fit of a game_w x game_h image, centred in visible.
 *  Returns visible unchanged when any size is zero. */
struct DisplayRect DisplayPlace_Fit(struct DisplayRect visible, int32_t game_w, int32_t game_h);

/** Movie frame placement inside a dst_w x dst_h surface for the SMK_Fullscreen* flags. */
struct DisplayRect DisplayPlace_Movie(int32_t src_w, int32_t src_h, uint32_t smk_flags, int32_t dst_w, int32_t dst_h);

#ifdef __cplusplus
}
#endif
#endif
