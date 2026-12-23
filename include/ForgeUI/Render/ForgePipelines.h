#pragma once

#include "ForgeDrawList.h"

namespace forge {

enum class ForgeShaderProfile : uint8_t {
    GLSL_330_Core = 0,
    GLSL_ES_300 = 1,
    Vulkan_GLSL_450 = 2
};

struct ForgeShaderSource {
    const char* vertexSource;
    const char* fragmentSource;
};

class ForgePipelines {
public:
    static ForgeShaderSource GetShaderSource(ForgePipelineType pipeline,
                                             ForgeShaderProfile profile = ForgeShaderProfile::GLSL_330_Core);
    static ForgeShaderSource GetSceneShaderSource(ForgeShaderProfile profile = ForgeShaderProfile::GLSL_330_Core);
};

}
