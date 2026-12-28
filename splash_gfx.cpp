// The splash screen of the graphical menu
#include "menu_gfx.h"
#if FRENS_GFX_MENU
#include "splash_picture.h"
#include "repo_code.h"

void splashPage(MenuGfx::Splash &page)
{
    static const MenuGfx::Credit credits[] = {
        {"Based on", "MAME, C. Moore"},
        {nullptr, "N. Salmoria, D. Haywood"},
        {"CPUs", "J. Buchmueller, A. Giles"},
        {"YM2203", "J. Burczynski, T. Satoh"},
        {"YM3526", "M. Okazaki, G. Sanderson"},
        {"Pico port", "@frenskefrens"},
        {"HDMI driver", "fliperama86"},
        {"NES/WII controllers", "@PaintYourDragon"},
        {nullptr, "@adafruit"},
    };
    page.picture = &splashPicture;
    page.clip = &splashPictureClip;
    page.title = "Pico-Bubble";
    page.subtitle = "Bubble Bobble and Tokio";
    page.credits = credits;
    page.creditCount = sizeof(credits) / sizeof(credits[0]);
    page.link = "github.com/PicoPlus-devel/pico-bublbobl";
    page.repo = &repoCode;
}
#endif
