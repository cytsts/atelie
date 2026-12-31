/*
 * Copyright (c) 2017-2025 The Forge Interactive Inc.
 *
 * This file is part of The-Forge
 * (see https://github.com/ConfettiFX/The-Forge).
 *
 * Licensed to the Apache Software Foundation (ASF) under one
 * or more contributor license agreements.  See the NOTICE file
 * distributed with this work for additional information
 * regarding copyright ownership.  The ASF licenses this file
 * to you under the Apache License, Version 2.0 (the
 * "License"); you may not use this file except in compliance
 * with the License.  You may obtain a copy of the License at
 *
 *   http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing,
 * software distributed under the License is distributed on an
 * "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY
 * KIND, either express or implied.  See the License for the
 * specific language governing permissions and limitations
 * under the License.
 */

#include "../Interfaces/IOperatingSystem.h"
#include "../../Utilities/Interfaces/ILog.h"
#include "../../Utilities/Math/MathTypes.h"
#include "../Interfaces/IInput.h"

#include <android_native_app_glue.h>
#include <android/input.h>

// Ateliê: o controle é lido direto do sistema, e não pelo Paddleboat da Google, que só existe pronto. Os dedos vão inteiros para
// motor/src/android.cpp, que dá a cada um o seu número. Devolve se o aviso era de dedo.
bool (*gFingerEvent)(const AInputEvent*) = nullptr;

#include "../Input/InputCommon.h"

#include "../../Utilities/Interfaces/IMemory.h"

static constexpr uint32_t AKEYCODE_COUNT = AKEYCODE_PROFILE_SWITCH + 1;
static InputEnum          gKeyCodeMap[AKEYCODE_COUNT] = {};

