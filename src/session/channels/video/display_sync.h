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
#pragma once

#include <stdbool.h>

/**
 * Hands frames over at the same moment of every display refresh. Without it, the host's and the display's rates drift
 * past each other, and for a few seconds each time small delays push frames back and forth between two refreshes.
 *
 * All times are in milliseconds. Starts zeroed.
 */
typedef struct IHS_DisplaySync {
    /** Latest refresh, and the time between two of them */
    double refresh, period;
    int refreshes, outliers;
    /** When the previous frame was due */
    bool started;
    double due;
    /** Shortest time a frame was held: in the current and the previous window, and among the last few frames */
    double shortest, shortestBefore, windowStart, shortestRecent;
    int recent;
    /** Quarters of a refresh the hand-over was moved by, because the display didn't take frames steadily */
    int moves;
    /** How often the number of waiting frames changed, and frames to leave out after an irregularity */
    int waiting, changes, checked, settling;
    /** For the log. The caller may reset them. */
    unsigned late, skipped;
} IHS_DisplaySync;

/** The display took a frame at this time */
void IHS_DisplaySyncRefresh(IHS_DisplaySync *sync, double timeMs);

/** Whether the display has a steady rhythm to follow */
bool IHS_DisplaySyncReady(const IHS_DisplaySync *sync, double nowMs);

/**
 * @param frames How many frames after the previous one this is
 * @param arrivalMs When the frame was received completely
 * @return Milliseconds to wait before handing over the frame
 */
double IHS_DisplaySyncNext(IHS_DisplaySync *sync, unsigned frames, double arrivalMs, double nowMs);

/**
 * Check that the hand-over suits this display, and move it if not. Call right before handing over a frame.
 * @param waiting Number of earlier frames that still wait to be displayed
 */
void IHS_DisplaySyncCheck(IHS_DisplaySync *sync, int waiting);
