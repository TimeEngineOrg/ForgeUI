#pragma once

#include "ForgeUI/Core/ForgeTypes.h"
#include "ForgeUI/Core/ForgeID.h"
#include "ForgeUI/Core/ForgeArena.h"
#include "ForgeUI/Core/ForgeStorage.h"
#include "ForgeUI/Core/ForgeContext.h"
#include "ForgeUI/Core/ForgeDirty.h"
#include "ForgeUI/Core/ForgeInput.h"
#include "ForgeUI/Core/ForgeAnim.h"
#include "ForgeUI/Core/ForgeGpuAnim.h"
#include "ForgeUI/Core/ForgeNav.h"
#include "ForgeUI/Core/ForgeSignal.h"
#include "ForgeUI/Core/ForgeSemantics.h"
#include "ForgeUI/Core/ForgeJobSystem.h"
#include "ForgeUI/Core/ForgeTheme.h"
#include "ForgeUI/Layout/ForgeLayoutEngine.h"
#include "ForgeUI/Render/ForgeDrawList.h"
#include "ForgeUI/Render/ForgeDrawCache.h"
#include "ForgeUI/Render/ForgeSceneBuffer.h"
#include "ForgeUI/Render/ForgePipelines.h"
#include "ForgeUI/Render/IForgeBackend.h"
#include "ForgeUI/Render/IForgeViewportBackend.h"
#include "ForgeUI/Font/IForgeFontRasterizer.h"
#include "ForgeUI/Font/ForgeFont_MSDF.h"
#include "ForgeUI/Font/ForgeDefaultFontData.h"
#include "ForgeUI/Widgets/ForgeWidgets.h"
#include "ForgeUI/Widgets/ForgeEditorWidgets.h"
#include "ForgeUI/HUD/ForgeHUDBlueprint.h"
#include "ForgeUI/Platform/ForgePlatform_GLFW.h"
#include "ForgeUI/Backend/ForgeBackend_Null.h"
#include "ForgeUI/Backend/ForgeBackend_CPU.h"
#if !defined(FORGE_HAS_OPENGL) || FORGE_HAS_OPENGL
#include "ForgeUI/Backend/ForgeBackend_OpenGL.h"
#endif
#if defined(_WIN32) && defined(FORGE_HAS_DX11) && FORGE_HAS_DX11
#include "ForgeUI/Backend/ForgeBackend_DX11.h"
#endif
#if defined(FORGE_HAS_VULKAN) && FORGE_HAS_VULKAN
#include "ForgeUI/Backend/ForgeBackend_Vulkan.h"
#endif
#if defined(__APPLE__) && defined(FORGE_HAS_METAL) && FORGE_HAS_METAL
#include "ForgeUI/Backend/ForgeBackend_Metal.h"
#endif
