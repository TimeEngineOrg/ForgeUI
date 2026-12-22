#pragma once

#include "ForgeTypes.h"
#include "ForgeStorage.h"
#include <cstdint>

namespace forge {

class ForgeDirtySystem {
public:
    static void BubbleUpDirty(ForgeStorage& storage, uint32_t elementIndex) noexcept;
    static void CascadeDirty(ForgeStorage& storage, uint32_t elementIndex) noexcept;
};

}
