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
    assert(IHS_HIDReportSDLSetTouch(&report, 0, true, 0, 0));
    uint8_t extended[74];
    memset(extended, 0xff, sizeof(extended));
    IHS_HIDReportSDLEncode(&report, extended, 73, UINT32_C(0x12345678));
    assert(extended[16] == 1 && extended[18] == 0x10);
    assert(extended[12] == 0x10);
    assert(extended[40] == 0 && extended[41] == 0x80);
    assert(extended[42] == 0xff && extended[43] == 0x7f);
    assert(extended[48] == 0x78 && extended[49] == 0x56 && extended[50] == 0x34 && extended[51] == 0x12);
    for (size_t i = 52; i < 73; ++i) {
        assert(extended[i] == 0);
    }
    assert(extended[73] == 0xff);
    assert(IHS_HIDReportSDLSetButton(&report, SDL_CONTROLLER_BUTTON_TOUCHPAD, false));
    assert(report.buttons == 1);
    uint8_t legacy[48];
    IHS_HIDReportSDLEncode(&report, legacy, sizeof(legacy), UINT32_MAX);
    assert(memcmp(legacy, &report, sizeof(legacy)) == 0);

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