static void MapKeyCodes()
{
    for (uint8_t i = 0; i < 26; ++i)
    {
        gKeyCodeMap[AKEYCODE_A + i] = (InputEnum)(K_A + i);
    }

    for (uint8_t i = 0; i < 10; ++i)
    {
        gKeyCodeMap[AKEYCODE_0 + i] = (InputEnum)(K_0 + i);
    }

    gKeyCodeMap[AKEYCODE_ENTER] = K_ENTER;
    gKeyCodeMap[AKEYCODE_ESCAPE] = K_ESCAPE;
    gKeyCodeMap[AKEYCODE_BACK] = K_ESCAPE;
    gKeyCodeMap[AKEYCODE_DEL] = K_BACKSPACE;
    gKeyCodeMap[AKEYCODE_TAB] = K_TAB;
    gKeyCodeMap[AKEYCODE_SPACE] = K_SPACE;
    gKeyCodeMap[AKEYCODE_MINUS] = K_MINUS;
    gKeyCodeMap[AKEYCODE_EQUALS] = K_EQUAL;
    gKeyCodeMap[AKEYCODE_LEFT_BRACKET] = K_LEFTBRACKET;
    gKeyCodeMap[AKEYCODE_RIGHT_BRACKET] = K_RIGHTBRACKET;
    gKeyCodeMap[AKEYCODE_BACKSLASH] = K_BACKSLASH;
    gKeyCodeMap[AKEYCODE_SEMICOLON] = K_SEMICOLON;
    gKeyCodeMap[AKEYCODE_APOSTROPHE] = K_APOSTROPHE;
    gKeyCodeMap[AKEYCODE_GRAVE] = K_GRAVE;
    gKeyCodeMap[AKEYCODE_COMMA] = K_COMMA;
    gKeyCodeMap[AKEYCODE_PERIOD] = K_PERIOD;
    gKeyCodeMap[AKEYCODE_SLASH] = K_SLASH;
    gKeyCodeMap[AKEYCODE_POUND] = INPUT_NONE;
    gKeyCodeMap[AKEYCODE_STAR] = INPUT_NONE;
    gKeyCodeMap[AKEYCODE_CAPS_LOCK] = K_CAPSLOCK;
    gKeyCodeMap[AKEYCODE_F1] = K_F1;
    gKeyCodeMap[AKEYCODE_F2] = K_F2;
    gKeyCodeMap[AKEYCODE_F3] = K_F3;
    gKeyCodeMap[AKEYCODE_F4] = K_F4;
    gKeyCodeMap[AKEYCODE_F5] = K_F5;
    gKeyCodeMap[AKEYCODE_F6] = K_F6;
    gKeyCodeMap[AKEYCODE_F7] = K_F7;
    gKeyCodeMap[AKEYCODE_F8] = K_F8;
    gKeyCodeMap[AKEYCODE_F9] = K_F9;
    gKeyCodeMap[AKEYCODE_F10] = K_F10;
    gKeyCodeMap[AKEYCODE_F11] = K_F11;
    gKeyCodeMap[AKEYCODE_F12] = K_F12;
    gKeyCodeMap[AKEYCODE_INSERT] = K_INS;
    gKeyCodeMap[AKEYCODE_HOME] = K_HOME;
    gKeyCodeMap[AKEYCODE_PAGE_UP] = K_PGUP;
    gKeyCodeMap[AKEYCODE_FORWARD_DEL] = K_DEL;
    gKeyCodeMap[AKEYCODE_PAGE_DOWN] = K_PGDN;
    gKeyCodeMap[AKEYCODE_DPAD_RIGHT] = K_RIGHTARROW;
    gKeyCodeMap[AKEYCODE_DPAD_LEFT] = K_LEFTARROW;
    gKeyCodeMap[AKEYCODE_DPAD_DOWN] = K_DOWNARROW;
    gKeyCodeMap[AKEYCODE_DPAD_UP] = K_UPARROW;
    gKeyCodeMap[AKEYCODE_NUM_LOCK] = K_KP_NUMLOCK;
    gKeyCodeMap[AKEYCODE_NUMPAD_DIVIDE] = K_KP_SLASH;
    gKeyCodeMap[AKEYCODE_NUMPAD_MULTIPLY] = K_KP_STAR;
    gKeyCodeMap[AKEYCODE_NUMPAD_SUBTRACT] = K_KP_MINUS;
    gKeyCodeMap[AKEYCODE_NUMPAD_ADD] = K_KP_PLUS;
    gKeyCodeMap[AKEYCODE_NUMPAD_ENTER] = K_KP_ENTER;
    gKeyCodeMap[AKEYCODE_NUMPAD_1] = K_KP_END;
    gKeyCodeMap[AKEYCODE_NUMPAD_2] = K_KP_DOWNARROW;
    gKeyCodeMap[AKEYCODE_NUMPAD_3] = K_KP_PGDN;
    gKeyCodeMap[AKEYCODE_NUMPAD_4] = K_KP_LEFTARROW;
    gKeyCodeMap[AKEYCODE_NUMPAD_5] = K_KP_NUMPAD_5;
    gKeyCodeMap[AKEYCODE_NUMPAD_6] = K_KP_RIGHTARROW;
    gKeyCodeMap[AKEYCODE_NUMPAD_7] = K_KP_HOME;
    gKeyCodeMap[AKEYCODE_NUMPAD_8] = K_KP_UPARROW;
    gKeyCodeMap[AKEYCODE_NUMPAD_9] = K_KP_PGUP;
    gKeyCodeMap[AKEYCODE_NUMPAD_0] = K_KP_INS;
    gKeyCodeMap[AKEYCODE_NUMPAD_DOT] = K_KP_DEL;
    gKeyCodeMap[AKEYCODE_NUMPAD_EQUALS] = K_KP_EQUALS;
    gKeyCodeMap[AKEYCODE_NUMPAD_LEFT_PAREN] = INPUT_NONE;
    gKeyCodeMap[AKEYCODE_NUMPAD_RIGHT_PAREN] = INPUT_NONE;
    gKeyCodeMap[AKEYCODE_CTRL_LEFT] = K_LCTRL;
    gKeyCodeMap[AKEYCODE_SHIFT_LEFT] = K_LSHIFT;
    gKeyCodeMap[AKEYCODE_ALT_LEFT] = K_LALT;
    gKeyCodeMap[AKEYCODE_CTRL_RIGHT] = K_RCTRL;
    gKeyCodeMap[AKEYCODE_SHIFT_RIGHT] = K_RSHIFT;
    gKeyCodeMap[AKEYCODE_ALT_RIGHT] = K_RALT;
    gKeyCodeMap[AKEYCODE_MENU] = K_MENU;
    gKeyCodeMap[AKEYCODE_SCROLL_LOCK] = K_SCROLLLOCK;

    gKeyCodeMap[AKEYCODE_BREAK] = K_PAUSE;
    gKeyCodeMap[AKEYCODE_SYSRQ] = K_PRINTSCREEN;
}
/************************************************************************/
// Touch
/************************************************************************/
#if defined(ENABLE_FORGE_TOUCH_INPUT)
#include "../Input/TouchInput.h"
#endif
/************************************************************************/
// Gamepad
/************************************************************************/
static int32_t gPadDevice[MAX_GAMEPADS] = {};
static float   gPadAxis[MAX_GAMEPADS][GPAD_AXIS_COUNT] = {}; // como veio; a folga do meio é descontada uma vez por quadro
static float   gPadHat[MAX_GAMEPADS][2] = {};
static bool    gPadTrigger[MAX_GAMEPADS][2] = {}; // L2 e R2 como tecla

