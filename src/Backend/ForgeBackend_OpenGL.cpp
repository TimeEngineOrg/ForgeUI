#include "ForgeUI/Backend/ForgeBackend_OpenGL.h"
#include "ForgeUI/Core/ForgeGpuAnim.h"
#include <cstdlib>
#include <cstring>
#include <cstdio>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace forge {

#define GL_FRAGMENT_SHADER                0x8B30
#define GL_VERTEX_SHADER                  0x8B31
#define GL_COMPILE_STATUS                 0x8B81
#define GL_LINK_STATUS                    0x8B82
#define GL_ARRAY_BUFFER                   0x8892
#define GL_ELEMENT_ARRAY_BUFFER           0x8893
#define GL_UNIFORM_BUFFER                 0x8A11
#define GL_UNIFORM_BUFFER_BINDING         0x8A28
#define GL_STREAM_DRAW                    0x88E0
#define GL_DYNAMIC_DRAW                   0x88E8
#define GL_TEXTURE0                       0x84C0
#define GL_CLAMP_TO_EDGE                  0x812F
#define GL_BLEND                          0x0BE2
#define GL_SRC_ALPHA                      0x0302
#define GL_ONE_MINUS_SRC_ALPHA            0x0303
#define GL_CULL_FACE                      0x0B44
#define GL_DEPTH_TEST                     0x0B71
#define GL_SCISSOR_TEST                   0x0C11
#define GL_TRIANGLES                      0x0004
#define GL_TRIANGLE_STRIP                 0x0005
#define GL_FLOAT                          0x1406
#define GL_UNSIGNED_BYTE                  0x1401
#define GL_UNSIGNED_SHORT                 0x1403
#define GL_UNSIGNED_INT                   0x1405
#define GL_FALSE                          0
#define GL_TRUE                           1
#define GL_TEXTURE_2D                     0x0DE1
#define GL_TEXTURE_MIN_FILTER             0x2801
#define GL_TEXTURE_MAG_FILTER             0x2800
#define GL_TEXTURE_WRAP_S                 0x2802
#define GL_TEXTURE_WRAP_T                 0x2803
#define GL_LINEAR                         0x2601
#define GL_RGBA                           0x1908
#define GL_RGB                            0x1907
#define GL_UNPACK_ALIGNMENT               0x0CF5

#define GL_ACTIVE_TEXTURE                 0x84E0
#define GL_CURRENT_PROGRAM                0x8B8D
#define GL_VERTEX_ARRAY_BINDING           0x85B5
#define GL_ARRAY_BUFFER_BINDING           0x8894
#define GL_ELEMENT_ARRAY_BUFFER_BINDING   0x8895
#define GL_TEXTURE_BINDING_2D             0x8069
#define GL_VIEWPORT                       0x0BA2
#define GL_SCISSOR_BOX                    0x0C10
#define GL_BLEND_SRC_RGB                  0x80C9
#define GL_BLEND_DST_RGB                  0x80C8
#define GL_BLEND_SRC_ALPHA                0x80CB
#define GL_BLEND_DST_ALPHA                0x80CA
#define GL_BLEND_EQUATION_RGB             0x8009
#define GL_BLEND_EQUATION_ALPHA           0x883D
#define GL_COLOR_BUFFER_BIT               0x00004000
#define GL_INVALID_INDEX                  0xFFFFFFFFu
#define GL_VERSION                        0x1F02
#define GL_EXTENSIONS                     0x1F03
#define GL_MAJOR_VERSION                  0x821B
#define GL_MINOR_VERSION                  0x821C
#define GL_NUM_EXTENSIONS                 0x821D

typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef unsigned int GLbitfield;
typedef int GLint;
typedef int GLsizei;
typedef unsigned char GLboolean;
typedef unsigned char GLubyte;
typedef char GLchar;
typedef ptrdiff_t GLsizeiptr;
typedef ptrdiff_t GLintptr;
typedef float GLfloat;

#if defined(_WIN32)
#define GL_APIENTRY APIENTRY
#else
#define GL_APIENTRY
#endif

