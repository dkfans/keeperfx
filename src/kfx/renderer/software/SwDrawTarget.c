/******************************************************************************/
// Dungeon Keeper - Renderer Abstraction Layer
/******************************************************************************/
/** @file SwDrawTarget.c
 *     Where the software raster draws.
 */
/******************************************************************************/
#include "pre_inc.h"
#include "kfx/renderer/software/SwDrawTarget.h"
#include "post_inc.h"

/******************************************************************************/

TbPixel* SwTargetWScreen(void)           { return lbDisplay.WScreen; }
TbPixel* SwTargetGraphicsWindowPtr(void) { return lbDisplay.GraphicsWindowPtr; }
int32_t SwTargetScanline(void)              { return (int32_t)lbDisplay.GraphicsScreenWidth; }
int32_t SwTargetScreenHeight(void)          { return (int32_t)lbDisplay.GraphicsScreenHeight; }

int32_t SwTargetWindowX(void)      { return (int32_t)lbDisplay.GraphicsWindowX; }
int32_t SwTargetWindowY(void)      { return (int32_t)lbDisplay.GraphicsWindowY; }
int32_t SwTargetWindowWidth(void)  { return (int32_t)lbDisplay.GraphicsWindowWidth; }
int32_t SwTargetWindowHeight(void) { return (int32_t)lbDisplay.GraphicsWindowHeight; }

void SwTargetPushBuffer(TbPixel* buffer, int32_t width, int32_t height, struct SwTargetSaved* saved)
{
    saved->wscreen = lbDisplay.WScreen;
    saved->window_ptr = lbDisplay.GraphicsWindowPtr;
    saved->screen_width = lbDisplay.GraphicsScreenWidth;
    saved->screen_height = lbDisplay.GraphicsScreenHeight;
    saved->window_x = lbDisplay.GraphicsWindowX;
    saved->window_y = lbDisplay.GraphicsWindowY;
    saved->window_width = lbDisplay.GraphicsWindowWidth;
    saved->window_height = lbDisplay.GraphicsWindowHeight;
    lbDisplay.WScreen = buffer;
    lbDisplay.GraphicsWindowPtr = buffer;
    lbDisplay.GraphicsScreenWidth = width;
    lbDisplay.GraphicsScreenHeight = height;
    lbDisplay.GraphicsWindowX = 0;
    lbDisplay.GraphicsWindowY = 0;
    lbDisplay.GraphicsWindowWidth = width;
    lbDisplay.GraphicsWindowHeight = height;
}

void SwTargetPopBuffer(const struct SwTargetSaved* saved)
{
    lbDisplay.WScreen = saved->wscreen;
    lbDisplay.GraphicsWindowPtr = saved->window_ptr;
    lbDisplay.GraphicsScreenWidth = saved->screen_width;
    lbDisplay.GraphicsScreenHeight = saved->screen_height;
    lbDisplay.GraphicsWindowX = saved->window_x;
    lbDisplay.GraphicsWindowY = saved->window_y;
    lbDisplay.GraphicsWindowWidth = saved->window_width;
    lbDisplay.GraphicsWindowHeight = saved->window_height;
}