static void PadClear(InputPortIndex p)
{
    GamepadResetState(p);
    memset(gPadAxis[p], 0, sizeof(gPadAxis[p]));
    memset(gPadHat[p], 0, sizeof(gPadHat[p]));
    memset(gPadTrigger[p], 0, sizeof(gPadTrigger[p]));
}

static InputPortIndex PadPort(int32_t device)
{
    InputPortIndex empty = PORT_INDEX_INVALID;
    for (InputPortIndex p = 0; p < MAX_GAMEPADS; ++p)
    {
        if (gGamepads[p].mActive && gPadDevice[p] == device)
            return p;
        if (!gGamepads[p].mActive && empty == PORT_INDEX_INVALID)
            empty = p;
    }
    if (empty == PORT_INDEX_INVALID)
        return empty;
    PadClear(empty);
    gPadDevice[empty] = device;
    gGamepads[empty].mActive = true;
    gGamepads[empty].pName = "Android";
    if (gGamepadAddedCb)
        gGamepadAddedCb(empty);
    return empty;
}

static InputEnum PadButton(int32_t keyCode, bool gamepad)
{
    switch (keyCode)
    {
    case AKEYCODE_BUTTON_A:      return GPAD_A;
    case AKEYCODE_BUTTON_B:      return GPAD_B;
    case AKEYCODE_BUTTON_X:      return GPAD_X;
    case AKEYCODE_BUTTON_Y:      return GPAD_Y;
    case AKEYCODE_BUTTON_L1:     return GPAD_L1;
    case AKEYCODE_BUTTON_R1:     return GPAD_R1;
    case AKEYCODE_BUTTON_THUMBL: return GPAD_L3;
    case AKEYCODE_BUTTON_THUMBR: return GPAD_R3;
    case AKEYCODE_BUTTON_START:  return GPAD_START;
    case AKEYCODE_BUTTON_SELECT: return GPAD_BACK;
    case AKEYCODE_DPAD_UP:       return gamepad ? GPAD_UP : INPUT_NONE;
    case AKEYCODE_DPAD_DOWN:     return gamepad ? GPAD_DOWN : INPUT_NONE;
    case AKEYCODE_DPAD_LEFT:     return gamepad ? GPAD_LEFT : INPUT_NONE;
    case AKEYCODE_DPAD_RIGHT:    return gamepad ? GPAD_RIGHT : INPUT_NONE;
    default:                     return INPUT_NONE;
    }
}

static bool PadKey(const AInputEvent* event)
{
    const bool      gamepad = (AInputEvent_getSource(event) & AINPUT_SOURCE_GAMEPAD) == AINPUT_SOURCE_GAMEPAD;
    const int32_t   code = AKeyEvent_getKeyCode(event);
    const bool      trigger = code == AKEYCODE_BUTTON_L2 || code == AKEYCODE_BUTTON_R2;
    const InputEnum button = PadButton(code, gamepad);
    if (button == INPUT_NONE && !trigger)
        return false;
    const InputPortIndex p = PadPort(AInputEvent_getDeviceId(event));
    if (p == PORT_INDEX_INVALID)
        return true;
    const bool down = AKeyEvent_getAction(event) == AKEY_EVENT_ACTION_DOWN;
    if (trigger)
        gPadTrigger[p][code == AKEYCODE_BUTTON_R2] = down;
    else
        gGamepads[p].mButtons[button - GPAD_BTN_FIRST] = down;
    return true;
}