typedef void (GL_APIENTRY *PFNGLGENVERTEXARRAYSPROC)(GLsizei n, GLuint *arrays);
typedef void (GL_APIENTRY *PFNGLBINDVERTEXARRAYPROC)(GLuint array);
typedef void (GL_APIENTRY *PFNGLDELETEVERTEXARRAYSPROC)(GLsizei n, const GLuint *arrays);
typedef void (GL_APIENTRY *PFNGLGENBUFFERSPROC)(GLsizei n, GLuint *buffers);
typedef void (GL_APIENTRY *PFNGLBINDBUFFERPROC)(GLenum target, GLuint buffer);
typedef void (GL_APIENTRY *PFNGLBINDBUFFERBASEPROC)(GLenum target, GLuint index, GLuint buffer);
typedef void (GL_APIENTRY *PFNGLBUFFERDATAPROC)(GLenum target, GLsizeiptr size, const void *data, GLenum usage);
typedef void (GL_APIENTRY *PFNGLBUFFERSUBDATAPROC)(GLenum target, GLintptr offset, GLsizeiptr size, const void *data);
typedef void (GL_APIENTRY *PFNGLDELETEBUFFERSPROC)(GLsizei n, const GLuint *buffers);
typedef GLuint (GL_APIENTRY *PFNGLCREATESHADERPROC)(GLenum type);
typedef void (GL_APIENTRY *PFNGLSHADERSOURCEPROC)(GLuint shader, GLsizei count, const GLchar *const*string, const GLint *length);
typedef void (GL_APIENTRY *PFNGLCOMPILESHADERPROC)(GLuint shader);
typedef void (GL_APIENTRY *PFNGLGETSHADERIVPROC)(GLuint shader, GLenum pname, GLint *params);
typedef void (GL_APIENTRY *PFNGLGETSHADERINFOLOGPROC)(GLuint shader, GLsizei bufSize, GLsizei *length, GLchar *infoLog);
typedef void (GL_APIENTRY *PFNGLDELETESHADERPROC)(GLuint shader);
typedef GLuint (GL_APIENTRY *PFNGLCREATEPROGRAMPROC)(void);
typedef void (GL_APIENTRY *PFNGLATTACHSHADERPROC)(GLuint program, GLuint shader);
typedef void (GL_APIENTRY *PFNGLLINKPROGRAMPROC)(GLuint program);
typedef void (GL_APIENTRY *PFNGLGETPROGRAMIVPROC)(GLuint program, GLenum pname, GLint *params);
typedef void (GL_APIENTRY *PFNGLGETPROGRAMINFOLOGPROC)(GLuint program, GLsizei bufSize, GLsizei *length, GLchar *infoLog);
typedef void (GL_APIENTRY *PFNGLUSEPROGRAMPROC)(GLuint program);
typedef void (GL_APIENTRY *PFNGLDELETEPROGRAMPROC)(GLuint program);
typedef GLint (GL_APIENTRY *PFNGLGETUNIFORMLOCATIONPROC)(GLuint program, const GLchar *name);
typedef GLuint (GL_APIENTRY *PFNGLGETUNIFORMBLOCKINDEXPROC)(GLuint program, const GLchar *uniformBlockName);
typedef void (GL_APIENTRY *PFNGLUNIFORMBLOCKBINDINGPROC)(GLuint program, GLuint uniformBlockIndex, GLuint uniformBlockBinding);
typedef void (GL_APIENTRY *PFNGLUNIFORMMATRIX4FVPROC)(GLint location, GLsizei count, GLboolean transpose, const GLfloat *value);
typedef void (GL_APIENTRY *PFNGLUNIFORM1IPROC)(GLint location, GLint v0);
typedef void (GL_APIENTRY *PFNGLUNIFORM1FPROC)(GLint location, GLfloat v0);
typedef void (GL_APIENTRY *PFNGLUNIFORM2FPROC)(GLint location, GLfloat v0, GLfloat v1);
typedef void (GL_APIENTRY *PFNGLENABLEVERTEXATTRIBARRAYPROC)(GLuint index);
typedef void (GL_APIENTRY *PFNGLVERTEXATTRIBPOINTERPROC)(GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void *pointer);
typedef void (GL_APIENTRY *PFNGLVERTEXATTRIBIPOINTERPROC)(GLuint index, GLint size, GLenum type, GLsizei stride, const void *pointer);
typedef void (GL_APIENTRY *PFNGLACTIVETEXTUREPROC)(GLenum texture);
typedef void (GL_APIENTRY *PFNGLCLEARPROC)(GLbitfield mask);
typedef void (GL_APIENTRY *PFNGLCLEARCOLORPROC)(GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha);
typedef void (GL_APIENTRY *PFNGLVIEWPORTPROC)(GLint x, GLint y, GLsizei width, GLsizei height);
typedef void (GL_APIENTRY *PFNGLENABLEPROC)(GLenum cap);
typedef void (GL_APIENTRY *PFNGLDISABLEPROC)(GLenum cap);
typedef void (GL_APIENTRY *PFNGLBLENDFUNCPROC)(GLenum sfactor, GLenum dfactor);
typedef void (GL_APIENTRY *PFNGLSCISSORPROC)(GLint x, GLint y, GLsizei width, GLsizei height);
typedef void (GL_APIENTRY *PFNGLDRAWELEMENTSPROC)(GLenum mode, GLsizei count, GLenum type, const void *indices);
typedef void (GL_APIENTRY *PFNGLDRAWELEMENTSBASEVERTEXPROC)(GLenum mode, GLsizei count, GLenum type, const void *indices, GLint basevertex);
typedef void (GL_APIENTRY *PFNGLDRAWARRAYSINSTANCEDPROC)(GLenum mode, GLint first, GLsizei count, GLsizei instancecount);
typedef void (GL_APIENTRY *PFNGLVERTEXATTRIBDIVISORPROC)(GLuint index, GLuint divisor);
typedef void (GL_APIENTRY *PFNGLGENTEXTURESPROC)(GLsizei n, GLuint *textures);
typedef void (GL_APIENTRY *PFNGLBINDTEXTUREPROC)(GLenum target, GLuint texture);
typedef void (GL_APIENTRY *PFNGLDELETETEXTURESPROC)(GLsizei n, const GLuint *textures);
typedef void (GL_APIENTRY *PFNGLTEXPARAMETERIPROC)(GLenum target, GLenum pname, GLint param);
typedef void (GL_APIENTRY *PFNGLTEXIMAGE2DPROC)(GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const void *pixels);
typedef void (GL_APIENTRY *PFNGLTEXSUBIMAGE2DPROC)(GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLenum type, const void *pixels);
typedef void (GL_APIENTRY *PFNGLPIXELSTOREIPROC)(GLenum pname, GLint param);
typedef void (GL_APIENTRY *PFNGLGETINTEGERVPROC)(GLenum pname, GLint *data);
typedef const GLubyte* (GL_APIENTRY *PFNGLGETSTRINGPROC)(GLenum name);
typedef const GLubyte* (GL_APIENTRY *PFNGLGETSTRINGIPROC)(GLenum name, GLuint index);
typedef GLboolean (GL_APIENTRY *PFNGLISENABLEDPROC)(GLenum cap);
typedef void (GL_APIENTRY *PFNGLBLENDFUNCSEPARATEPROC)(GLenum sfactorRGB, GLenum dfactorRGB, GLenum sfactorAlpha, GLenum dfactorAlpha);
typedef void (GL_APIENTRY *PFNGLBLENDEQUATIONPROC)(GLenum mode);
typedef void (GL_APIENTRY *PFNGLBLENDEQUATIONSEPARATEPROC)(GLenum modeRGB, GLenum modeAlpha);

static PFNGLGENVERTEXARRAYSPROC          glGenVertexArrays_ = nullptr;
static PFNGLBINDVERTEXARRAYPROC          glBindVertexArray_ = nullptr;
static PFNGLDELETEVERTEXARRAYSPROC       glDeleteVertexArrays_ = nullptr;
static PFNGLGENBUFFERSPROC               glGenBuffers_ = nullptr;
static PFNGLBINDBUFFERPROC               glBindBuffer_ = nullptr;
static PFNGLBINDBUFFERBASEPROC           glBindBufferBase_ = nullptr;
static PFNGLBUFFERDATAPROC               glBufferData_ = nullptr;
static PFNGLBUFFERSUBDATAPROC            glBufferSubData_ = nullptr;
static PFNGLDELETEBUFFERSPROC            glDeleteBuffers_ = nullptr;
static PFNGLCREATESHADERPROC             glCreateShader_ = nullptr;
static PFNGLSHADERSOURCEPROC             glShaderSource_ = nullptr;
static PFNGLCOMPILESHADERPROC            glCompileShader_ = nullptr;
static PFNGLGETSHADERIVPROC              glGetShaderiv_ = nullptr;
static PFNGLGETSHADERINFOLOGPROC         glGetShaderInfoLog_ = nullptr;
static PFNGLDELETESHADERPROC             glDeleteShader_ = nullptr;
static PFNGLCREATEPROGRAMPROC            glCreateProgram_ = nullptr;
static PFNGLATTACHSHADERPROC             glAttachShader_ = nullptr;
static PFNGLLINKPROGRAMPROC              glLinkProgram_ = nullptr;
static PFNGLGETPROGRAMIVPROC             glGetProgramiv_ = nullptr;
static PFNGLGETPROGRAMINFOLOGPROC        glGetProgramInfoLog_ = nullptr;
static PFNGLUSEPROGRAMPROC               glUseProgram_ = nullptr;
static PFNGLDELETEPROGRAMPROC            glDeleteProgram_ = nullptr;
static PFNGLGETUNIFORMLOCATIONPROC       glGetUniformLocation_ = nullptr;
static PFNGLGETUNIFORMBLOCKINDEXPROC     glGetUniformBlockIndex_ = nullptr;
static PFNGLUNIFORMBLOCKBINDINGPROC      glUniformBlockBinding_ = nullptr;
static PFNGLUNIFORMMATRIX4FVPROC         glUniformMatrix4fv_ = nullptr;
static PFNGLUNIFORM1IPROC                glUniform1i_ = nullptr;
static PFNGLUNIFORM1FPROC                glUniform1f_ = nullptr;
static PFNGLUNIFORM2FPROC                glUniform2f_ = nullptr;
static PFNGLENABLEVERTEXATTRIBARRAYPROC  glEnableVertexAttribArray_ = nullptr;
static PFNGLVERTEXATTRIBPOINTERPROC      glVertexAttribPointer_ = nullptr;
static PFNGLVERTEXATTRIBIPOINTERPROC     glVertexAttribIPointer_ = nullptr;
static PFNGLACTIVETEXTUREPROC            glActiveTexture_ = nullptr;
static PFNGLCLEARPROC                    glClear_ = nullptr;
static PFNGLCLEARCOLORPROC               glClearColor_ = nullptr;
static PFNGLVIEWPORTPROC                 glViewport_ = nullptr;
static PFNGLENABLEPROC                   glEnable_ = nullptr;
static PFNGLDISABLEPROC                  glDisable_ = nullptr;
static PFNGLBLENDFUNCPROC                glBlendFunc_ = nullptr;
static PFNGLSCISSORPROC                  glScissor_ = nullptr;
static PFNGLDRAWELEMENTSPROC             glDrawElements_ = nullptr;
static PFNGLDRAWELEMENTSBASEVERTEXPROC   glDrawElementsBaseVertex_ = nullptr;
static PFNGLDRAWARRAYSINSTANCEDPROC      glDrawArraysInstanced_ = nullptr;
static PFNGLVERTEXATTRIBDIVISORPROC      glVertexAttribDivisor_ = nullptr;
static PFNGLGENTEXTURESPROC              glGenTextures_ = nullptr;
static PFNGLBINDTEXTUREPROC              glBindTexture_ = nullptr;
static PFNGLDELETETEXTURESPROC           glDeleteTextures_ = nullptr;
static PFNGLTEXPARAMETERIPROC            glTexParameteri_ = nullptr;
static PFNGLTEXIMAGE2DPROC               glTexImage2D_ = nullptr;
static PFNGLTEXSUBIMAGE2DPROC            glTexSubImage2D_ = nullptr;
static PFNGLPIXELSTOREIPROC              glPixelStorei_ = nullptr;
static PFNGLGETINTEGERVPROC              glGetIntegerv_ = nullptr;
static PFNGLGETSTRINGPROC                glGetString_ = nullptr;
static PFNGLGETSTRINGIPROC               glGetStringi_ = nullptr;
static PFNGLISENABLEDPROC                glIsEnabled_ = nullptr;
static PFNGLBLENDFUNCSEPARATEPROC        glBlendFuncSeparate_ = nullptr;
static PFNGLBLENDEQUATIONPROC            glBlendEquation_ = nullptr;
static PFNGLBLENDEQUATIONSEPARATEPROC    glBlendEquationSeparate_ = nullptr;

