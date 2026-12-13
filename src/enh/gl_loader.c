/*
 * gl_loader.c - Minimal zero-dependency OpenGL 3.3 Core + WGL function loader.
 */
#include "enh/gl_loader.h"
#include "host/hostlog.h"

#include <string.h>

ShGL g_gl;

static void *gl_get_proc(const char *name) {
    PROC p = wglGetProcAddress(name);
    if (p && p != (PROC)1 && p != (PROC)2 && p != (PROC)3 && p != (PROC)-1) {
        return (void *)p;
    }
    HMODULE mod = GetModuleHandleA("opengl32.dll");
    if (!mod) mod = LoadLibraryA("opengl32.dll");
    return mod ? (void *)GetProcAddress(mod, name) : NULL;
}

void sh_gl_load_wgl_exts(void) {
    g_gl.wglCreateContextAttribsARB = (PFNWGLCREATECONTEXTATTRIBSARBPROC)gl_get_proc("wglCreateContextAttribsARB");
    g_gl.wglSwapIntervalEXT         = (PFNWGLSWAPINTERVALEXTPROC)gl_get_proc("wglSwapIntervalEXT");
}

#define LOAD_GL(field, sym) \
    do { \
        g_gl.field = (typeof(g_gl.field))gl_get_proc(#sym); \
        if (!g_gl.field) { \
            hl_log("gl_loader: missing required OpenGL symbol %s", #sym); \
            return -1; \
        } \
    } while (0)

int sh_gl_load_core33(void) {
    g_gl.ActiveTexture           = (PFNGLACTIVETEXTUREPROC)gl_get_proc("glActiveTexture");
    g_gl.GenBuffers              = (PFNGLGENBUFFERSPROC)gl_get_proc("glGenBuffers");
    g_gl.DeleteBuffers           = (PFNGLDELETEBUFFERSPROC)gl_get_proc("glDeleteBuffers");
    g_gl.BindBuffer              = (PFNGLBINDBUFFERPROC)gl_get_proc("glBindBuffer");
    g_gl.BufferData              = (PFNGLBUFFERDATAPROC)gl_get_proc("glBufferData");
    g_gl.BufferSubData           = (PFNGLBUFFERSUBDATAPROC)gl_get_proc("glBufferSubData");
    g_gl.GenVertexArrays         = (PFNGLGENVERTEXARRAYSPROC)gl_get_proc("glGenVertexArrays");
    g_gl.DeleteVertexArrays      = (PFNGLDELETEVERTEXARRAYSPROC)gl_get_proc("glDeleteVertexArrays");
    g_gl.BindVertexArray         = (PFNGLBINDVERTEXARRAYPROC)gl_get_proc("glBindVertexArray");
    g_gl.EnableVertexAttribArray = (PFNGLENABLEVERTEXATTRIBARRAYPROC)gl_get_proc("glEnableVertexAttribArray");
    g_gl.VertexAttribPointer     = (PFNGLVERTEXATTRIBPOINTERPROC)gl_get_proc("glVertexAttribPointer");
    g_gl.CreateShader            = (PFNGLCREATESHADERPROC)gl_get_proc("glCreateShader");
    g_gl.DeleteShader            = (PFNGLDELETESHADERPROC)gl_get_proc("glDeleteShader");
    g_gl.ShaderSource            = (PFNGLSHADERSOURCEPROC)gl_get_proc("glShaderSource");
    g_gl.CompileShader           = (PFNGLCOMPILESHADERPROC)gl_get_proc("glCompileShader");
    g_gl.GetShaderiv             = (PFNGLGETSHADERIVPROC)gl_get_proc("glGetShaderiv");
    g_gl.GetShaderInfoLog        = (PFNGLGETSHADERINFOLOGPROC)gl_get_proc("glGetShaderInfoLog");
    g_gl.CreateProgram           = (PFNGLCREATEPROGRAMPROC)gl_get_proc("glCreateProgram");
    g_gl.DeleteProgram           = (PFNGLDELETEPROGRAMPROC)gl_get_proc("glDeleteProgram");
    g_gl.AttachShader            = (PFNGLATTACHSHADERPROC)gl_get_proc("glAttachShader");
    g_gl.LinkProgram             = (PFNGLLINKPROGRAMPROC)gl_get_proc("glLinkProgram");
    g_gl.UseProgram              = (PFNGLUSEPROGRAMPROC)gl_get_proc("glUseProgram");
    g_gl.GetProgramiv            = (PFNGLGETPROGRAMIVPROC)gl_get_proc("glGetProgramiv");
    g_gl.GetProgramInfoLog       = (PFNGLGETPROGRAMINFOLOGPROC)gl_get_proc("glGetProgramInfoLog");
    g_gl.GetUniformLocation      = (PFNGLGETUNIFORMLOCATIONPROC)gl_get_proc("glGetUniformLocation");
    g_gl.Uniform1i               = (PFNGLUNIFORM1IPROC)gl_get_proc("glUniform1i");
    g_gl.Uniform1f               = (PFNGLUNIFORM1FPROC)gl_get_proc("glUniform1f");
    g_gl.Uniform2f               = (PFNGLUNIFORM2FPROC)gl_get_proc("glUniform2f");
    g_gl.Uniform4f               = (PFNGLUNIFORM4FPROC)gl_get_proc("glUniform4f");
    g_gl.UniformMatrix4fv        = (PFNGLUNIFORMMATRIX4FVPROC)gl_get_proc("glUniformMatrix4fv");
    g_gl.GenFramebuffers         = (PFNGLGENFRAMEBUFFERSPROC)gl_get_proc("glGenFramebuffers");
    g_gl.DeleteFramebuffers      = (PFNGLDELETEFRAMEBUFFERSPROC)gl_get_proc("glDeleteFramebuffers");
    g_gl.BindFramebuffer         = (PFNGLBINDFRAMEBUFFERPROC)gl_get_proc("glBindFramebuffer");
    g_gl.FramebufferTexture2D    = (PFNGLFRAMEBUFFERTEXTURE2DPROC)gl_get_proc("glFramebufferTexture2D");
    g_gl.CheckFramebufferStatus  = (PFNGLCHECKFRAMEBUFFERSTATUSPROC)gl_get_proc("glCheckFramebufferStatus");
    g_gl.GenRenderbuffers        = (PFNGLGENRENDERBUFFERSPROC)gl_get_proc("glGenRenderbuffers");
    g_gl.DeleteRenderbuffers     = (PFNGLDELETERENDERBUFFERSPROC)gl_get_proc("glDeleteRenderbuffers");
    g_gl.BindRenderbuffer        = (PFNGLBINDRENDERBUFFERPROC)gl_get_proc("glBindRenderbuffer");
    g_gl.RenderbufferStorage     = (PFNGLRENDERBUFFERSTORAGEPROC)gl_get_proc("glRenderbufferStorage");
    g_gl.FramebufferRenderbuffer = (PFNGLFRAMEBUFFERRENDERBUFFERPROC)gl_get_proc("glFramebufferRenderbuffer");

    if (!g_gl.ActiveTexture || !g_gl.GenBuffers || !g_gl.BindBuffer || !g_gl.BufferData ||
        !g_gl.GenVertexArrays || !g_gl.BindVertexArray || !g_gl.CreateShader ||
        !g_gl.ShaderSource || !g_gl.CompileShader || !g_gl.CreateProgram ||
        !g_gl.AttachShader || !g_gl.LinkProgram || !g_gl.UseProgram ||
        !g_gl.GetUniformLocation || !g_gl.Uniform1i || !g_gl.Uniform1f ||
        !g_gl.Uniform2f || !g_gl.Uniform4f || !g_gl.UniformMatrix4fv ||
        !g_gl.GenFramebuffers || !g_gl.BindFramebuffer || !g_gl.FramebufferTexture2D ||
        !g_gl.CheckFramebufferStatus || !g_gl.GenRenderbuffers || !g_gl.BindRenderbuffer ||
        !g_gl.RenderbufferStorage || !g_gl.FramebufferRenderbuffer) {
        hl_log("gl_loader: one or more required OpenGL 3.3 Core functions are unavailable");
        return -1;
    }
    return 0;
}

static GLuint compile_stage(GLenum type, const char *src, const char *tag) {
    GLuint sh = g_gl.CreateShader(type);
    if (!sh) return 0;
    g_gl.ShaderSource(sh, 1, &src, NULL);
    g_gl.CompileShader(sh);
    GLint ok = 0;
    g_gl.GetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        GLsizei len = 0;
        g_gl.GetShaderInfoLog(sh, (GLsizei)sizeof(log) - 1, &len, log);
        log[len] = '\0';
        hl_log("gl_shader [%s] %s compile error: %s",
               tag ? tag : "?", type == GL_VERTEX_SHADER ? "VS" : "FS", log);
        g_gl.DeleteShader(sh);
        return 0;
    }
    return sh;
}

GLuint sh_gl_build_program(const char *vs_src, const char *fs_src, const char *tag) {
    GLuint vs = compile_stage(GL_VERTEX_SHADER, vs_src, tag);
    if (!vs) return 0;
    GLuint fs = compile_stage(GL_FRAGMENT_SHADER, fs_src, tag);
    if (!fs) {
        g_gl.DeleteShader(vs);
        return 0;
    }
    GLuint prog = g_gl.CreateProgram();
    g_gl.AttachShader(prog, vs);
    g_gl.AttachShader(prog, fs);
    g_gl.LinkProgram(prog);
    g_gl.DeleteShader(vs);
    g_gl.DeleteShader(fs);

    GLint ok = 0;
    g_gl.GetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        GLsizei len = 0;
        g_gl.GetProgramInfoLog(prog, (GLsizei)sizeof(log) - 1, &len, log);
        log[len] = '\0';
        hl_log("gl_shader [%s] link error: %s", tag ? tag : "?", log);
        g_gl.DeleteProgram(prog);
        return 0;
    }
    return prog;
}
