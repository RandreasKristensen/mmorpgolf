#pragma once

// OpenGL 3.3 entry points beyond GL 1.1, loaded once through SDL after the
// context exists. OpenGL itself is global state, so this function table is the
// one allowed global in the codebase; nothing else may add globals.
//
// To use another GL function: add it to MMORPGOLF_GL_FUNCTIONS and add the
// matching #define below.

#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <SDL3/SDL_opengl_glext.h>

#define MMORPGOLF_GL_FUNCTIONS(X)                                      \
    X(PFNGLACTIVETEXTUREPROC, glActiveTexture)                      \
    X(PFNGLATTACHSHADERPROC, glAttachShader)                        \
    X(PFNGLBEGINCONDITIONALRENDERPROC, glBeginConditionalRender)    \
    X(PFNGLBEGINQUERYPROC, glBeginQuery)                            \
    X(PFNGLBEGINTRANSFORMFEEDBACKPROC, glBeginTransformFeedback)    \
    X(PFNGLBINDBUFFERPROC, glBindBuffer)                            \
    X(PFNGLBINDBUFFERBASEPROC, glBindBufferBase)                    \
    X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer)                  \
    X(PFNGLBINDRENDERBUFFERPROC, glBindRenderbuffer)                \
    X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray)                  \
    X(PFNGLBLENDEQUATIONPROC, glBlendEquation)                      \
    X(PFNGLBLENDFUNCSEPARATEPROC, glBlendFuncSeparate)              \
    X(PFNGLBLITFRAMEBUFFERPROC, glBlitFramebuffer)                  \
    X(PFNGLBUFFERDATAPROC, glBufferData)                            \
    X(PFNGLBUFFERSUBDATAPROC, glBufferSubData)                      \
    X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus)    \
    X(PFNGLCLIENTWAITSYNCPROC, glClientWaitSync)                    \
    X(PFNGLCLEARBUFFERFVPROC, glClearBufferfv)                          X(PFNGLCOMPILESHADERPROC, glCompileShader)                      \
    X(PFNGLCREATEPROGRAMPROC, glCreateProgram)                      \
    X(PFNGLCREATESHADERPROC, glCreateShader)                        \
    X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers)                      \
    X(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers)            \
    X(PFNGLDELETEPROGRAMPROC, glDeleteProgram)                      \
    X(PFNGLDELETEQUERIESPROC, glDeleteQueries)                      \
    X(PFNGLDELETERENDERBUFFERSPROC, glDeleteRenderbuffers)          \
    X(PFNGLDELETESHADERPROC, glDeleteShader)                        \
    X(PFNGLDELETESYNCPROC, glDeleteSync)                            \
    X(PFNGLDELETEVERTEXARRAYSPROC, glDeleteVertexArrays)            \
    X(PFNGLDRAWARRAYSINSTANCEDPROC, glDrawArraysInstanced)              X(PFNGLDRAWBUFFERSPROC, glDrawBuffers)                          \
    X(PFNGLDRAWELEMENTSINSTANCEDPROC, glDrawElementsInstanced)      \
    X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray)  \
    X(PFNGLGETQUERYIVPROC, glGetQueryiv)                            \
    X(PFNGLQUERYCOUNTERPROC, glQueryCounter)                        \
    X(PFNGLENDCONDITIONALRENDERPROC, glEndConditionalRender)        \
    X(PFNGLENDQUERYPROC, glEndQuery)                                \
    X(PFNGLENDTRANSFORMFEEDBACKPROC, glEndTransformFeedback)        \
    X(PFNGLFENCESYNCPROC, glFenceSync)                              \
    X(PFNGLFRAMEBUFFERRENDERBUFFERPROC, glFramebufferRenderbuffer)  \
    X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D)            X(PFNGLFRAMEBUFFERTEXTURELAYERPROC, glFramebufferTextureLayer)  \
    X(PFNGLGENBUFFERSPROC, glGenBuffers)                            \
    X(PFNGLGENERATEMIPMAPPROC, glGenerateMipmap)                    \
    X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers)                  \
    X(PFNGLGENQUERIESPROC, glGenQueries)                            \
    X(PFNGLGENRENDERBUFFERSPROC, glGenRenderbuffers)                \
    X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays)                  \
    X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog)              \
    X(PFNGLGETPROGRAMIVPROC, glGetProgramiv)                        \
    X(PFNGLGETQUERYOBJECTUI64VPROC, glGetQueryObjectui64v)          \
    X(PFNGLGETQUERYOBJECTUIVPROC, glGetQueryObjectuiv)              \
    X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog)                \
    X(PFNGLGETSHADERIVPROC, glGetShaderiv)                          \
    X(PFNGLGETUNIFORMBLOCKINDEXPROC, glGetUniformBlockIndex)        \
    X(PFNGLGETUNIFORMIVPROC, glGetUniformiv)                        \
    X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation)            \
    X(PFNGLISPROGRAMPROC, glIsProgram)                              \
    X(PFNGLLINKPROGRAMPROC, glLinkProgram)                          \
    X(PFNGLMAPBUFFERRANGEPROC, glMapBufferRange)                    \
    X(PFNGLRENDERBUFFERSTORAGEPROC, glRenderbufferStorage)          \
    X(PFNGLSHADERSOURCEPROC, glShaderSource)                        \
    X(PFNGLSTENCILOPSEPARATEPROC, glStencilOpSeparate)              \
    X(PFNGLTEXIMAGE3DPROC, glTexImage3D)                            \
    X(PFNGLTEXSUBIMAGE3DPROC, glTexSubImage3D)                      \
    X(PFNGLTRANSFORMFEEDBACKVARYINGSPROC, glTransformFeedbackVaryings) \
    X(PFNGLUNIFORM1FPROC, glUniform1f)                              \
    X(PFNGLUNIFORM1IPROC, glUniform1i)                              \
    X(PFNGLUNIFORM2FVPROC, glUniform2fv)                            \
    X(PFNGLUNIFORM3FVPROC, glUniform3fv)                            \
    X(PFNGLUNIFORM4FVPROC, glUniform4fv)                            \
    X(PFNGLUNIFORMBLOCKBINDINGPROC, glUniformBlockBinding)          \
    X(PFNGLUNIFORMMATRIX4FVPROC, glUniformMatrix4fv)                \
    X(PFNGLUNMAPBUFFERPROC, glUnmapBuffer)                          \
    X(PFNGLUSEPROGRAMPROC, glUseProgram)                            \
    X(PFNGLVERTEXATTRIB3FPROC, glVertexAttrib3f)                    \
    X(PFNGLVERTEXATTRIBDIVISORPROC, glVertexAttribDivisor)          \
    X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer)