static bool PadMotion(const AInputEvent* event)
{
    if ((AInputEvent_getSource(event) & AINPUT_SOURCE_JOYSTICK) != AINPUT_SOURCE_JOYSTICK)
        return false;
    const InputPortIndex p = PadPort(AInputEvent_getDeviceId(event));
    if (p == PORT_INDEX_INVALID)
        return true;
    const bool ended = (AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK) == AMOTION_EVENT_ACTION_CANCEL;
    auto       axis = [&](int32_t a) { return ended ? 0.0f : AMotionEvent_getAxisValue(event, a, 0); };
    float*     to = gPadAxis[p];
    // Para cima é positivo, como nos outros sistemas.
    to[GPAD_LX - GPAD_AXIS_FIRST] = axis(AMOTION_EVENT_AXIS_X);
    to[GPAD_LY - GPAD_AXIS_FIRST] = -axis(AMOTION_EVENT_AXIS_Y);
    to[GPAD_RX - GPAD_AXIS_FIRST] = axis(AMOTION_EVENT_AXIS_Z);
    to[GPAD_RY - GPAD_AXIS_FIRST] = -axis(AMOTION_EVENT_AXIS_RZ);
    // Cada controle conta o gatilho num dos dois eixos.
    to[GPAD_L2 - GPAD_AXIS_FIRST] = fmaxf(axis(AMOTION_EVENT_AXIS_LTRIGGER), axis(AMOTION_EVENT_AXIS_BRAKE));
    to[GPAD_R2 - GPAD_AXIS_FIRST] = fmaxf(axis(AMOTION_EVENT_AXIS_RTRIGGER), axis(AMOTION_EVENT_AXIS_GAS));
    // A cruz vem como eixo em muitos controles, e como tecla nos outros. Só mexe nos botões quando o eixo muda.
    const float hat[2] = { axis(AMOTION_EVENT_AXIS_HAT_X), axis(AMOTION_EVENT_AXIS_HAT_Y) };
    bool*       button = gGamepads[p].mButtons;
    if (hat[0] != gPadHat[p][0])
        button[GPAD_LEFT - GPAD_BTN_FIRST] = hat[0] < -0.5f, button[GPAD_RIGHT - GPAD_BTN_FIRST] = hat[0] > 0.5f;
    if (hat[1] != gPadHat[p][1])
        button[GPAD_UP - GPAD_BTN_FIRST] = hat[1] < -0.5f, button[GPAD_DOWN - GPAD_BTN_FIRST] = hat[1] > 0.5f;
    gPadHat[p][0] = hat[0], gPadHat[p][1] = hat[1];
    return true;
}

static void PadUpdate(InputPortIndex p)
{
    if (!gGamepads[p].mActive)
        return;
    memcpy(gGamepads[p].mAxis, gPadAxis[p], sizeof(gPadAxis[p]));
    // Há controle que só tem o gatilho como tecla, e há o que manda os dois: a tecla vale quando o eixo está parado.
    for (int side = 0; side < 2; ++side)
    {
        float& pull = gGamepads[p].mAxis[(side ? GPAD_R2 : GPAD_L2) - GPAD_AXIS_FIRST];
        if (gPadTrigger[p][side] && pull == 0.0f)
            pull = 1.0f;
    }
    GamepadProcessStick(p, GPAD_LX);
    GamepadProcessStick(p, GPAD_RX);
    GamepadProcessTrigger(p, GPAD_L2);
    GamepadProcessTrigger(p, GPAD_R2);
}

