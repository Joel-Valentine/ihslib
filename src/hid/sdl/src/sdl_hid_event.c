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

#include "ihslib/hid/sdl.h"

#include "hid/manager.h"

#include "sdl_hid_common.h"
#include "session/session_pri.h"

static bool HandleRemoveEvent(IHS_HIDManager *manager, const SDL_ControllerDeviceEvent *event);

static bool HandleCButtonEvent(IHS_HIDManager *manager, const SDL_ControllerButtonEvent *event);

static bool HandleCAxisEvent(IHS_HIDManager *manager, const SDL_ControllerAxisEvent *event);

static bool HandleSensorEvent(IHS_HIDManager *manager, const SDL_ControllerSensorEvent *event);

#if SDL_VERSION_ATLEAST(2, 0, 14)
static bool HandleTouchEvent(IHS_HIDManager *manager, const SDL_ControllerTouchpadEvent *event);
#endif

bool IHS_HIDHandleSDLEvent(IHS_Session *session, const SDL_Event *event) {
    switch (event->type) {
        case SDL_CONTROLLERDEVICEADDED: {
            IHS_SessionHIDNotifyDeviceChange(session);
            return true;
        }
        case SDL_CONTROLLERDEVICEREMOVED: {
            bool changed = HandleRemoveEvent(session->hidManager, &event->cdevice);
            IHS_SessionHIDNotifyDeviceChange(session);
            return changed;
        }
        case SDL_CONTROLLERBUTTONDOWN:
        case SDL_CONTROLLERBUTTONUP: {
            bool changed = HandleCButtonEvent(session->hidManager, &event->cbutton);
            bool submitted = changed && IHS_SessionHIDSendReport(session);
#if SDL_VERSION_ATLEAST(2, 0, 14)
            if (event->cbutton.button == SDL_CONTROLLER_BUTTON_TOUCHPAD) {
                IHS_SessionLog(session, IHS_LogLevelInfo, "HID", "Touchpad %s: %s",
                               event->type == SDL_CONTROLLERBUTTONDOWN ? "pressed" : "released",
                               submitted ? "report submitted" : (changed ? "no send reported" : "no report queued"));
            }
#endif
            (void) submitted;
            return changed;
        }
        case SDL_CONTROLLERAXISMOTION: {
            bool changed = HandleCAxisEvent(session->hidManager, &event->caxis);
            if (changed) {
                IHS_SessionHIDSendReport(session);
            }
            return changed;
        }
#if SDL_VERSION_ATLEAST(2, 0, 14)
        case SDL_CONTROLLERTOUCHPADDOWN:
        case SDL_CONTROLLERTOUCHPADMOTION:
        case SDL_CONTROLLERTOUCHPADUP: {
            bool changed = HandleTouchEvent(session->hidManager, &event->ctouchpad);
            bool submitted = changed && IHS_SessionHIDSendReport(session);
            if (event->type == SDL_CONTROLLERTOUCHPADDOWN) {
                IHS_SessionLog(session, IHS_LogLevelInfo, "HID", "Touchpad contact %u: %s",
                               (unsigned) event->ctouchpad.finger, submitted ? "report submitted" : "not submitted");
            }
            return changed;
        }
#endif
        case SDL_CONTROLLERSENSORUPDATE: {
            bool changed = HandleSensorEvent(session->hidManager, &event->csensor);
            if (changed) {
                IHS_SessionHIDSendReport(session);
            }
            return changed;
        }
    }
    return false;
}

#if SDL_VERSION_ATLEAST(2, 0, 14)
static bool HandleTouchEvent(IHS_HIDManager *manager, const SDL_ControllerTouchpadEvent *event) {
    if (event->touchpad != 0) {
        return false;
    }
    IHS_HIDManagedDevice *managed = IHS_HIDManagerDeviceByJoystickID(manager, event->which);
    if (managed == NULL) {
        return false;
    }
    IHS_HIDDeviceSDL *device = (IHS_HIDDeviceSDL *) managed->device;
    IHS_HIDDeviceLock(managed->device);
    bool changed = IHS_HIDReportSDLSetTouch(&device->states.current, event->finger,
                                           event->type != SDL_CONTROLLERTOUCHPADUP, event->x, event->y);
    changed = changed && IHS_HIDDeviceSDLQueueReport(device, false);
    IHS_HIDDeviceUnlock(managed->device);
    return changed;
}
#endif

