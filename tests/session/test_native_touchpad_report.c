#include <assert.h>
#include <stddef.h>

#include "sdl_hid_report.h"

_Static_assert(offsetof(IHS_HIDStateSDL, buttons) == 16, "button offset");
_Static_assert(offsetof(IHS_HIDStateSDL, reportUnknown) == 27, "version offset");
_Static_assert(offsetof(IHS_HIDStateSDL, touch) == 40, "touch offsets");

int main(void) {
    IHS_HIDStateSDL report;
    IHS_HIDReportSDLInit(&report);
    assert(IHS_HIDReportSDLSetButton(&report, SDL_CONTROLLER_BUTTON_A, true));
    assert(IHS_HIDReportSDLSetButton(&report, SDL_CONTROLLER_BUTTON_TOUCHPAD, true));
    assert(report.buttons == (UINT32_C(1) | (UINT32_C(1) << 20)));
    assert(IHS_HIDReportSDLSetButton(&report, SDL_CONTROLLER_BUTTON_TOUCHPAD, false));
    assert(report.buttons == 1);

    assert(IHS_HIDReportSDLSetTouch(&report, 0, true, 0, 0));
    assert(IHS_HIDReportSDLSetTouch(&report, 1, true, 1, 1));
    assert(report.flags == 0x110);
    assert(report.touch[0][0] == INT16_MIN && report.touch[0][1] == INT16_MAX);
    assert(report.touch[1][0] == INT16_MAX && report.touch[1][1] == INT16_MIN);
    assert(!IHS_HIDReportSDLSetTouch(&report, 0, true, 0, 0));
    assert(IHS_HIDReportSDLSetTouch(&report, 0, false, 0, 0));
    assert(report.flags == 0x100 && report.buttons == 1);
    assert(!IHS_HIDReportSDLSetTouch(&report, 2, true, 0, 0));
    assert(!IHS_HIDReportSDLSetTouch(&report, 0, true, -1, 0));
    IHS_HIDReportSDLClear(&report);
    assert(!report.flags && !report.buttons);
    return 0;
}