#define MMORPGOLF_DECLARE_GL_FUNCTION(type, name) extern type mmorpgolf_##name;
MMORPGOLF_GL_FUNCTIONS(MMORPGOLF_DECLARE_GL_FUNCTION)
#undef MMORPGOLF_DECLARE_GL_FUNCTION

// Logs every missing entry point; false if any is missing.
bool load_gl_functions();

#define glActiveTexture mmorpgolf_glActiveTexture
#define glAttachShader mmorpgolf_glAttachShader
#define glBeginConditionalRender mmorpgolf_glBeginConditionalRender
#define glBeginQuery mmorpgolf_glBeginQuery
#define glBeginTransformFeedback mmorpgolf_glBeginTransformFeedback
#define glBindBuffer mmorpgolf_glBindBuffer
#define glBindBufferBase mmorpgolf_glBindBufferBase
#define glBindFramebuffer mmorpgolf_glBindFramebuffer
#define glBindRenderbuffer mmorpgolf_glBindRenderbuffer
#define glBindVertexArray mmorpgolf_glBindVertexArray
#define glBlendEquation mmorpgolf_glBlendEquation
#define glBlendFuncSeparate mmorpgolf_glBlendFuncSeparate
#define glBlitFramebuffer mmorpgolf_glBlitFramebuffer
#define glBufferData mmorpgolf_glBufferData
#define glBufferSubData mmorpgolf_glBufferSubData
#define glCheckFramebufferStatus mmorpgolf_glCheckFramebufferStatus
#define glClientWaitSync mmorpgolf_glClientWaitSync
#define glClearBufferfv mmorpgolf_glClearBufferfv
#define glCompileShader mmorpgolf_glCompileShader
#define glCreateProgram mmorpgolf_glCreateProgram
#define glCreateShader mmorpgolf_glCreateShader
#define glDeleteBuffers mmorpgolf_glDeleteBuffers
#define glDeleteFramebuffers mmorpgolf_glDeleteFramebuffers
#define glDeleteProgram mmorpgolf_glDeleteProgram
#define glDeleteQueries mmorpgolf_glDeleteQueries
#define glDeleteRenderbuffers mmorpgolf_glDeleteRenderbuffers
#define glDeleteShader mmorpgolf_glDeleteShader
#define glDeleteSync mmorpgolf_glDeleteSync
#define glDeleteVertexArrays mmorpgolf_glDeleteVertexArrays
#define glDrawArraysInstanced mmorpgolf_glDrawArraysInstanced
#define glDrawBuffers mmorpgolf_glDrawBuffers
#define glDrawElementsInstanced mmorpgolf_glDrawElementsInstanced
#define glEnableVertexAttribArray mmorpgolf_glEnableVertexAttribArray
#define glGetQueryiv mmorpgolf_glGetQueryiv
#define glQueryCounter mmorpgolf_glQueryCounter
#define glEndConditionalRender mmorpgolf_glEndConditionalRender
#define glEndQuery mmorpgolf_glEndQuery
#define glEndTransformFeedback mmorpgolf_glEndTransformFeedback
#define glFenceSync mmorpgolf_glFenceSync
#define glFramebufferRenderbuffer mmorpgolf_glFramebufferRenderbuffer
#define glFramebufferTexture2D mmorpgolf_glFramebufferTexture2D
#define glFramebufferTextureLayer mmorpgolf_glFramebufferTextureLayer
#define glGenBuffers mmorpgolf_glGenBuffers
#define glGenerateMipmap mmorpgolf_glGenerateMipmap
#define glGenFramebuffers mmorpgolf_glGenFramebuffers
#define glGenQueries mmorpgolf_glGenQueries
#define glGenRenderbuffers mmorpgolf_glGenRenderbuffers
#define glGenVertexArrays mmorpgolf_glGenVertexArrays
#define glGetProgramInfoLog mmorpgolf_glGetProgramInfoLog
#define glGetProgramiv mmorpgolf_glGetProgramiv
#define glGetQueryObjectui64v mmorpgolf_glGetQueryObjectui64v
#define glGetQueryObjectuiv mmorpgolf_glGetQueryObjectuiv
#define glGetShaderInfoLog mmorpgolf_glGetShaderInfoLog
#define glGetShaderiv mmorpgolf_glGetShaderiv
#define glGetUniformBlockIndex mmorpgolf_glGetUniformBlockIndex
#define glGetUniformiv mmorpgolf_glGetUniformiv
#define glGetUniformLocation mmorpgolf_glGetUniformLocation
#define glIsProgram mmorpgolf_glIsProgram
#define glLinkProgram mmorpgolf_glLinkProgram
#define glMapBufferRange mmorpgolf_glMapBufferRange
#define glRenderbufferStorage mmorpgolf_glRenderbufferStorage
#define glShaderSource mmorpgolf_glShaderSource
#define glStencilOpSeparate mmorpgolf_glStencilOpSeparate
#define glTexImage3D mmorpgolf_glTexImage3D
#define glTexSubImage3D mmorpgolf_glTexSubImage3D
#define glTransformFeedbackVaryings mmorpgolf_glTransformFeedbackVaryings
#define glUniform1f mmorpgolf_glUniform1f
#define glUniform1i mmorpgolf_glUniform1i
#define glUniform2fv mmorpgolf_glUniform2fv
#define glUniform3fv mmorpgolf_glUniform3fv
#define glUniform4fv mmorpgolf_glUniform4fv
#define glUniformBlockBinding mmorpgolf_glUniformBlockBinding
#define glUniformMatrix4fv mmorpgolf_glUniformMatrix4fv
#define glUnmapBuffer mmorpgolf_glUnmapBuffer
#define glUseProgram mmorpgolf_glUseProgram
#define glVertexAttrib3f mmorpgolf_glVertexAttrib3f
#define glVertexAttribDivisor mmorpgolf_glVertexAttribDivisor
#define glVertexAttribPointer mmorpgolf_glVertexAttribPointer