static ForgeGLLoaderFunc s_ActiveCustomLoader = nullptr;

static void* GetGLProc(const char* name) {
    if (s_ActiveCustomLoader) {
        void* p = s_ActiveCustomLoader(name);
        if (p) return p;
    }
#if defined(_WIN32)
    static HMODULE hModule = LoadLibraryA("opengl32.dll");
    void* p = nullptr;
    typedef PROC (WINAPI *PFNWGLGETPROCADDRESS)(LPCSTR);
    static PFNWGLGETPROCADDRESS wglGetProcAddress_ = (PFNWGLGETPROCADDRESS)GetProcAddress(hModule, "wglGetProcAddress");
    if (wglGetProcAddress_) {
        p = (void*)wglGetProcAddress_(name);
    }
    if (!p || p == (void*)0x1 || p == (void*)0x2 || p == (void*)0x3 || p == (void*)-1) {
        p = (void*)GetProcAddress(hModule, name);
    }
    return p;
#else
    return nullptr;
#endif
}

ForgeBackend_OpenGL::ForgeBackend_OpenGL()
    : m_DisplayWidth(1920)
    , m_DisplayHeight(1080)
    , m_ScaleX(1.0f)
    , m_ScaleY(1.0f)
    , m_PxRange(4.0f)
    , m_AtlasInvSize(1.0f / 256.0f)
    , m_AutoClear(false)
    , m_ClearColor(0.05f, 0.05f, 0.07f, 1.0f)
    , m_CustomLoader(nullptr)
    , m_VAO(0)
    , m_VBO(0)
    , m_IBO(0)
    , m_ClipUBO(0)
    , m_VBOSize(0)
    , m_IBOSize(0)
#if defined(FORGE_HAS_GLES) && FORGE_HAS_GLES
    , m_ShaderProfile(ForgeShaderProfile::GLSL_ES_300)
#else
    , m_ShaderProfile(ForgeShaderProfile::GLSL_330_Core)
#endif
    , m_GLLoaded(false) {
    for (size_t i = 0; i < static_cast<size_t>(ForgePipelineType::Count); ++i) {
        m_Programs[i] = 0;
        m_LocProj[i] = -1;
        m_LocTexture[i] = -1;
        m_LocPxRange[i] = -1;
        m_LocAtlasInvSize[i] = -1;
    }
    m_Stats = {};
    m_StateBackup = {};
}

ForgeBackend_OpenGL::~ForgeBackend_OpenGL() {
    Shutdown();
}

void ForgeBackend_OpenGL::SetCustomLoader(ForgeGLLoaderFunc loader) {
    m_CustomLoader = loader;
    s_ActiveCustomLoader = loader;
    m_GLLoaded = false;
}

void ForgeBackend_OpenGL::SetAutoClear(bool enable, const ForgeColor& clearColor) {
    m_AutoClear = enable;
    m_ClearColor = clearColor;
}

void ForgeBackend_OpenGL::SetDisplayScale(float scaleX, float scaleY) {
    m_ScaleX = (scaleX > 0.0f) ? scaleX : 1.0f;
    m_ScaleY = (scaleY > 0.0f) ? scaleY : 1.0f;
}

void ForgeBackend_OpenGL::SetMSDFParams(float pxRange, float atlasSize) {
    m_PxRange = (pxRange > 0.0f) ? pxRange : 4.0f;
    m_AtlasInvSize = (atlasSize > 0.0f) ? (1.0f / atlasSize) : (1.0f / 256.0f);
}

void ForgeBackend_OpenGL::SetShaderProfile(ForgeShaderProfile profile) {
    m_ShaderProfile = profile;
    if (m_GLLoaded) m_UseBaseVertexDraw = SupportsBaseVertexDraw();
}

bool ForgeBackend_OpenGL::SupportsBaseVertexDraw() const {
    if (!glDrawElementsBaseVertex_) return false;

    bool isES = (m_ShaderProfile == ForgeShaderProfile::GLSL_ES_300);
    int major = 0, minor = 0;
    if (glGetString_) {
        const char* version = reinterpret_cast<const char*>(glGetString_(GL_VERSION));
        if (version) {
            isES = (std::strncmp(version, "OpenGL ES ", 10) == 0);
            int ma = 0, mi = 0;
            if (std::sscanf(version + (isES ? 10 : 0), "%d.%d", &ma, &mi) == 2) {
                major = ma;
                minor = mi;
            }
        }
    }
    if (major == 0 && glGetIntegerv_) {
        glGetIntegerv_(GL_MAJOR_VERSION, &major);
        glGetIntegerv_(GL_MINOR_VERSION, &minor);
    }

    // GL_EXTENSIONS is only valid as a string on pre-3.0 contexts; Core GL 3.0+
    // and ES 3.0+ require the indexed GL_NUM_EXTENSIONS / glGetStringi query.
    bool hasExtension = false;
    if (major >= 3) {
        if (glGetStringi_ && glGetIntegerv_) {
            GLint numExtensions = 0;
            glGetIntegerv_(GL_NUM_EXTENSIONS, &numExtensions);
            for (GLint i = 0; i < numExtensions; ++i) {
                const char* ext = reinterpret_cast<const char*>(glGetStringi_(GL_EXTENSIONS, static_cast<GLuint>(i)));
                if (ext && (std::strcmp(ext, "GL_OES_draw_elements_base_vertex") == 0 ||
                            std::strcmp(ext, "GL_EXT_draw_elements_base_vertex") == 0)) {
                    hasExtension = true;
                    break;
                }
            }
        }
    } else if (glGetString_) {
        const char* ext = reinterpret_cast<const char*>(glGetString_(GL_EXTENSIONS));
        if (ext) {
            hasExtension = (std::strstr(ext, "GL_OES_draw_elements_base_vertex") != nullptr ||
                            std::strstr(ext, "GL_EXT_draw_elements_base_vertex") != nullptr);
        }
    }

    // ANGLE's libGLESv2 exports glDrawElementsBaseVertex even on ES 3.0 contexts;
    // calling it there raises GL_INVALID_OPERATION. ES 3.2 / desktop GL 3.2+ or the
    // OES/EXT extension are required.
    if (isES) {
        if (m_ShaderProfile == ForgeShaderProfile::GLSL_ES_300 && !hasExtension) return false;
        return hasExtension || major > 3 || (major == 3 && minor >= 2);
    }
    if (major == 0) return m_ShaderProfile != ForgeShaderProfile::GLSL_ES_300;
    return hasExtension || major > 3 || (major == 3 && minor >= 2);
}