// O controle que se desliga some sem mandar nada para cá. Pergunta ao sistema por cada um, duas vezes por segundo.
static void PadsGone(JNIEnv* env, float dt)
{
    static float wait = 0.0f;
    if ((wait += dt) < 0.5f)
        return;
    wait = 0.0f;
    for (InputPortIndex p = 0; p < MAX_GAMEPADS; ++p)
    {
        if (!gGamepads[p].mActive)
            continue;
        jclass    devices = env->FindClass("android/view/InputDevice");
        jmethodID get = env->GetStaticMethodID(devices, "getDevice", "(I)Landroid/view/InputDevice;");
        jobject   device = env->CallStaticObjectMethod(devices, get, (jint)gPadDevice[p]);
        const bool here = device != NULL;
        env->DeleteLocalRef(device);
        env->DeleteLocalRef(devices);
        if (here)
            continue;
        PadClear(p);
        gGamepads[p].pName = gGamepadDisconnectedName;
        if (gGamepadRemovedCb)
            gGamepadRemovedCb(p);
    }
}
/************************************************************************/
// Keyboard
/************************************************************************/
static void ProcessKey(AInputEvent* event)
{
    int32_t         keyCode = AKeyEvent_getKeyCode(event);
    int32_t         action = AKeyEvent_getAction(event);
    const bool      pressed = AKEY_EVENT_ACTION_DOWN == action;
    const InputEnum key = (keyCode >= 0 && keyCode < TF_ARRAY_COUNT(gKeyCodeMap)) ? gKeyCodeMap[keyCode] : INPUT_NONE;
    if (key != INPUT_NONE)
    {
        gInputValues[key] = pressed;
    }
}
/************************************************************************/
// Platform implementation
/************************************************************************/
void platformInitInput(JNIEnv* env, jobject activity)
{
    MapKeyCodes();

#if defined(ENABLE_FORGE_TOUCH_INPUT)
    ResetTouchEvents();
    gVirtualJoystickLeft.mActive = true;
    gVirtualJoystickRight.mActive = true;
#endif

    InputInitCommon();
}

void platformExitInput(JNIEnv* env) {}

void platformUpdateLastInputState(android_app* app)
{
    memcpy(gLastInputValues, gInputValues, sizeof(gInputValues));

    gInputValues[MOUSE_WHEEL_UP] = false;
    gInputValues[MOUSE_WHEEL_DOWN] = false;
    gInputValues[MOUSE_DX] = 0;
    gInputValues[MOUSE_DY] = 0;
    for (InputPortIndex p = 0; p < MAX_GAMEPADS; ++p)
        GamepadUpdateLastState(p);
}

void platformUpdateInput(android_app* app, JNIEnv* env, uint32_t width, uint32_t height, float dt)
{
    PadsGone(env, dt);
    for (InputPortIndex portIndex = 0; portIndex < MAX_GAMEPADS; ++portIndex)
        PadUpdate(portIndex);

#if defined(ENABLE_FORGE_TOUCH_INPUT)

    // Touch events
    ProcessTouchEvents(width, height, dt);

    // Update mouse
    gInputValues[MOUSE_X] = gCursorPos[0];
    gInputValues[MOUSE_Y] = gCursorPos[1];
#endif

    gDeltaTime = dt;
}

void platformInputOnStart(JNIEnv* env) {}
void platformInputOnStop(JNIEnv* env) {}

