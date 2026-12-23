#pragma once

#include "ForgeTypes.h"
#include "ForgeID.h"

namespace forge {

struct ForgeInputState {
    ForgeVec2 mousePos = {0.0f, 0.0f};
    ForgeVec2 mouseDelta = {0.0f, 0.0f};
    ForgeVec2 scrollDelta = {0.0f, 0.0f};

    bool mouseDown[3] = {false, false, false};
    bool mousePressed[3] = {false, false, false};
    bool mouseReleased[3] = {false, false, false};

    ForgeID activeId = FORGE_INVALID_ID;
    ForgeID hotId = FORGE_INVALID_ID;
    ForgeID focusedId = FORGE_INVALID_ID;

    char textInputBuffer[32] = {0};
    uint8_t textInputLength = 0;

    bool keyBackspace = false;
    bool keyDelete = false;
    bool keyEnter = false;
    bool keyEscape = false;
    bool keyTab = false;
    bool keyLeft = false;
    bool keyRight = false;
    bool keyUp = false;
    bool keyDown = false;
    bool keyShift = false;
    bool keyCtrl = false;
    bool keyAlt = false;

    bool navUp = false;
    bool navDown = false;
    bool navLeft = false;
    bool navRight = false;
    bool navConfirm = false;
    bool navCancel = false;
    bool navPrev = false;
    bool navNext = false;
    ForgeVec2 navStick = {0.0f, 0.0f};
    bool navActive = false;

    bool HasFrameActivity() const noexcept {
        return mouseDelta.x != 0.0f || mouseDelta.y != 0.0f ||
               scrollDelta.x != 0.0f || scrollDelta.y != 0.0f ||
               mousePressed[0] || mousePressed[1] || mousePressed[2] ||
               mouseReleased[0] || mouseReleased[1] || mouseReleased[2] ||
               mouseDown[0] || mouseDown[1] || mouseDown[2] ||
               textInputLength > 0 ||
               keyBackspace || keyDelete || keyEnter || keyEscape || keyTab ||
               keyLeft || keyRight || keyUp || keyDown ||
               navUp || navDown || navLeft || navRight ||
               navConfirm || navCancel || navPrev || navNext ||
               navStick.x != 0.0f || navStick.y != 0.0f;
    }

    void ResetFrameDeltas() noexcept {
        mouseDelta = {0.0f, 0.0f};
        scrollDelta = {0.0f, 0.0f};
        mousePressed[0] = mousePressed[1] = mousePressed[2] = false;
        mouseReleased[0] = mouseReleased[1] = mouseReleased[2] = false;
        textInputLength = 0;
        textInputBuffer[0] = '\0';
        keyBackspace = false;
        keyDelete = false;
        keyEnter = false;
        keyEscape = false;
        keyTab = false;
        keyLeft = false;
        keyRight = false;
        keyUp = false;
        keyDown = false;
        navUp = false;
        navDown = false;
        navLeft = false;
        navRight = false;
        navConfirm = false;
        navCancel = false;
        navPrev = false;
        navNext = false;
        navStick = {0.0f, 0.0f};
    }
};

}