void ForgeBackend_OpenGL::BindMeshAttributePointers(size_t byteOffset) {
    glBindBuffer_(GL_ARRAY_BUFFER, m_VBO);
    const GLsizei stride = static_cast<GLsizei>(sizeof(ForgeDrawVertex));
    const char* base = reinterpret_cast<const char*>(byteOffset);
    glVertexAttribPointer_(0, 2, GL_FLOAT, GL_FALSE, stride, base + offsetof(ForgeDrawVertex, pos));
    glVertexAttribPointer_(1, 2, GL_FLOAT, GL_FALSE, stride, base + offsetof(ForgeDrawVertex, uv));
    glVertexAttribIPointer_(2, 1, GL_UNSIGNED_INT, stride, base + offsetof(ForgeDrawVertex, color));
    glVertexAttribIPointer_(3, 1, GL_UNSIGNED_INT, stride, base + offsetof(ForgeDrawVertex, halfSizeQ));
    glVertexAttribIPointer_(4, 1, GL_UNSIGNED_INT, stride, base + offsetof(ForgeDrawVertex, shapePacked));
    glVertexAttribIPointer_(5, 1, GL_UNSIGNED_INT, stride, base + offsetof(ForgeDrawVertex, clipIndex));
}

bool ForgeBackend_OpenGL::LoadGLFunctions() {
    if (m_GLLoaded) return true;

    s_ActiveCustomLoader = m_CustomLoader;

    glGenVertexArrays_ = (PFNGLGENVERTEXARRAYSPROC)GetGLProc("glGenVertexArrays");
    glBindVertexArray_ = (PFNGLBINDVERTEXARRAYPROC)GetGLProc("glBindVertexArray");
    glDeleteVertexArrays_ = (PFNGLDELETEVERTEXARRAYSPROC)GetGLProc("glDeleteVertexArrays");
    glGenBuffers_ = (PFNGLGENBUFFERSPROC)GetGLProc("glGenBuffers");
    glBindBuffer_ = (PFNGLBINDBUFFERPROC)GetGLProc("glBindBuffer");
    glBindBufferBase_ = (PFNGLBINDBUFFERBASEPROC)GetGLProc("glBindBufferBase");
    glBufferData_ = (PFNGLBUFFERDATAPROC)GetGLProc("glBufferData");
    glBufferSubData_ = (PFNGLBUFFERSUBDATAPROC)GetGLProc("glBufferSubData");
    glDeleteBuffers_ = (PFNGLDELETEBUFFERSPROC)GetGLProc("glDeleteBuffers");
    glCreateShader_ = (PFNGLCREATESHADERPROC)GetGLProc("glCreateShader");
    glShaderSource_ = (PFNGLSHADERSOURCEPROC)GetGLProc("glShaderSource");
    glCompileShader_ = (PFNGLCOMPILESHADERPROC)GetGLProc("glCompileShader");
    glGetShaderiv_ = (PFNGLGETSHADERIVPROC)GetGLProc("glGetShaderiv");
    glGetShaderInfoLog_ = (PFNGLGETSHADERINFOLOGPROC)GetGLProc("glGetShaderInfoLog");
    glDeleteShader_ = (PFNGLDELETESHADERPROC)GetGLProc("glDeleteShader");
    glCreateProgram_ = (PFNGLCREATEPROGRAMPROC)GetGLProc("glCreateProgram");
    glAttachShader_ = (PFNGLATTACHSHADERPROC)GetGLProc("glAttachShader");
    glLinkProgram_ = (PFNGLLINKPROGRAMPROC)GetGLProc("glLinkProgram");
    glGetProgramiv_ = (PFNGLGETPROGRAMIVPROC)GetGLProc("glGetProgramiv");
    glGetProgramInfoLog_ = (PFNGLGETPROGRAMINFOLOGPROC)GetGLProc("glGetProgramInfoLog");
    glUseProgram_ = (PFNGLUSEPROGRAMPROC)GetGLProc("glUseProgram");
    glDeleteProgram_ = (PFNGLDELETEPROGRAMPROC)GetGLProc("glDeleteProgram");
    glGetUniformLocation_ = (PFNGLGETUNIFORMLOCATIONPROC)GetGLProc("glGetUniformLocation");
    glGetUniformBlockIndex_ = (PFNGLGETUNIFORMBLOCKINDEXPROC)GetGLProc("glGetUniformBlockIndex");
    glUniformBlockBinding_ = (PFNGLUNIFORMBLOCKBINDINGPROC)GetGLProc("glUniformBlockBinding");
    glUniformMatrix4fv_ = (PFNGLUNIFORMMATRIX4FVPROC)GetGLProc("glUniformMatrix4fv");
    glUniform1i_ = (PFNGLUNIFORM1IPROC)GetGLProc("glUniform1i");
    glUniform1f_ = (PFNGLUNIFORM1FPROC)GetGLProc("glUniform1f");
    glUniform2f_ = (PFNGLUNIFORM2FPROC)GetGLProc("glUniform2f");
    glEnableVertexAttribArray_ = (PFNGLENABLEVERTEXATTRIBARRAYPROC)GetGLProc("glEnableVertexAttribArray");
    glVertexAttribPointer_ = (PFNGLVERTEXATTRIBPOINTERPROC)GetGLProc("glVertexAttribPointer");
    glVertexAttribIPointer_ = (PFNGLVERTEXATTRIBIPOINTERPROC)GetGLProc("glVertexAttribIPointer");
    glActiveTexture_ = (PFNGLACTIVETEXTUREPROC)GetGLProc("glActiveTexture");

    glClear_ = (PFNGLCLEARPROC)GetGLProc("glClear");
    glClearColor_ = (PFNGLCLEARCOLORPROC)GetGLProc("glClearColor");
    glViewport_ = (PFNGLVIEWPORTPROC)GetGLProc("glViewport");
    glEnable_ = (PFNGLENABLEPROC)GetGLProc("glEnable");
    glDisable_ = (PFNGLDISABLEPROC)GetGLProc("glDisable");
    glBlendFunc_ = (PFNGLBLENDFUNCPROC)GetGLProc("glBlendFunc");
    glScissor_ = (PFNGLSCISSORPROC)GetGLProc("glScissor");
    glDrawElements_ = (PFNGLDRAWELEMENTSPROC)GetGLProc("glDrawElements");
    glDrawElementsBaseVertex_ = (PFNGLDRAWELEMENTSBASEVERTEXPROC)GetGLProc("glDrawElementsBaseVertex");
    glDrawArraysInstanced_ = (PFNGLDRAWARRAYSINSTANCEDPROC)GetGLProc("glDrawArraysInstanced");
    glVertexAttribDivisor_ = (PFNGLVERTEXATTRIBDIVISORPROC)GetGLProc("glVertexAttribDivisor");
    glGenTextures_ = (PFNGLGENTEXTURESPROC)GetGLProc("glGenTextures");
    glBindTexture_ = (PFNGLBINDTEXTUREPROC)GetGLProc("glBindTexture");
    glDeleteTextures_ = (PFNGLDELETETEXTURESPROC)GetGLProc("glDeleteTextures");
    glTexParameteri_ = (PFNGLTEXPARAMETERIPROC)GetGLProc("glTexParameteri");
    glTexImage2D_ = (PFNGLTEXIMAGE2DPROC)GetGLProc("glTexImage2D");
    glTexSubImage2D_ = (PFNGLTEXSUBIMAGE2DPROC)GetGLProc("glTexSubImage2D");
    glPixelStorei_ = (PFNGLPIXELSTOREIPROC)GetGLProc("glPixelStorei");

    glGetIntegerv_ = (PFNGLGETINTEGERVPROC)GetGLProc("glGetIntegerv");
    glGetString_ = (PFNGLGETSTRINGPROC)GetGLProc("glGetString");
    glGetStringi_ = (PFNGLGETSTRINGIPROC)GetGLProc("glGetStringi");
    glIsEnabled_ = (PFNGLISENABLEDPROC)GetGLProc("glIsEnabled");
    glBlendFuncSeparate_ = (PFNGLBLENDFUNCSEPARATEPROC)GetGLProc("glBlendFuncSeparate");
    glBlendEquation_ = (PFNGLBLENDEQUATIONPROC)GetGLProc("glBlendEquation");
    glBlendEquationSeparate_ = (PFNGLBLENDEQUATIONSEPARATEPROC)GetGLProc("glBlendEquationSeparate");

    if (!glGenVertexArrays_ || !glBindVertexArray_ || !glGenBuffers_ || !glBindBuffer_ ||
        !glBufferData_ || !glCreateShader_ || !glShaderSource_ || !glCompileShader_ ||
        !glCreateProgram_ || !glAttachShader_ || !glLinkProgram_ || !glUseProgram_ ||
        !glDrawElements_ || !glEnable_ || !glDisable_) {
        return false;
    }

    m_UseBaseVertexDraw = SupportsBaseVertexDraw();
    m_GLLoaded = true;
    return true;
}

