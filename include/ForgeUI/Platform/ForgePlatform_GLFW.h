#pragma once

#include "../Core/ForgeInput.h"

namespace forge {

class ForgePlatform_GLFW {
public:
    static void OnMouseMove(ForgeInputState* input, float x, float y) noexcept {
        if (!input) return;
        input->mouseDelta.x = x - input->mousePos.x;
        input->mouseDelta.y = y - input->mousePos.y;
        input->mousePos.x = x;
        input->mousePos.y = y;
        if (input->mouseDelta.x != 0.0f || input->mouseDelta.y != 0.0f) {
            input->navActive = false;
        }
    }

    static void OnMouseButton(ForgeInputState* input, int button, int action) noexcept {
        if (!input || button < 0 || button > 2) return;
        if (action == 1) {
            input->mouseDown[button] = true;
            input->mousePressed[button] = true;
        } else if (action == 0) {
            input->mouseDown[button] = false;
            input->mouseReleased[button] = true;
        }
    }

    static void OnScroll(ForgeInputState* input, float xoffset, float yoffset) noexcept {
        if (!input) return;
        input->scrollDelta.x += xoffset;
        input->scrollDelta.y += yoffset;
    }

    static void OnChar(ForgeInputState* input, unsigned int codepoint) noexcept {
        if (!input) return;
        if (codepoint >= 32 && codepoint < 127 && input->textInputLength < 31) {
            input->textInputBuffer[input->textInputLength++] = static_cast<char>(codepoint);
            input->textInputBuffer[input->textInputLength] = '\0';
        }
    }

    static void OnKey(ForgeInputState* input, int key, int action) noexcept {
        if (!input) return;
        const bool pressedOrRepeat = (action == 1 || action == 2);
        const bool released = (action == 0);
        if (pressedOrRepeat) {
            if (key == 259) input->keyBackspace = true;
            if (key == 261) input->keyDelete = true;
            if (key == 257) input->keyEnter = true;
            if (key == 256) input->keyEscape = true;
            if (key == 258) input->keyTab = true;
            if (key == 263) input->keyLeft = true;
            if (key == 262) input->keyRight = true;
            if (key == 265) input->keyUp = true;
            if (key == 264) input->keyDown = true;
        }
        if (key == 340 || key == 344) input->keyShift = !released;
        if (key == 341 || key == 345) input->keyCtrl = !released;
        if (key == 342 || key == 346) input->keyAlt = !released;
    }

    // Header-only GLFW gamepad bridge (matches GLFW_GAMEPAD_BUTTON_* / GLFW_GAMEPAD_AXIS_* indices).
    static void OnGamepadButtonsAndAxes(ForgeInputState* input, const unsigned char* buttons, int buttonCount,
                                        const float* axes, int axisCount, float deadzone = 0.5f) noexcept {
        if (!input) return;
        if (buttons && buttonCount >= 15) {
            if (buttons[0])  { input->navConfirm = true; input->navActive = true; } // A / Cross
            if (buttons[1])  { input->navCancel = true;  input->navActive = true; } // B / Circle
            if (buttons[4])  { input->navPrev = true;    input->navActive = true; } // LB / L1
            if (buttons[5])  { input->navNext = true;    input->navActive = true; } // RB / R1
            if (buttons[11]) { input->navUp = true;      input->navActive = true; } // D-Pad Up
            if (buttons[12]) { input->navRight = true;   input->navActive = true; } // D-Pad Right
            if (buttons[13]) { input->navDown = true;    input->navActive = true; } // D-Pad Down
            if (buttons[14]) { input->navLeft = true;    input->navActive = true; } // D-Pad Left
        }
        if (axes && axisCount >= 2) {
            const float ax = axes[0];
            const float ay = axes[1];
            input->navStick = {ax, ay};
            if (ax < -deadzone) { input->navLeft = true;  input->navActive = true; }
            if (ax >  deadzone) { input->navRight = true; input->navActive = true; }
            if (ay < -deadzone) { input->navUp = true;    input->navActive = true; }
            if (ay >  deadzone) { input->navDown = true;  input->navActive = true; }
        }
    }

    // Maps ForgeMouseCursor to GLFW standard cursor shape constants (GLFW_ARROW_CURSOR, etc.).
    static int ToGLFWStandardCursor(ForgeMouseCursor cursor) noexcept {
        switch (cursor) {
            case ForgeMouseCursor::IBeam:      return 0x00036002; // GLFW_IBEAM_CURSOR
            case ForgeMouseCursor::Hand:       return 0x00036004; // GLFW_HAND_CURSOR
            case ForgeMouseCursor::ResizeEW:   return 0x00036005; // GLFW_RESIZE_EW_CURSOR
            case ForgeMouseCursor::ResizeNS:   return 0x00036006; // GLFW_RESIZE_NS_CURSOR
            case ForgeMouseCursor::ResizeNWSE: return 0x00036007; // GLFW_RESIZE_NWSE_CURSOR
            case ForgeMouseCursor::ResizeNESW: return 0x00036008; // GLFW_RESIZE_NESW_CURSOR
            case ForgeMouseCursor::ResizeAll:  return 0x00036009; // GLFW_RESIZE_ALL_CURSOR
            case ForgeMouseCursor::NotAllowed: return 0x0003600A; // GLFW_NOT_ALLOWED_CURSOR
            case ForgeMouseCursor::Arrow:
            default:                           return 0x00036001; // GLFW_ARROW_CURSOR
        }
    }
};

}
