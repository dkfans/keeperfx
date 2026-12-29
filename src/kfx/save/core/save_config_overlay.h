/******************************************************************************/
/** @file save_config_overlay.h
 *     CONF chunk: only the config fields a level changed since its baseline.
 *     Diffed and applied by field path, so a config struct layout change never
 *     breaks a save - a field that's gone just isn't in the overlay, or is
 *     skipped as an unknown path on apply.
 */
/******************************************************************************/
#ifndef KFX_SAVE_CONFIG_OVERLAY_H
#define KFX_SAVE_CONFIG_OVERLAY_H

#include <stdint.h>

#include "kfx/save/core/save_codec.h"

struct Configs;
struct SaveSpriteRemap;

#ifdef __cplusplus
extern "C" {
#endif
/******************************************************************************/
/** Writes the CONF chunk body (not yet wrapped in a SaveChunk): every field where cur differs
 *  from baseline, by field path. */
enum SaveResult save_config_overlay_write(const struct Configs *current, const struct Configs *baseline,
    struct SaveBuffer *out, struct SaveError *err);

/** Applies a CONF chunk body onto cur (normally freshly loaded from config files). A path
 *  this build has no matching field for is skipped, not refused. remap, when not NULL, maps the
 *  values of graphics-number fields; one it can't map is skipped. */
enum SaveResult save_config_overlay_apply(const uint8_t *conf_data, uint32_t conf_len,
    struct Configs *current, const struct SaveSpriteRemap *remap, struct SaveError *err);
/******************************************************************************/
#ifdef __cplusplus
}
#endif
#endif