void ForgeBackend_OpenGL::BackupGLState() {
    if (!m_GLLoaded) return;

    if (glGetIntegerv_) {
        glGetIntegerv_(GL_ACTIVE_TEXTURE, &m_StateBackup.activeTexture);
        glGetIntegerv_(GL_CURRENT_PROGRAM, &m_StateBackup.program);
        glGetIntegerv_(GL_TEXTURE_BINDING_2D, &m_StateBackup.texture2D);
        glGetIntegerv_(GL_VERTEX_ARRAY_BINDING, &m_StateBackup.vertexArray);
        glGetIntegerv_(GL_ARRAY_BUFFER_BINDING, &m_StateBackup.arrayBuffer);
        glGetIntegerv_(GL_ELEMENT_ARRAY_BUFFER_BINDING, &m_StateBackup.elementArrayBuffer);
        glGetIntegerv_(GL_UNIFORM_BUFFER_BINDING, &m_StateBackup.uniformBuffer);
        glGetIntegerv_(GL_VIEWPORT, m_StateBackup.viewport);
        glGetIntegerv_(GL_SCISSOR_BOX, m_StateBackup.scissorBox);
        glGetIntegerv_(GL_BLEND_SRC_RGB, &m_StateBackup.blendSrcRgb);
        glGetIntegerv_(GL_BLEND_DST_RGB, &m_StateBackup.blendDstRgb);
        glGetIntegerv_(GL_BLEND_SRC_ALPHA, &m_StateBackup.blendSrcAlpha);
        glGetIntegerv_(GL_BLEND_DST_ALPHA, &m_StateBackup.blendDstAlpha);
        glGetIntegerv_(GL_BLEND_EQUATION_RGB, &m_StateBackup.blendEquationRgb);
        glGetIntegerv_(GL_BLEND_EQUATION_ALPHA, &m_StateBackup.blendEquationAlpha);
    }

    if (glIsEnabled_) {
        m_StateBackup.enableBlend = glIsEnabled_(GL_BLEND);
        m_StateBackup.enableCullFace = glIsEnabled_(GL_CULL_FACE);
        m_StateBackup.enableDepthTest = glIsEnabled_(GL_DEPTH_TEST);
        m_StateBackup.enableScissorTest = glIsEnabled_(GL_SCISSOR_TEST);
    }
}

void ForgeBackend_OpenGL::RestoreGLState() {
    if (!m_GLLoaded) return;

    if (glUseProgram_) glUseProgram_(m_StateBackup.program);
    if (glBindVertexArray_) glBindVertexArray_(m_StateBackup.vertexArray);
    if (glBindBuffer_) {
        glBindBuffer_(GL_ARRAY_BUFFER, m_StateBackup.arrayBuffer);
        glBindBuffer_(GL_ELEMENT_ARRAY_BUFFER, m_StateBackup.elementArrayBuffer);
        glBindBuffer_(GL_UNIFORM_BUFFER, m_StateBackup.uniformBuffer);
    }
    if (glActiveTexture_) glActiveTexture_(m_StateBackup.activeTexture);
    if (glBindTexture_) glBindTexture_(GL_TEXTURE_2D, m_StateBackup.texture2D);

    if (glBlendEquationSeparate_) {
        glBlendEquationSeparate_(m_StateBackup.blendEquationRgb, m_StateBackup.blendEquationAlpha);
    }

    if (glBlendFuncSeparate_) {
        glBlendFuncSeparate_(m_StateBackup.blendSrcRgb, m_StateBackup.blendDstRgb,
                             m_StateBackup.blendSrcAlpha, m_StateBackup.blendDstAlpha);
    }

    if (m_StateBackup.enableBlend) { if (glEnable_) glEnable_(GL_BLEND); } else { if (glDisable_) glDisable_(GL_BLEND); }
    if (m_StateBackup.enableCullFace) { if (glEnable_) glEnable_(GL_CULL_FACE); } else { if (glDisable_) glDisable_(GL_CULL_FACE); }
    if (m_StateBackup.enableDepthTest) { if (glEnable_) glEnable_(GL_DEPTH_TEST); } else { if (glDisable_) glDisable_(GL_DEPTH_TEST); }
    if (m_StateBackup.enableScissorTest) { if (glEnable_) glEnable_(GL_SCISSOR_TEST); } else { if (glDisable_) glDisable_(GL_SCISSOR_TEST); }

    if (glViewport_) {
        glViewport_(m_StateBackup.viewport[0], m_StateBackup.viewport[1],
                    m_StateBackup.viewport[2], m_StateBackup.viewport[3]);
    }
    if (glScissor_) {
        glScissor_(m_StateBackup.scissorBox[0], m_StateBackup.scissorBox[1],
                   m_StateBackup.scissorBox[2], m_StateBackup.scissorBox[3]);
    }
}

uint32_t ForgeBackend_OpenGL::CompileShader(uint32_t type, const char* source) {
    if (!m_GLLoaded || !source) return 0;
    GLuint shader = glCreateShader_(type);
    glShaderSource_(shader, 1, &source, nullptr);
    glCompileShader_(shader);

    GLint success = 0;
    glGetShaderiv_(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        char infoLog[1024];
        glGetShaderInfoLog_(shader, sizeof(infoLog), nullptr, infoLog);
        printf("[ForgeUI OpenGL Error] Shader compilation failed:\n%s\n", infoLog);
        glDeleteShader_(shader);
        return 0;
    }
    return shader;
}

uint32_t ForgeBackend_OpenGL::LinkProgram(uint32_t vs, uint32_t fs) {
    if (!m_GLLoaded || !vs || !fs) return 0;
    GLuint program = glCreateProgram_();
    glAttachShader_(program, vs);
    glAttachShader_(program, fs);
    glLinkProgram_(program);

    GLint success = 0;
    glGetProgramiv_(program, GL_LINK_STATUS, &success);
    if (!success) {
        char infoLog[1024];
        glGetProgramInfoLog_(program, sizeof(infoLog), nullptr, infoLog);
        printf("[ForgeUI OpenGL Error] Program link failed:\n%s\n", infoLog);
        glDeleteProgram_(program);
        return 0;
    }
    return program;
}