bool IHS_HIDResetSDLGameControllers(IHS_Session *session) {
    IHS_HIDManager *manager = session->hidManager;
    bool changed = false;
    size_t count;
    IHS_HIDManagedDevice **snapshot = IHS_HIDManagerSnapshotOpenDevices(manager, &count);
    for (size_t i = 0; i < count; ++i) {
        IHS_HIDManagedDevice *managed = snapshot[i];
        if (!IHS_HIDDeviceIsSDL(managed->device)) {
            continue;
        }
        IHS_HIDDeviceSDL *device = (IHS_HIDDeviceSDL *) managed->device;
        IHS_HIDDeviceLock(managed->device);
        if (IHS_HIDReportSDLClear(&device->states.current)) {
            changed |= IHS_HIDDeviceSDLQueueReport(device, false);
        }
        IHS_HIDDeviceUnlock(managed->device);
    }
    free(snapshot);
    if (changed) {
        IHS_SessionHIDSendReport(session);
    }
    return true;
}

static bool HandleRemoveEvent(IHS_HIDManager *manager, const SDL_ControllerDeviceEvent *event) {
    IHS_HIDManagedDevice *managed = IHS_HIDManagerDeviceByJoystickID(manager, event->which);
    if (managed == NULL) {
        return false;
    }
    IHS_HIDManagedDeviceClose(managed);
    return true;
}

static bool HandleCButtonEvent(IHS_HIDManager *manager, const SDL_ControllerButtonEvent *event) {
    IHS_HIDManagedDevice *managed = IHS_HIDManagerDeviceByJoystickID(manager, event->which);
    if (managed == NULL) {
        return false;
    }
    IHS_HIDDeviceSDL *device = (IHS_HIDDeviceSDL *) managed->device;
    assert(device != NULL);
#if SDL_VERSION_ATLEAST(2, 0, 14)
    if (event->button == SDL_CONTROLLER_BUTTON_TOUCHPAD) {
        // SDL can dispatch the click before the motion/contact event from the
        // same physical packet. Read its current finger state before sending
        // the click so Steam gets the click and contact in one full report.
        Uint8 active[2] = {0};
        float x[2] = {0}, y[2] = {0};
        bool valid[2];
        for (int i = 0; i < 2; ++i) {
            valid[i] = SDL_GameControllerGetTouchpadFinger(device->controller, 0, i, &active[i],
                                                          &x[i], &y[i], NULL) == 0;
        }
        IHS_HIDDeviceLock(managed->device);
        for (int i = 0; i < 2; ++i) {
            if (valid[i]) {
                IHS_HIDReportSDLSetTouch(&device->states.current, i, active[i] == SDL_PRESSED, x[i], y[i]);
            }
        }
        bool queued = IHS_HIDReportSDLSetButton(&device->states.current, event->button, event->state == SDL_PRESSED)
                      && IHS_HIDDeviceSDLQueueReport(device, true);
        uint32_t flags = device->states.current.flags;
        IHS_HIDDeviceUnlock(managed->device);
        IHS_SessionLog(manager->session, IHS_LogLevelInfo, "HID.SDL",
                       "Touchpad click sample: SDL finger queries=%u, contact flags=0x%x",
                       (unsigned) (valid[0] + valid[1]), (unsigned) (flags & 0x110));
        return queued;
    }
#endif
    IHS_HIDDeviceLock(managed->device);
    bool changed = IHS_HIDReportSDLSetButton(&device->states.current, event->button,
                                             event->state == SDL_PRESSED);
    changed = changed && IHS_HIDDeviceSDLQueueReport(device, false);
    IHS_HIDDeviceUnlock(managed->device);
    return changed;
}

static bool HandleCAxisEvent(IHS_HIDManager *manager, const SDL_ControllerAxisEvent *event) {
    IHS_HIDManagedDevice *managed = IHS_HIDManagerDeviceByJoystickID(manager, event->which);
    if (managed == NULL) {
        return false;
    }
    IHS_HIDDeviceSDL *device = (IHS_HIDDeviceSDL *) managed->device;
    assert(device != NULL);
    IHS_HIDDeviceLock(managed->device);
    bool changed = IHS_HIDReportSDLSetAxis(&device->states.current, event->axis, event->value);
    changed = changed && IHS_HIDDeviceSDLQueueReport(device, false);
    IHS_HIDDeviceUnlock(managed->device);
    return changed;
}

static bool HandleSensorEvent(IHS_HIDManager *manager, const SDL_ControllerSensorEvent *event) {
    IHS_HIDManagedDevice *managed = IHS_HIDManagerDeviceByJoystickID(manager, event->which);
    if (managed == NULL) {
        return false;
    }
    IHS_HIDDeviceSDL *device = (IHS_HIDDeviceSDL *) managed->device;
    assert(device != NULL);
    IHS_HIDDeviceLock(managed->device);
    bool changed = false;
    if (event->sensor == SDL_SENSOR_ACCEL) {
        changed = IHS_HIDReportSDLSetAccel(&device->states.current, event->data);
    } else if (event->sensor == SDL_SENSOR_GYRO) {
        changed = IHS_HIDReportSDLSetGyro(&device->states.current, event->data);
    }
    changed = changed && IHS_HIDDeviceSDLQueueReport(device, false);
    IHS_HIDDeviceUnlock(managed->device);
    return changed;
}