int32_t platformInputEvent(struct android_app* app, AInputEvent* event)
{
    const int32_t type = AInputEvent_getType(event);
    if (gFingerEvent && gFingerEvent(event))
        return 1;
    if (AINPUT_EVENT_TYPE_KEY == type ? PadKey(event) : AINPUT_EVENT_TYPE_MOTION == type && PadMotion(event))
        return 1;
    // O voltar é Esc. O sistema não pode vê-lo também, ou fecharia o jogo por conta própria.
    if (AINPUT_EVENT_TYPE_KEY == type && AKeyEvent_getKeyCode(event) == AKEYCODE_BACK)
    {
        ProcessKey(event);
        return 1;
    }
    const int32_t source = AInputEvent_getSource(event);
    const bool    joystick = (source & AINPUT_SOURCE_JOYSTICK);
    const bool    gamepad = (source & AINPUT_SOURCE_GAMEPAD);
    const bool    touchscreen = (source & (AINPUT_SOURCE_TOUCHSCREEN | AINPUT_SOURCE_STYLUS));
    const bool    mouse = (source & AINPUT_SOURCE_MOUSE);
    const bool    keyboard = (source & AINPUT_SOURCE_KEYBOARD);

    if (!joystick && !gamepad && !touchscreen && !keyboard && !mouse)
    {
        return 0;
    }

    if (AINPUT_EVENT_TYPE_KEY == type)
    {
        if (joystick || gamepad || keyboard)
        {
            ProcessKey(event);
        }
    }
    else if (AINPUT_EVENT_TYPE_MOTION == type)
    {
        int32_t action = AMotionEvent_getAction(event);
        int32_t motionAction = action & AMOTION_EVENT_ACTION_MASK;
        // Treat tap as click
        if (touchscreen || mouse)
        {
            int32_t pointerIndex = (action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;

            if (AMOTION_EVENT_ACTION_DOWN == motionAction || AMOTION_EVENT_ACTION_UP == motionAction)
            {
                static int32_t previousButtonState = 0;
                int32_t        buttonState = AMotionEvent_getButtonState(event);

                const bool pressed = (AMOTION_EVENT_ACTION_DOWN == motionAction);
                if (!pressed)
                {
                    buttonState = previousButtonState;
                }
                if (!buttonState || (buttonState & AMOTION_EVENT_BUTTON_PRIMARY))
                {
                    gInputValues[MOUSE_1] = pressed;
                }
                if (buttonState & AMOTION_EVENT_BUTTON_SECONDARY)
                {
                    gInputValues[MOUSE_2] = pressed;
                }
                if (buttonState & AMOTION_EVENT_BUTTON_TERTIARY)
                {
                    gInputValues[MOUSE_3] = pressed;
                }

                previousButtonState = buttonState;
            }
            if (AMOTION_EVENT_ACTION_SCROLL == motionAction)
            {
                float scroll = AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_VSCROLL, pointerIndex);
                if (scroll > 0.0f)
                {
                    gInputValues[MOUSE_WHEEL_UP] = true;
                }
                else
                {
                    gInputValues[MOUSE_WHEEL_DOWN] = true;
                }
            }
        }

#if defined(ENABLE_FORGE_TOUCH_INPUT)
        if (touchscreen)
        {
            const uint32_t maxPointerCount = 8;

            int32_t    pointerIndex = INT32_MAX;
            TouchPhase phase;

            switch (motionAction)
            {
            case AMOTION_EVENT_ACTION_DOWN:
            case AMOTION_EVENT_ACTION_POINTER_DOWN:
            {
                pointerIndex = (action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
                phase = TOUCH_BEGAN;
                break;
            }
            case AMOTION_EVENT_ACTION_MOVE:
            {
                const uint32_t pointerCount = AMotionEvent_getPointerCount(event);
                for (uint32_t i = 0; (i < pointerCount) && (i < maxPointerCount); ++i)
                {
                    int32_t    pointerId = AMotionEvent_getPointerId(event, i);
                    int32_t    x = (int32_t)(AMotionEvent_getX(event, i));
                    int32_t    y = (int32_t)(AMotionEvent_getY(event, i));
                    TouchEvent touch = {};
                    touch.mId = pointerId;
                    touch.mPhase = TOUCH_MOVED;
                    touch.mPos[0] = x;
                    touch.mPos[1] = y;
                    AddTouchEvent(touch);
                }
                break;
            }
            case AMOTION_EVENT_ACTION_CANCEL:
            case AMOTION_EVENT_ACTION_UP:
            case AMOTION_EVENT_ACTION_POINTER_UP:
            {
                pointerIndex = (action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
                phase = TOUCH_ENDED;
                break;
            }
            }

            if (pointerIndex != INT32_MAX)
            {
                int32_t    pointerId = AMotionEvent_getPointerId(event, pointerIndex);
                int32_t    x = (int32_t)(AMotionEvent_getX(event, pointerIndex));
                int32_t    y = (int32_t)(AMotionEvent_getY(event, pointerIndex));
                TouchEvent touch = {};
                touch.mId = pointerId;
                touch.mPhase = phase;
                touch.mPos[0] = x;
                touch.mPos[1] = y;
                AddTouchEvent(touch);
            }
        }
#endif
    }

    return 0;
}