bool ForgeBackend_OpenGL::CreatePipelineShaders() {
    if (!LoadGLFunctions()) {
        return true;
    }

    for (size_t i = 0; i < static_cast<size_t>(ForgePipelineType::Count); ++i) {
        ForgePipelineType type = static_cast<ForgePipelineType>(i);
        ForgeShaderSource src = ForgePipelines::GetShaderSource(type, m_ShaderProfile);

        GLuint vs = CompileShader(GL_VERTEX_SHADER, src.vertexSource);
        GLuint fs = CompileShader(GL_FRAGMENT_SHADER, src.fragmentSource);

        if (!vs || !fs) {
            if (vs) glDeleteShader_(vs);
            if (fs) glDeleteShader_(fs);
            return false;
        }

        GLuint program = LinkProgram(vs, fs);
        glDeleteShader_(vs);
        glDeleteShader_(fs);

        if (!program) return false;

        m_Programs[i] = program;
        m_LocProj[i] = glGetUniformLocation_(program, "u_Proj");
        m_LocTexture[i] = glGetUniformLocation_(program, "u_Texture");
        m_LocPxRange[i] = glGetUniformLocation_(program, "u_PxRange");
        m_LocAtlasInvSize[i] = glGetUniformLocation_(program, "u_AtlasInvSize");

        if (glGetUniformBlockIndex_ && glUniformBlockBinding_) {
            GLuint blockIdx = glGetUniformBlockIndex_(program, "ClipBlock");
            if (blockIdx != GL_INVALID_INDEX) {
                glUniformBlockBinding_(program, blockIdx, 0);
            }
        }
    }

    glGenVertexArrays_(1, &m_VAO);
    glGenBuffers_(1, &m_VBO);
    glGenBuffers_(1, &m_IBO);
    glGenBuffers_(1, &m_ClipUBO);

    glBindBuffer_(GL_UNIFORM_BUFFER, m_ClipUBO);
    glBufferData_(GL_UNIFORM_BUFFER, FORGE_MAX_CLIP_RECTS_PER_BATCH * sizeof(ForgeVec4), nullptr, GL_STREAM_DRAW);
    glBindBuffer_(GL_UNIFORM_BUFFER, 0);

    glBindVertexArray_(m_VAO);
    glBindBuffer_(GL_ARRAY_BUFFER, m_VBO);
    glBindBuffer_(GL_ELEMENT_ARRAY_BUFFER, m_IBO);

    glEnableVertexAttribArray_(0);
    glEnableVertexAttribArray_(1);
    glEnableVertexAttribArray_(2);
    glEnableVertexAttribArray_(3);
    glEnableVertexAttribArray_(4);
    glEnableVertexAttribArray_(5);
    BindMeshAttributePointers(0);

    glBindVertexArray_(0);
    glBindBuffer_(GL_ARRAY_BUFFER, 0);
    glBindBuffer_(GL_ELEMENT_ARRAY_BUFFER, 0);

    // Optional persistent GPU-resident scene buffer + AnimBlock UBO (GL 3.3 / GLES 3.00 core)
    if (glDrawArraysInstanced_ && glVertexAttribDivisor_) {
        ForgeShaderSource sceneSrc = ForgePipelines::GetSceneShaderSource(m_ShaderProfile);
        GLuint svs = CompileShader(GL_VERTEX_SHADER, sceneSrc.vertexSource);
        GLuint sfs = CompileShader(GL_FRAGMENT_SHADER, sceneSrc.fragmentSource);
        if (svs && sfs) {
            m_SceneProgram = LinkProgram(svs, sfs);
        }
        if (svs) glDeleteShader_(svs);
        if (sfs) glDeleteShader_(sfs);

        if (m_SceneProgram) {
            m_SceneLocProj = glGetUniformLocation_(m_SceneProgram, "u_Proj");
            m_SceneLocTime = glGetUniformLocation_(m_SceneProgram, "u_Time");
            if (glGetUniformBlockIndex_ && glUniformBlockBinding_) {
                GLuint clipIdx = glGetUniformBlockIndex_(m_SceneProgram, "ClipBlock");
                if (clipIdx != GL_INVALID_INDEX) glUniformBlockBinding_(m_SceneProgram, clipIdx, 0);
                GLuint animIdx = glGetUniformBlockIndex_(m_SceneProgram, "AnimBlock");
                if (animIdx != GL_INVALID_INDEX) glUniformBlockBinding_(m_SceneProgram, animIdx, 1);
            }

            glGenVertexArrays_(1, &m_SceneVAO);
            glGenBuffers_(1, &m_SceneVBO);
            glGenBuffers_(1, &m_AnimUBO);

            glBindBuffer_(GL_UNIFORM_BUFFER, m_AnimUBO);
            glBufferData_(GL_UNIFORM_BUFFER, static_cast<GLsizeiptr>(FORGE_MAX_GPU_ANIMS * sizeof(ForgeGpuAnimSlot)), nullptr, GL_DYNAMIC_DRAW);
            glBindBuffer_(GL_UNIFORM_BUFFER, 0);

            glBindVertexArray_(m_SceneVAO);
            glBindBuffer_(GL_ARRAY_BUFFER, m_SceneVBO);
            const GLsizei pStride = static_cast<GLsizei>(sizeof(ForgeGpuPrimitive));

            glEnableVertexAttribArray_(0);
            glVertexAttribPointer_(0, 4, GL_FLOAT, GL_FALSE, pStride, (void*)offsetof(ForgeGpuPrimitive, x));
            glVertexAttribDivisor_(0, 1);

            glEnableVertexAttribArray_(1);
            glVertexAttribIPointer_(1, 1, GL_UNSIGNED_INT, pStride, (void*)offsetof(ForgeGpuPrimitive, colorRGBA));
            glVertexAttribDivisor_(1, 1);

            glEnableVertexAttribArray_(2);
            glVertexAttribIPointer_(2, 1, GL_UNSIGNED_INT, pStride, (void*)offsetof(ForgeGpuPrimitive, borderRGBAndClip));
            glVertexAttribDivisor_(2, 1);

            glEnableVertexAttribArray_(3);
            glVertexAttribIPointer_(3, 1, GL_UNSIGNED_INT, pStride, (void*)offsetof(ForgeGpuPrimitive, shapePacked));
            glVertexAttribDivisor_(3, 1);

            glEnableVertexAttribArray_(4);
            glVertexAttribIPointer_(4, 1, GL_UNSIGNED_INT, pStride, (void*)offsetof(ForgeGpuPrimitive, animAndAux));
            glVertexAttribDivisor_(4, 1);

            glBindVertexArray_(0);
            glBindBuffer_(GL_ARRAY_BUFFER, 0);
        }
    }

    return true;
}

void ForgeBackend_OpenGL::DestroyPipelineShaders() {
    if (!m_GLLoaded) return;

    for (size_t i = 0; i < static_cast<size_t>(ForgePipelineType::Count); ++i) {
        if (m_Programs[i]) {
            glDeleteProgram_(m_Programs[i]);
            m_Programs[i] = 0;
        }
    }

    if (m_SceneProgram) { glDeleteProgram_(m_SceneProgram); m_SceneProgram = 0; }
    if (m_SceneVAO) { glDeleteVertexArrays_(1, &m_SceneVAO); m_SceneVAO = 0; }
    if (m_SceneVBO) { glDeleteBuffers_(1, &m_SceneVBO); m_SceneVBO = 0; }
    if (m_AnimUBO) { glDeleteBuffers_(1, &m_AnimUBO); m_AnimUBO = 0; }
    m_SceneCapacity = 0;

    if (m_VAO) { glDeleteVertexArrays_(1, &m_VAO); m_VAO = 0; }
    if (m_VBO) { glDeleteBuffers_(1, &m_VBO); m_VBO = 0; }
    if (m_IBO) { glDeleteBuffers_(1, &m_IBO); m_IBO = 0; }
    if (m_ClipUBO) { glDeleteBuffers_(1, &m_ClipUBO); m_ClipUBO = 0; }
    m_VBOSize = 0;
    m_IBOSize = 0;
}

