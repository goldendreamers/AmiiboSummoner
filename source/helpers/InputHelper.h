#pragma once
/* Stub: the picker reads input in program/hid_hook.cpp, ImGui only draws. */
#include "nn/hid.h"
struct InputHelper {
    static bool isButtonPress(nn::hid::NpadButton) { return false; }
    static bool isButtonHold(nn::hid::NpadButton) { return false; }
    static bool isButtonRelease(nn::hid::NpadButton) { return false; }
    static void updatePadState() {}
    static nn::hid::NpadBaseState* GetControllerState() { static nn::hid::NpadBaseState s{}; return &s; }
};
