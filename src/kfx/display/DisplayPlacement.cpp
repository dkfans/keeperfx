#include "pre_inc.h"
#include "kfx/display/DisplayPlacement.h"
#include "bflib_fmvids.h"
#include <algorithm>
#include "post_inc.h"

extern "C" struct DisplayRect DisplayPlace_Fit(struct DisplayRect visible, int32_t game_w, int32_t game_h)
{
    struct DisplayRect r = visible;
    if (game_w > 0 && game_h > 0 && r.w > 0 && r.h > 0)
    {
        const double scale = std::min((double)r.w / game_w, (double)r.h / game_h);
        const int fit_w = (int)(game_w * scale + 0.5);
        const int fit_h = (int)(game_h * scale + 0.5);
        r.x += (r.w - fit_w) / 2;
        r.y += (r.h - fit_h) / 2;
        r.w = fit_w;
        r.h = fit_h;
    }
    return r;
}

extern "C" struct DisplayRect DisplayPlace_Movie(int32_t src_w, int32_t src_h, uint32_t flags, int32_t scanline, int32_t nlines)
{
    int spw = 0, sph = 0, dst_width = 0, dst_height = 0;
    if ((flags & SMK_FullscreenStretch) && !(flags & SMK_FullscreenFit)) {
        dst_width = scanline;
        dst_height = nlines;
    } else {
        int in_width = src_w;
        int in_height = src_h;
        float units_per_px = 0;
        const float relative_ar_difference = (in_width * 1.0 / in_height * 1.0) / (scanline * 1.0 / nlines * 1.0);
        float comparison_ratio = 1;
        if ((flags & SMK_FullscreenStretch) && (flags & SMK_FullscreenFit)) {
            if (src_w == 320 && src_h == 200) {
                in_height = (int)(in_height * 1.2);
            }
        }
        if ((flags & SMK_FullscreenCrop) && !(flags & SMK_FullscreenFit)) {
            comparison_ratio = relative_ar_difference;
        } else {
            comparison_ratio = 1.0 / relative_ar_difference;
        }
        if (comparison_ratio <= 1.0) {
            units_per_px = (scanline>nlines?scanline:nlines)/((in_width>in_height?in_width:in_height)/16.0);
        } else {
            units_per_px = (scanline>nlines?nlines:scanline)/((in_width>in_height?in_height:in_width)/16.0);
        }
        if ((flags & SMK_FullscreenCrop) && (flags & SMK_FullscreenFit)) {
            if (flags & SMK_FullscreenStretch) {
                if (src_w == 320 && src_h == 200) {
                    units_per_px = (std::max(5, (int)(units_per_px / 16.0 / 5.0) * 5) * 16);
                }
            }
            units_per_px = ((int)(units_per_px / 16.0) * 16);
        }
        spw = (int)((scanline - in_width * units_per_px / 16.0) / 2.0);
        sph = (int)((nlines - in_height * units_per_px / 16.0) / 2.0);
        dst_width = (int)(in_width * units_per_px / 16.0);
        dst_height = (int)(in_height * units_per_px / 16.0);
    }
    struct DisplayRect r = { spw, sph, dst_width, dst_height };
    return r;
}