bool ForgeBackend_OpenGL::Initialize() {
    return CreatePipelineShaders();
}

void ForgeBackend_OpenGL::Shutdown() {
    DestroyPipelineShaders();
}

void ForgeBackend_OpenGL::BeginFrame(uint32_t displayWidth, uint32_t displayHeight) {
    m_DisplayWidth = displayWidth;
    m_DisplayHeight = displayHeight;
}

void ForgeBackend_OpenGL::RenderDrawList(const ForgeDrawList* drawList) {
    if (!drawList || drawList->GetCommandCount() == 0 || !m_GLLoaded) {
        return;
    }

    uint32_t vertexCount = drawList->GetVertexCount();
    uint32_t indexCount = drawList->GetIndexCount();
    if (vertexCount == 0 || indexCount == 0) return;

    m_Stats.drawCallCount = 0;
    m_Stats.vertexCount = vertexCount;
    m_Stats.indexCount = indexCount;

    BackupGLState();

    size_t vboBytes = static_cast<size_t>(vertexCount) * sizeof(ForgeDrawVertex);
    size_t iboBytes = static_cast<size_t>(indexCount) * sizeof(uint16_t);

    glBindVertexArray_(m_VAO);

    // Stream-draw buffer orphaning avoids implicit driver synchronization stalls on back-to-back frames.
    glBindBuffer_(GL_ARRAY_BUFFER, m_VBO);
    if (vboBytes > m_VBOSize) {
        m_VBOSize = static_cast<uint32_t>(vboBytes + 32768);
    }
    glBufferData_(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vboBytes), drawList->GetVertices(), GL_STREAM_DRAW);
    m_Stats.vboBytes = static_cast<uint32_t>(vboBytes);
    m_Stats.vboCapacity = m_VBOSize;

    glBindBuffer_(GL_ELEMENT_ARRAY_BUFFER, m_IBO);
    if (iboBytes > m_IBOSize) {
        m_IBOSize = static_cast<uint32_t>(iboBytes + 16384);
    }
    glBufferData_(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(iboBytes), drawList->GetIndices(), GL_STREAM_DRAW);
    m_Stats.iboBytes = static_cast<uint32_t>(iboBytes);
    m_Stats.iboCapacity = m_IBOSize;

    float scaleX = (m_ScaleX > 0.0f) ? m_ScaleX : 1.0f;
    float scaleY = (m_ScaleY > 0.0f) ? m_ScaleY : 1.0f;

    float L = 0.0f;
    float R = static_cast<float>(m_DisplayWidth) / scaleX;
    float T = 0.0f;
    float B = static_cast<float>(m_DisplayHeight) / scaleY;
    float orthoProj[4][4] = {
        { 2.0f / (R - L),    0.0f,              0.0f,  0.0f },
        { 0.0f,              2.0f / (T - B),    0.0f,  0.0f },
        { 0.0f,              0.0f,             -1.0f,  0.0f },
        { (R + L) / (L - R), (T + B) / (B - T), 0.0f,  1.0f },
    };

    if (glViewport_) {
        glViewport_(0, 0, static_cast<GLsizei>(m_DisplayWidth), static_cast<GLsizei>(m_DisplayHeight));
    }

    if (m_AutoClear && glClearColor_ && glClear_) {
        glClearColor_(m_ClearColor.r, m_ClearColor.g, m_ClearColor.b, m_ClearColor.a);
        glClear_(GL_COLOR_BUFFER_BIT);
    }

    glEnable_(GL_BLEND);
    glBlendFunc_(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable_(GL_CULL_FACE);
    glDisable_(GL_DEPTH_TEST);
    glDisable_(GL_SCISSOR_TEST);

    if (glBindBufferBase_ && m_ClipUBO) {
        glBindBufferBase_(GL_UNIFORM_BUFFER, 0, m_ClipUBO);
    }

    const ForgeVec4* clipRects = drawList->GetClipRects();
    const uint32_t totalClips = drawList->GetClipRectCount();
    uint32_t uploadedClipBase = 0xFFFFFFFFu;
    uint32_t uploadedClipCount = 0;

    uint32_t currentProgram = 0;
    uint32_t uploadedUniformMask = 0;
    uint64_t currentTexture = static_cast<uint64_t>(-1);

    const uint32_t cmdCount = drawList->GetCommandCount();
    const ForgeDrawCmd* cmds = drawList->GetCommands();
    bool reboundVertexAttribs = false;

    for (uint32_t i = 0; i < cmdCount; ++i) {
        const ForgeDrawCmd& cmd = cmds[i];
        if (cmd.reserved != 0) {
            drawList->InvokeCallback(cmd);
            currentProgram = 0;
            uploadedUniformMask = 0;
            currentTexture = static_cast<uint64_t>(-1);
            glBindVertexArray_(m_VAO);
            continue;
        }
        if (cmd.elemCount == 0) continue;

        uint32_t pipeIdx = static_cast<uint32_t>(cmd.pipeline);
        if (pipeIdx >= static_cast<uint32_t>(ForgePipelineType::Count)) continue;

        uint32_t prog = m_Programs[pipeIdx];
        if (prog != currentProgram) {
            glUseProgram_(prog);
            currentProgram = prog;
            const uint32_t bit = 1u << pipeIdx;
            if ((uploadedUniformMask & bit) == 0u) {
                uploadedUniformMask |= bit;
                if (m_LocProj[pipeIdx] != -1) {
                    glUniformMatrix4fv_(m_LocProj[pipeIdx], 1, GL_FALSE, &orthoProj[0][0]);
                }
                if (m_LocTexture[pipeIdx] != -1) {
                    glUniform1i_(m_LocTexture[pipeIdx], 0);
                }
                if (m_LocPxRange[pipeIdx] != -1) {
                    glUniform1f_(m_LocPxRange[pipeIdx], m_PxRange);
                }
                if (m_LocAtlasInvSize[pipeIdx] != -1 && glUniform2f_) {
                    glUniform2f_(m_LocAtlasInvSize[pipeIdx], m_AtlasInvSize, m_AtlasInvSize);
                }
            }
        }

        if (m_ClipUBO && clipRects && cmd.clipCount > 1) {
            if (cmd.clipBase != uploadedClipBase || cmd.clipCount != uploadedClipCount) {
                uint32_t count = cmd.clipCount;
                if (count > FORGE_MAX_CLIP_RECTS_PER_BATCH) count = FORGE_MAX_CLIP_RECTS_PER_BATCH;
                if (cmd.clipBase + count <= totalClips) {
                    glBindBuffer_(GL_UNIFORM_BUFFER, m_ClipUBO);
                    glBufferSubData_(GL_UNIFORM_BUFFER, 0, static_cast<GLsizeiptr>(count * sizeof(ForgeVec4)), clipRects + cmd.clipBase);
                    uploadedClipBase = cmd.clipBase;
                    uploadedClipCount = count;
                }
            }
        }

        if (cmd.textureHandle != 0 && cmd.textureHandle != currentTexture) {
            if (glActiveTexture_) glActiveTexture_(GL_TEXTURE0);
            if (glBindTexture_) glBindTexture_(GL_TEXTURE_2D, static_cast<GLuint>(cmd.textureHandle));
            currentTexture = cmd.textureHandle;
        }

        const void* indexOffsetPtr = reinterpret_cast<const void*>(static_cast<uintptr_t>(cmd.elemOffset) * sizeof(uint16_t));
        if (m_UseBaseVertexDraw) {
            glDrawElementsBaseVertex_(GL_TRIANGLES, static_cast<GLsizei>(cmd.elemCount), GL_UNSIGNED_SHORT, indexOffsetPtr, static_cast<GLint>(cmd.baseVertex));
        } else if (glDrawElements_) {
            if (cmd.baseVertex != 0) {
                BindMeshAttributePointers(static_cast<size_t>(cmd.baseVertex) * sizeof(ForgeDrawVertex));
                reboundVertexAttribs = true;
            } else if (reboundVertexAttribs) {
                BindMeshAttributePointers(0);
                reboundVertexAttribs = false;
            }
            glDrawElements_(GL_TRIANGLES, static_cast<GLsizei>(cmd.elemCount), GL_UNSIGNED_SHORT, indexOffsetPtr);
        }
        m_Stats.drawCallCount++;
    }

    if (reboundVertexAttribs) BindMeshAttributePointers(0);
    glBindVertexArray_(0);
    glUseProgram_(0);

    RestoreGLState();
}

