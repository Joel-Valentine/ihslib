/*
 *  _____  _   _  _____  _  _  _     
 * |_   _|| | | |/  ___|| |(_)| |     Steam    
 *   | |  | |_| |\ `--. | | _ | |__     In-Home
 *   | |  |  _  | `--. \| || || '_ \      Streaming
 *  _| |_ | | | |/\__/ /| || || |_) |       Library
 *  \___/ \_| |_/\____/ |_||_||_.__/
 *
 * Copyright (c) 2022 Mariotaku <https://github.com/mariotaku>.
 * 
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 3 of the License, or (at your option) any later version.
 * 
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 * 
 * You should have received a copy of the GNU Lesser General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 *
 */
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdlib.h>

#include "session/channels/video/display_sync.h"

#define REFRESH (1000 / 59.998)

static double Random(double max) {
    return max * (rand() % 1000) / 1000;
}

/** A display that shows the latest frame that was handed over long enough before the refresh, and skips the others */
typedef struct Display {
    /** Point after a refresh from which on frames have to wait for the next but one */
    double deadline;
    double next;
    /** Refresh each submitted but not displayed frame is shown at */
    double due[64];
    int waiting;
    int irregular;
} Display;

static void DisplayUntil(Display *display, IHS_DisplaySync *sync, double now) {
    for (; display->next < now; display->next += REFRESH) {
        int taken = 0;
        while (taken < display->waiting && display->due[taken] < display->next + 1) taken++;
        if (taken == 0) continue;
        display->waiting -= taken;
        for (int i = 0; i < display->waiting; i++) display->due[i] = display->due[i + taken];
        IHS_DisplaySyncRefresh(sync, display->next + Random(1));
    }
}

static void DisplaySubmit(Display *display, double now, double *last) {
    const double ready = now + REFRESH - display->deadline + Random(1);
    const double due = display->next + ceil((ready - display->next) / REFRESH) * REFRESH;
    if (lround((due - *last) / REFRESH) != 1) display->irregular++;
    *last = due;
    assert(display->waiting < 64);
    display->due[display->waiting++] = due;
}

/**
 * @param stall Every so many frames, nothing arrives for 90 ms
 * @return Number of frames not shown exactly one refresh after the previous one, in the last of two minutes
 */
static int Play(double fps, double deadline, int stall, IHS_DisplaySync *sync, double *held) {
    Display display = {.deadline = deadline, .next = 3};
    double now = 0, last = 0, blocked = 0;
    *held = 0;
    srand(1);
    for (int i = 0; i < 7200; i++) {
        double arrival = 5 + i * 1000 / fps + Random(6);
        if (stall && i % stall == 0) blocked = arrival + 90;
        arrival = fmax(arrival, blocked);
        now = fmax(now, arrival);
        DisplayUntil(&display, sync, now);
        if (IHS_DisplaySyncReady(sync, now)) {
            now += IHS_DisplaySyncNext(sync, 1, arrival, now);
            DisplayUntil(&display, sync, now);
            IHS_DisplaySyncCheck(sync, display.waiting);
        }
        assert(now - arrival < 200);
        if (i == 3600) display.irregular = 0;
        if (i >= 3600) *held += (now - arrival) / 3600;
        DisplaySubmit(&display, now, &last);
    }
    return display.irregular;
}

/** The rates drift past each other, but that costs single corrections instead of seconds of irregular motion */
static void TestDrift(double fps, int maxIrregular) {
    IHS_DisplaySync sync = {0};
    double held;
    assert(Play(fps, 6, 0, &sync, &held) <= maxIrregular);
    assert(sync.moves == 0);
    assert(held < 25);
}

/** Without following the display, the same is much worse */
static void TestWithout(void) {
    IHS_DisplaySync sync = {.moves = 100};
    double held;
    assert(Play(59.94, 6, 0, &sync, &held) > 200);
    assert(held < 0.01);
}

/** Finds a good moment on displays that need more or less time */
static void TestOtherDisplays(void) {
    for (int deadline = 0; deadline < 17; deadline++) {
        IHS_DisplaySync sync = {0};
        double held;
        assert(Play(60, deadline, 0, &sync, &held) < 20);
        assert(sync.moves < 4);
    }
}

/** Catches up soon after a stall, instead of staying behind */
static void TestStalls(void) {
    IHS_DisplaySync sync = {0};
    double held;
    Play(60, 6, 360, &sync, &held);
    assert(sync.moves == 0);
    assert(held < 35);
}

static void TestUnknownRhythm(void) {
    IHS_DisplaySync sync = {0};
    assert(!IHS_DisplaySyncReady(&sync, 0));
    for (int i = 0; i < 100; i++) IHS_DisplaySyncRefresh(&sync, i * REFRESH);
    assert(IHS_DisplaySyncReady(&sync, 100 * REFRESH));
    // The display stopped taking frames
    assert(!IHS_DisplaySyncReady(&sync, 100 * REFRESH + 2000));
    // 50 Hz isn't supported
    IHS_DisplaySync other = {0};
    for (int i = 0; i < 500; i++) {
        IHS_DisplaySyncRefresh(&other, i * 20);
        assert(!IHS_DisplaySyncReady(&other, i * 20));
    }
}

int main(void) {
    TestDrift(59.94, 12);
    TestDrift(59.90, 24);
    TestDrift(60, 6);
    TestDrift(60.1, 24);
    TestWithout();
    TestOtherDisplays();
    TestStalls();
    TestUnknownRhythm();
    return 0;
}
