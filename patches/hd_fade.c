#include "patches.h"
#include "graphics.h"
#include "game/system_work.h"
#include "game/fade.h"
extern Gfx dl_fade_normal[],dl_fade_with_outline[];
RECOMP_PATCH void Fade_Calc(void) {
    f32 alpha;
    s32 flags = sys.fade_flags;

    if ((flags == 0) || !sys.fade_current_time) {
        return;
    }

    alpha = (f32) sys.fade_current_time / sys.fade_max_time;

    if (BITS_HAS(flags, FADE_OUT)) {
        if (sys.fade_current_time < sys.fade_max_time) {
            sys.fade_current_time++;
        }
    } else {
        sys.fade_current_time--;
        if (sys.fade_current_time == 0) {
            sys.fade_flags = 0;
        }
    }

    sys.fade_color.a = (s32) (alpha * 255.9999);

    // Anchor both edges to the output viewport, not the original 4:3 center.
    gEXPushScissor(gDisplayListHead++);
    // Keep the logical scissor exactly native-sized. Expanding it by even
    // one pixel enlarges the framebuffer pair's bounds, so RT64 no longer
    // recognises the world viewport as full-width and clips it back to 4:3.
    // The aligned rectangle below may overscan; the scissor maps to the
    // full output viewport without changing those logical bounds.
    gEXSetScissor(gDisplayListHead++,G_SC_NON_INTERLACE,G_EX_ORIGIN_LEFT,G_EX_ORIGIN_RIGHT,0,0,0,SCREEN_HEIGHT);
    gEXSetRectAlign(gDisplayListHead++,G_EX_ORIGIN_LEFT,G_EX_ORIGIN_RIGHT,0,0,-(SCREEN_WIDTH-1)*4+4,4);
    if (BITS_HAS(flags, FADE_WITH_OUTLINE)) {
        gDPSetFogColor(
            gDisplayListHead++,
            sys.fade_color.r,
            sys.fade_color.g,
            sys.fade_color.b,
            sys.fade_color.a
        );
        gSPDisplayList(gDisplayListHead++, &dl_fade_with_outline);
    } else {
        gDPSetPrimColor(
            gDisplayListHead++,
            0,
            0,
            sys.fade_color.r,
            sys.fade_color.g,
            sys.fade_color.b,
            sys.fade_color.a
        );
        gSPDisplayList(gDisplayListHead++, &dl_fade_normal);
    }
    gEXSetRectAlign(gDisplayListHead++,G_EX_ORIGIN_NONE,G_EX_ORIGIN_NONE,0,0,0,0);
    gEXPopScissor(gDisplayListHead++);
}