void ForgeBackend_OpenGL::EndFrame() {}

void ForgeBackend_OpenGL::SyncSceneBuffer(const ForgeGpuPrimitive* data, uint32_t count,
                                          const ForgeDirtyRange* dirtyRanges, uint32_t rangeCount) {
    m_Stats.sceneUploadBytes = 0;
    if (!m_GLLoaded || !m_SceneVBO || !data || count == 0) return;

    glBindBuffer_(GL_ARRAY_BUFFER, m_SceneVBO);
    if (count > m_SceneCapacity) {
        m_SceneCapacity = count + 256u;
        glBufferData_(GL_ARRAY_BUFFER,
                      static_cast<GLsizeiptr>(m_SceneCapacity) * static_cast<GLsizeiptr>(sizeof(ForgeGpuPrimitive)),
                      nullptr, GL_DYNAMIC_DRAW);
        const GLsizeiptr fullBytes = static_cast<GLsizeiptr>(count) * static_cast<GLsizeiptr>(sizeof(ForgeGpuPrimitive));
        glBufferSubData_(GL_ARRAY_BUFFER, 0, fullBytes, data);
        m_Stats.sceneUploadBytes = static_cast<uint32_t>(fullBytes);
    } else if (dirtyRanges && rangeCount > 0) {
        for (uint32_t i = 0; i < rangeCount; ++i) {
            uint32_t first = dirtyRanges[i].first;
            uint32_t cnt = dirtyRanges[i].count;
            if (first >= count) continue;
            if (first + cnt > count) cnt = count - first;
            const GLintptr off = static_cast<GLintptr>(first) * static_cast<GLintptr>(sizeof(ForgeGpuPrimitive));
            const GLsizeiptr sz = static_cast<GLsizeiptr>(cnt) * static_cast<GLsizeiptr>(sizeof(ForgeGpuPrimitive));
            glBufferSubData_(GL_ARRAY_BUFFER, off, sz, data + first);
            m_Stats.sceneUploadBytes += static_cast<uint32_t>(sz);
        }
    }
    glBindBuffer_(GL_ARRAY_BUFFER, 0);
}

void ForgeBackend_OpenGL::SyncGpuAnimSlots(const void* slots, uint32_t slotCount) {
    if (!m_GLLoaded || !m_AnimUBO || !slots || slotCount == 0) return;
    uint32_t n = slotCount > FORGE_MAX_GPU_ANIMS ? FORGE_MAX_GPU_ANIMS : slotCount;
    glBindBuffer_(GL_UNIFORM_BUFFER, m_AnimUBO);
    glBufferSubData_(GL_UNIFORM_BUFFER, 0, static_cast<GLsizeiptr>(n * sizeof(ForgeGpuAnimSlot)), slots);
    glBindBuffer_(GL_UNIFORM_BUFFER, 0);
}

void ForgeBackend_OpenGL::RenderSceneBuffer(uint32_t count) {
    if (!m_GLLoaded || !m_SceneProgram || !m_SceneVAO || !glDrawArraysInstanced_ || count == 0) return;

    BackupGLState();

    float scaleX = (m_ScaleX > 0.0f) ? m_ScaleX : 1.0f;
    float scaleY = (m_ScaleY > 0.0f) ? m_ScaleY : 1.0f;
    float L = 0.0f;
    float R = static_cast<float>(m_DisplayWidth) / scaleX;
    float T = 0.0f;
    float B = static_cast<float>(m_DisplayHeight) / scaleY;
    float orthoProj[4][4] = {
        { 2.0f / (R - L),    0.0f,              0.0f,  0.0f },
        { 0.0f,              2.0f / (T - B),    0.0f,  0.0f },
        { 0.0f,              0.0f,             -1.0f,  0.0f },
        { (R + L) / (L - R), (T + B) / (B - T), 0.0f,  1.0f },
    };

    if (glViewport_) {
        glViewport_(0, 0, static_cast<GLsizei>(m_DisplayWidth), static_cast<GLsizei>(m_DisplayHeight));
    }
    if (m_AutoClear && glClearColor_ && glClear_) {
        glClearColor_(m_ClearColor.r, m_ClearColor.g, m_ClearColor.b, m_ClearColor.a);
        glClear_(GL_COLOR_BUFFER_BIT);
    }

    glEnable_(GL_BLEND);
    glBlendFunc_(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable_(GL_CULL_FACE);
    glDisable_(GL_DEPTH_TEST);
    glDisable_(GL_SCISSOR_TEST);

    if (glBindBufferBase_) {
        if (m_ClipUBO) glBindBufferBase_(GL_UNIFORM_BUFFER, 0, m_ClipUBO);
        if (m_AnimUBO) glBindBufferBase_(GL_UNIFORM_BUFFER, 1, m_AnimUBO);
    }

    glUseProgram_(m_SceneProgram);
    if (m_SceneLocProj != -1) {
        glUniformMatrix4fv_(m_SceneLocProj, 1, GL_FALSE, &orthoProj[0][0]);
    }
    if (m_SceneLocTime != -1) {
        glUniform1f_(m_SceneLocTime, m_GpuTime);
    }

    glBindVertexArray_(m_SceneVAO);
    glDrawArraysInstanced_(GL_TRIANGLE_STRIP, 0, 4, static_cast<GLsizei>(count));
    m_Stats.drawCallCount = 1;
    m_Stats.vertexCount = count * 4;
    m_Stats.indexCount = 0;

    glBindVertexArray_(0);
    glUseProgram_(0);
    RestoreGLState();
}

uint64_t ForgeBackend_OpenGL::CreateTexture(uint32_t width, uint32_t height, const uint8_t* pixels, bool isRGBA) {
    if (!LoadGLFunctions() || !glGenTextures_ || !glBindTexture_ || !glTexParameteri_ || !glTexImage2D_) return 0;

    GLuint tex = 0;
    glGenTextures_(1, &tex);
    glBindTexture_(GL_TEXTURE_2D, tex);

    if (glPixelStorei_) glPixelStorei_(GL_UNPACK_ALIGNMENT, 1);

    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    GLenum format = isRGBA ? GL_RGBA : GL_RGB;
    glTexImage2D_(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, pixels);
    glBindTexture_(GL_TEXTURE_2D, 0);

    return static_cast<uint64_t>(tex);
}

void ForgeBackend_OpenGL::UpdateTexture(uint64_t handle, uint32_t x, uint32_t y, uint32_t width, uint32_t height, const uint8_t* pixels) {
    if (!handle || !pixels || !glBindTexture_ || !glTexSubImage2D_) return;
    glBindTexture_(GL_TEXTURE_2D, static_cast<GLuint>(handle));
    if (glPixelStorei_) glPixelStorei_(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D_(GL_TEXTURE_2D, 0, x, y, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glBindTexture_(GL_TEXTURE_2D, 0);
}

void ForgeBackend_OpenGL::DestroyTexture(uint64_t handle) {
    if (handle && glDeleteTextures_) {
        GLuint tex = static_cast<GLuint>(handle);
        glDeleteTextures_(1, &tex);
    }
}

}
