// Xenia Dashboard - The OpenGL calls past 1.1, on Windows. Written by
// tools/gl-windows.py; do not edit.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#ifdef _WIN32

#include <GL/glcorearb.h>
#include <SDL3/SDL_video.h>

extern "C"
{

void APIENTRY glActiveTexture(GLenum texture)
{
    static PFNGLACTIVETEXTUREPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLACTIVETEXTUREPROC>(SDL_GL_GetProcAddress("glActiveTexture"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(texture);
}

void APIENTRY glAttachShader(GLuint program, GLuint shader)
{
    static PFNGLATTACHSHADERPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLATTACHSHADERPROC>(SDL_GL_GetProcAddress("glAttachShader"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(program, shader);
}

void APIENTRY glBindBuffer(GLenum target, GLuint buffer)
{
    static PFNGLBINDBUFFERPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLBINDBUFFERPROC>(SDL_GL_GetProcAddress("glBindBuffer"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(target, buffer);
}

void APIENTRY glBindBufferBase(GLenum target, GLuint index, GLuint buffer)
{
    static PFNGLBINDBUFFERBASEPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLBINDBUFFERBASEPROC>(SDL_GL_GetProcAddress("glBindBufferBase"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(target, index, buffer);
}

void APIENTRY glBindFramebuffer(GLenum target, GLuint framebuffer)
{
    static PFNGLBINDFRAMEBUFFERPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLBINDFRAMEBUFFERPROC>(SDL_GL_GetProcAddress("glBindFramebuffer"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(target, framebuffer);
}

void APIENTRY glBindVertexArray(GLuint array)
{
    static PFNGLBINDVERTEXARRAYPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLBINDVERTEXARRAYPROC>(SDL_GL_GetProcAddress("glBindVertexArray"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(array);
}

void APIENTRY glBlendEquationSeparate(GLenum modeRGB, GLenum modeAlpha)
{
    static PFNGLBLENDEQUATIONSEPARATEPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLBLENDEQUATIONSEPARATEPROC>(SDL_GL_GetProcAddress("glBlendEquationSeparate"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(modeRGB, modeAlpha);
}

void APIENTRY glBlendFuncSeparate(GLenum sfactorRGB, GLenum dfactorRGB, GLenum sfactorAlpha, GLenum dfactorAlpha)
{
    static PFNGLBLENDFUNCSEPARATEPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLBLENDFUNCSEPARATEPROC>(SDL_GL_GetProcAddress("glBlendFuncSeparate"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(sfactorRGB, dfactorRGB, sfactorAlpha, dfactorAlpha);
}

void APIENTRY glBufferData(GLenum target, GLsizeiptr size, const void *data, GLenum usage)
{
    static PFNGLBUFFERDATAPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLBUFFERDATAPROC>(SDL_GL_GetProcAddress("glBufferData"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(target, size, data, usage);
}

void APIENTRY glBufferStorage(GLenum target, GLsizeiptr size, const void *data, GLbitfield flags)
{
    static PFNGLBUFFERSTORAGEPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLBUFFERSTORAGEPROC>(SDL_GL_GetProcAddress("glBufferStorage"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(target, size, data, flags);
}

void APIENTRY glBufferSubData(GLenum target, GLintptr offset, GLsizeiptr size, const void *data)
{
    static PFNGLBUFFERSUBDATAPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLBUFFERSUBDATAPROC>(SDL_GL_GetProcAddress("glBufferSubData"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(target, offset, size, data);
}

GLenum APIENTRY glCheckFramebufferStatus(GLenum target)
{
    static PFNGLCHECKFRAMEBUFFERSTATUSPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLCHECKFRAMEBUFFERSTATUSPROC>(SDL_GL_GetProcAddress("glCheckFramebufferStatus"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return {};
    return call(target);
}

GLenum APIENTRY glClientWaitSync(GLsync sync, GLbitfield flags, GLuint64 timeout)
{
    static PFNGLCLIENTWAITSYNCPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLCLIENTWAITSYNCPROC>(SDL_GL_GetProcAddress("glClientWaitSync"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return {};
    return call(sync, flags, timeout);
}

void APIENTRY glCompileShader(GLuint shader)
{
    static PFNGLCOMPILESHADERPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLCOMPILESHADERPROC>(SDL_GL_GetProcAddress("glCompileShader"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(shader);
}

GLuint APIENTRY glCreateProgram(void)
{
    static PFNGLCREATEPROGRAMPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLCREATEPROGRAMPROC>(SDL_GL_GetProcAddress("glCreateProgram"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return {};
    return call();
}

GLuint APIENTRY glCreateShader(GLenum type)
{
    static PFNGLCREATESHADERPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLCREATESHADERPROC>(SDL_GL_GetProcAddress("glCreateShader"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return {};
    return call(type);
}

void APIENTRY glDeleteBuffers(GLsizei n, const GLuint *buffers)
{
    static PFNGLDELETEBUFFERSPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLDELETEBUFFERSPROC>(SDL_GL_GetProcAddress("glDeleteBuffers"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(n, buffers);
}

void APIENTRY glDeleteFramebuffers(GLsizei n, const GLuint *framebuffers)
{
    static PFNGLDELETEFRAMEBUFFERSPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLDELETEFRAMEBUFFERSPROC>(SDL_GL_GetProcAddress("glDeleteFramebuffers"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(n, framebuffers);
}

void APIENTRY glDeleteProgram(GLuint program)
{
    static PFNGLDELETEPROGRAMPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLDELETEPROGRAMPROC>(SDL_GL_GetProcAddress("glDeleteProgram"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(program);
}

void APIENTRY glDeleteShader(GLuint shader)
{
    static PFNGLDELETESHADERPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLDELETESHADERPROC>(SDL_GL_GetProcAddress("glDeleteShader"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(shader);
}

void APIENTRY glDeleteSync(GLsync sync)
{
    static PFNGLDELETESYNCPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLDELETESYNCPROC>(SDL_GL_GetProcAddress("glDeleteSync"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(sync);
}

void APIENTRY glDeleteVertexArrays(GLsizei n, const GLuint *arrays)
{
    static PFNGLDELETEVERTEXARRAYSPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLDELETEVERTEXARRAYSPROC>(SDL_GL_GetProcAddress("glDeleteVertexArrays"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(n, arrays);
}

void APIENTRY glDrawArraysInstancedBaseInstance(GLenum mode, GLint first, GLsizei count, GLsizei instancecount, GLuint baseinstance)
{
    static PFNGLDRAWARRAYSINSTANCEDBASEINSTANCEPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLDRAWARRAYSINSTANCEDBASEINSTANCEPROC>(SDL_GL_GetProcAddress("glDrawArraysInstancedBaseInstance"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(mode, first, count, instancecount, baseinstance);
}

void APIENTRY glEnableVertexAttribArray(GLuint index)
{
    static PFNGLENABLEVERTEXATTRIBARRAYPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLENABLEVERTEXATTRIBARRAYPROC>(SDL_GL_GetProcAddress("glEnableVertexAttribArray"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(index);
}

GLsync APIENTRY glFenceSync(GLenum condition, GLbitfield flags)
{
    static PFNGLFENCESYNCPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLFENCESYNCPROC>(SDL_GL_GetProcAddress("glFenceSync"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return {};
    return call(condition, flags);
}

void APIENTRY glFramebufferTexture2D(GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level)
{
    static PFNGLFRAMEBUFFERTEXTURE2DPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLFRAMEBUFFERTEXTURE2DPROC>(SDL_GL_GetProcAddress("glFramebufferTexture2D"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(target, attachment, textarget, texture, level);
}

void APIENTRY glGenBuffers(GLsizei n, GLuint *buffers)
{
    static PFNGLGENBUFFERSPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLGENBUFFERSPROC>(SDL_GL_GetProcAddress("glGenBuffers"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(n, buffers);
}

void APIENTRY glGenFramebuffers(GLsizei n, GLuint *framebuffers)
{
    static PFNGLGENFRAMEBUFFERSPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLGENFRAMEBUFFERSPROC>(SDL_GL_GetProcAddress("glGenFramebuffers"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(n, framebuffers);
}

void APIENTRY glGenVertexArrays(GLsizei n, GLuint *arrays)
{
    static PFNGLGENVERTEXARRAYSPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLGENVERTEXARRAYSPROC>(SDL_GL_GetProcAddress("glGenVertexArrays"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(n, arrays);
}

void APIENTRY glGetInteger64v(GLenum pname, GLint64 *data)
{
    static PFNGLGETINTEGER64VPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLGETINTEGER64VPROC>(SDL_GL_GetProcAddress("glGetInteger64v"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(pname, data);
}

void APIENTRY glGetProgramInfoLog(GLuint program, GLsizei bufSize, GLsizei *length, GLchar *infoLog)
{
    static PFNGLGETPROGRAMINFOLOGPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLGETPROGRAMINFOLOGPROC>(SDL_GL_GetProcAddress("glGetProgramInfoLog"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(program, bufSize, length, infoLog);
}

void APIENTRY glGetProgramiv(GLuint program, GLenum pname, GLint *params)
{
    static PFNGLGETPROGRAMIVPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLGETPROGRAMIVPROC>(SDL_GL_GetProcAddress("glGetProgramiv"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(program, pname, params);
}

void APIENTRY glGetShaderInfoLog(GLuint shader, GLsizei bufSize, GLsizei *length, GLchar *infoLog)
{
    static PFNGLGETSHADERINFOLOGPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLGETSHADERINFOLOGPROC>(SDL_GL_GetProcAddress("glGetShaderInfoLog"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(shader, bufSize, length, infoLog);
}

void APIENTRY glGetShaderiv(GLuint shader, GLenum pname, GLint *params)
{
    static PFNGLGETSHADERIVPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLGETSHADERIVPROC>(SDL_GL_GetProcAddress("glGetShaderiv"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(shader, pname, params);
}

GLint APIENTRY glGetUniformLocation(GLuint program, const GLchar *name)
{
    static PFNGLGETUNIFORMLOCATIONPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLGETUNIFORMLOCATIONPROC>(SDL_GL_GetProcAddress("glGetUniformLocation"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return {};
    return call(program, name);
}

void APIENTRY glLinkProgram(GLuint program)
{
    static PFNGLLINKPROGRAMPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLLINKPROGRAMPROC>(SDL_GL_GetProcAddress("glLinkProgram"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(program);
}

void * APIENTRY glMapBufferRange(GLenum target, GLintptr offset, GLsizeiptr length, GLbitfield access)
{
    static PFNGLMAPBUFFERRANGEPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLMAPBUFFERRANGEPROC>(SDL_GL_GetProcAddress("glMapBufferRange"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return {};
    return call(target, offset, length, access);
}

void APIENTRY glShaderSource(GLuint shader, GLsizei count, const GLchar *const*string, const GLint *length)
{
    static PFNGLSHADERSOURCEPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLSHADERSOURCEPROC>(SDL_GL_GetProcAddress("glShaderSource"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(shader, count, string, length);
}

void APIENTRY glUniform1fv(GLint location, GLsizei count, const GLfloat *value)
{
    static PFNGLUNIFORM1FVPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLUNIFORM1FVPROC>(SDL_GL_GetProcAddress("glUniform1fv"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(location, count, value);
}

void APIENTRY glUniform1i(GLint location, GLint v0)
{
    static PFNGLUNIFORM1IPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLUNIFORM1IPROC>(SDL_GL_GetProcAddress("glUniform1i"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(location, v0);
}

void APIENTRY glUniform1iv(GLint location, GLsizei count, const GLint *value)
{
    static PFNGLUNIFORM1IVPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLUNIFORM1IVPROC>(SDL_GL_GetProcAddress("glUniform1iv"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(location, count, value);
}

void APIENTRY glUniform2f(GLint location, GLfloat v0, GLfloat v1)
{
    static PFNGLUNIFORM2FPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLUNIFORM2FPROC>(SDL_GL_GetProcAddress("glUniform2f"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(location, v0, v1);
}

void APIENTRY glUniform2i(GLint location, GLint v0, GLint v1)
{
    static PFNGLUNIFORM2IPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLUNIFORM2IPROC>(SDL_GL_GetProcAddress("glUniform2i"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(location, v0, v1);
}

void APIENTRY glUniform4f(GLint location, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3)
{
    static PFNGLUNIFORM4FPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLUNIFORM4FPROC>(SDL_GL_GetProcAddress("glUniform4f"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(location, v0, v1, v2, v3);
}

void APIENTRY glUniform4fv(GLint location, GLsizei count, const GLfloat *value)
{
    static PFNGLUNIFORM4FVPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLUNIFORM4FVPROC>(SDL_GL_GetProcAddress("glUniform4fv"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(location, count, value);
}

GLboolean APIENTRY glUnmapBuffer(GLenum target)
{
    static PFNGLUNMAPBUFFERPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLUNMAPBUFFERPROC>(SDL_GL_GetProcAddress("glUnmapBuffer"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return {};
    return call(target);
}

void APIENTRY glUseProgram(GLuint program)
{
    static PFNGLUSEPROGRAMPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLUSEPROGRAMPROC>(SDL_GL_GetProcAddress("glUseProgram"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(program);
}

void APIENTRY glVertexAttribDivisor(GLuint index, GLuint divisor)
{
    static PFNGLVERTEXATTRIBDIVISORPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLVERTEXATTRIBDIVISORPROC>(SDL_GL_GetProcAddress("glVertexAttribDivisor"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(index, divisor);
}

void APIENTRY glVertexAttribPointer(GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void *pointer)
{
    static PFNGLVERTEXATTRIBPOINTERPROC call = nullptr;
    if (call == nullptr)
        call = reinterpret_cast<PFNGLVERTEXATTRIBPOINTERPROC>(SDL_GL_GetProcAddress("glVertexAttribPointer"));
    // None with no context: the objects freed as the app closes went with it.
    if (call == nullptr)
        return;
    call(index, size, type, normalized, stride, pointer);
}

} // extern "C"

#endif
