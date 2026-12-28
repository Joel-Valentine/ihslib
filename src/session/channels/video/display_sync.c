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
#include "display_sync.h"

#include <math.h>

/**
 * Time from a refresh to the hand-over. On webOS 11, a frame handed over about 23 ms after a refresh may or may not be
 * in time for the next but one. Earlier than this only adds delay. IHS_DisplaySyncCheck finds what suits others.
 */
#define HANDOVER_MS 18.0
/** Frames held for at least a refresh and this long, for this much time, are held for longer than needed */
#define SPARE_MS 5.0
#define WINDOW_MS 1500.0
/** After a stall it's obvious sooner */
#define RECENT_FRAMES 10
#define STALL_REFRESHES 1.7
#define CHECK_FRAMES 120
#define SETTLE_FRAMES 6
/** Twice around */
#define MAX_MOVES 8

static void ResetHold(IHS_DisplaySync *sync, double nowMs) {
    sync->shortest = sync->shortestBefore = sync->shortestRecent = INFINITY;
    sync->recent = 0;
    sync->windowStart = nowMs;
}

void IHS_DisplaySyncRefresh(IHS_DisplaySync *sync, double timeMs) {
    const double count = sync->refreshes ? round((timeMs - sync->refresh) / sync->period) : 0;
    if (sync->refreshes == 0 || count > 120 || sync->outliers > 20) {
        sync->refresh = timeMs;
        sync->period = 1000.0 / 60;
        sync->refreshes = 1;
        sync->outliers = 0;
        return;
    }
    const double error = timeMs - sync->refresh - count * sync->period;
    if (count < 1 || fabs(error) > 3) {
        sync->outliers++;
        return;
    }
    if (sync->outliers > 0) sync->outliers--;
    if (sync->refreshes < 1000) sync->refreshes++;
    sync->refresh += count * sync->period + error * (sync->refreshes < 60 ? 0.2 : 0.05);
    sync->period = fmin(fmax(sync->period + error * 0.0005, 16.6), 16.75);
}

bool IHS_DisplaySyncReady(const IHS_DisplaySync *sync, double nowMs) {
    return sync->moves < MAX_MOVES && sync->refreshes >= 60 && nowMs - sync->refresh < 1000;
}

/** First moment to hand over a frame that isn't before the given time */
static double SlotFrom(const IHS_DisplaySync *sync, double timeMs) {
    const double first = sync->refresh + HANDOVER_MS + sync->moves * sync->period / 4;
    return first + ceil((timeMs - first) / sync->period) * sync->period;
}

double IHS_DisplaySyncNext(IHS_DisplaySync *sync, unsigned frames, double arrivalMs, double nowMs) {
    double due = SlotFrom(sync, sync->due + (frames - 0.5) * sync->period);
    if (frames != 1) sync->settling = SETTLE_FRAMES;
    if (!sync->started || frames < 1 || frames > 3 || due - nowMs > 3 * sync->period) {
        sync->started = true;
        due = SlotFrom(sync, nowMs);
        ResetHold(sync, nowMs);
        sync->settling = SETTLE_FRAMES;
    } else if (due < nowMs - 1) {
        due = SlotFrom(sync, nowMs);
        sync->late++;
        sync->settling = SETTLE_FRAMES;
    }

    if (nowMs - sync->windowStart > WINDOW_MS) {
        sync->shortestBefore = sync->shortest;
        sync->shortest = INFINITY;
        sync->windowStart = nowMs;
    }
    if (sync->recent == RECENT_FRAMES) {
        sync->shortestRecent = INFINITY;
        sync->recent = 0;
    }
    const double held = due - arrivalMs;
    sync->shortest = fmin(sync->shortest, held);
    sync->shortestRecent = fmin(sync->shortestRecent, held);
    sync->recent++;
    const bool tooLong = isfinite(sync->shortestBefore) &&
                         fmin(sync->shortest, sync->shortestBefore) > sync->period + SPARE_MS;
    const bool stalled = sync->recent == RECENT_FRAMES &&
                         sync->shortestRecent > sync->period * STALL_REFRESHES + SPARE_MS;
    if (tooLong || stalled) {
        // Two frames in one refresh, so the display skips one
        due -= sync->period;
        sync->skipped++;
        sync->settling = SETTLE_FRAMES;
        ResetHold(sync, nowMs);
    }
    sync->due = due;
    return due > nowMs ? due - nowMs : 0;
}

void IHS_DisplaySyncCheck(IHS_DisplaySync *sync, int waiting) {
    if (waiting < 0) return;
    const bool changed = waiting != sync->waiting;
    sync->waiting = waiting;
    if (sync->settling > 0) {
        sync->settling--;
        return;
    }
    sync->changes += changed;
    if (++sync->checked < CHECK_FRAMES) return;
    // Steady hand-overs should always find the same number of frames
    if (sync->changes > CHECK_FRAMES / 10) {
        sync->moves++;
        sync->started = false;
    }
    sync->changes = sync->checked = 0;
}
