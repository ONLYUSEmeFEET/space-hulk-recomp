/*
 * gl_loader.h - Minimal zero-dependency OpenGL 3.3 Core + WGL function loader.
 *
 * Links only against Windows System32 opengl32.dll (-lopengl32).
 */
#ifndef SH_GL_LOADER_H
#define SH_GL_LOADER_H

#include <windows.h>
#include <GL/gl.h>
#include <stddef.h>
#include <stdint.h>

typedef ptrdiff_t GLsizeiptr;
typedef ptrdiff_t GLintptr;
typedef char      GLchar;

/* Core GL constants not present in Windows 1.1 <GL/gl.h> */
#ifndef GL_UNSIGNED_SHORT_5_6_5
#define GL_UNSIGNED_SHORT_5_6_5           0x8363
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE                  0x812F
#endif
#ifndef GL_TEXTURE0
#define GL_TEXTURE0                       0x84C0
#define GL_TEXTURE1                       0x84C1
#define GL_TEXTURE2                       0x84C2
#define GL_TEXTURE3                       0x84C3
#endif
#ifndef GL_ARRAY_BUFFER
#define GL_ARRAY_BUFFER                   0x8892
#define GL_ELEMENT_ARRAY_BUFFER           0x8893
#define GL_STATIC_DRAW                    0x88E4
#define GL_DYNAMIC_DRAW                   0x88E8
#define GL_STREAM_DRAW                    0x88E0
#endif
#ifndef GL_FRAGMENT_SHADER
#define GL_FRAGMENT_SHADER                0x8B30
#define GL_VERTEX_SHADER                  0x8B31
#define GL_COMPILE_STATUS                 0x8B81
#define GL_LINK_STATUS                    0x8B82
#define GL_INFO_LOG_LENGTH                0x8B84
#endif
#ifndef GL_R8
#define GL_R8                             0x8229
#define GL_RG8                            0x822B
#define GL_RED                            0x1903
#define GL_RG                             0x8227
#endif
#ifndef GL_FRAMEBUFFER
#define GL_FRAMEBUFFER                    0x8D40
#define GL_READ_FRAMEBUFFER               0x8CA8
#define GL_DRAW_FRAMEBUFFER               0x8CA9
#define GL_RENDERBUFFER                   0x8D41
#define GL_COLOR_ATTACHMENT0              0x8CE0
#define GL_DEPTH_ATTACHMENT               0x8D00
#define GL_DEPTH_COMPONENT24              0x81A6
#define GL_FRAMEBUFFER_COMPLETE           0x8CD5
#endif
#ifndef GL_UNPACK_ROW_LENGTH
#define GL_UNPACK_ROW_LENGTH              0x0CF2
#endif
#ifndef GL_PACK_ALIGNMENT
#define GL_PACK_ALIGNMENT                 0x0D05
#endif
#ifndef GL_SRGB_ALPHA
#define GL_SRGB_ALPHA                     0x8C42
#endif

/* WGL ARB / EXT constants */
#define WGL_CONTEXT_MAJOR_VERSION_ARB     0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB     0x2092
#define WGL_CONTEXT_FLAGS_ARB             0x2094
#define WGL_CONTEXT_PROFILE_MASK_ARB      0x9126
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB  0x00000001

/* WGL extension typedefs */
typedef HGLRC (WINAPI *PFNWGLCREATECONTEXTATTRIBSARBPROC)(HDC, HGLRC, const int *);
typedef BOOL  (WINAPI *PFNWGLSWAPINTERVALEXTPROC)(int);

/* OpenGL 3.3 Core function pointers */
typedef void   (APIENTRY *PFNGLACTIVETEXTUREPROC)(GLenum);
typedef void   (APIENTRY *PFNGLGENBUFFERSPROC)(GLsizei, GLuint *);
typedef void   (APIENTRY *PFNGLDELETEBUFFERSPROC)(GLsizei, const GLuint *);
typedef void   (APIENTRY *PFNGLBINDBUFFERPROC)(GLenum, GLuint);
typedef void   (APIENTRY *PFNGLBUFFERDATAPROC)(GLenum, GLsizeiptr, const void *, GLenum);
typedef void   (APIENTRY *PFNGLBUFFERSUBDATAPROC)(GLenum, GLintptr, GLsizeiptr, const void *);
typedef void   (APIENTRY *PFNGLGENVERTEXARRAYSPROC)(GLsizei, GLuint *);
typedef void   (APIENTRY *PFNGLDELETEVERTEXARRAYSPROC)(GLsizei, const GLuint *);
typedef void   (APIENTRY *PFNGLBINDVERTEXARRAYPROC)(GLuint);
typedef void   (APIENTRY *PFNGLENABLEVERTEXATTRIBARRAYPROC)(GLuint);
typedef void   (APIENTRY *PFNGLVERTEXATTRIBPOINTERPROC)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void *);
typedef GLuint (APIENTRY *PFNGLCREATESHADERPROC)(GLenum);
typedef void   (APIENTRY *PFNGLDELETESHADERPROC)(GLuint);
typedef void   (APIENTRY *PFNGLSHADERSOURCEPROC)(GLuint, GLsizei, const GLchar *const *, const GLint *);
typedef void   (APIENTRY *PFNGLCOMPILESHADERPROC)(GLuint);
typedef void   (APIENTRY *PFNGLGETSHADERIVPROC)(GLuint, GLenum, GLint *);
typedef void   (APIENTRY *PFNGLGETSHADERINFOLOGPROC)(GLuint, GLsizei, GLsizei *, GLchar *);
typedef GLuint (APIENTRY *PFNGLCREATEPROGRAMPROC)(void);
typedef void   (APIENTRY *PFNGLDELETEPROGRAMPROC)(GLuint);
typedef void   (APIENTRY *PFNGLATTACHSHADERPROC)(GLuint, GLuint);
typedef void   (APIENTRY *PFNGLLINKPROGRAMPROC)(GLuint);
typedef void   (APIENTRY *PFNGLUSEPROGRAMPROC)(GLuint);
typedef void   (APIENTRY *PFNGLGETPROGRAMIVPROC)(GLuint, GLenum, GLint *);
typedef void   (APIENTRY *PFNGLGETPROGRAMINFOLOGPROC)(GLuint, GLsizei, GLsizei *, GLchar *);
typedef GLint  (APIENTRY *PFNGLGETUNIFORMLOCATIONPROC)(GLuint, const GLchar *);
typedef void   (APIENTRY *PFNGLUNIFORM1IPROC)(GLint, GLint);
typedef void   (APIENTRY *PFNGLUNIFORM1FPROC)(GLint, GLfloat);
typedef void   (APIENTRY *PFNGLUNIFORM2FPROC)(GLint, GLfloat, GLfloat);
typedef void   (APIENTRY *PFNGLUNIFORM4FPROC)(GLint, GLfloat, GLfloat, GLfloat, GLfloat);
typedef void   (APIENTRY *PFNGLUNIFORMMATRIX4FVPROC)(GLint, GLsizei, GLboolean, const GLfloat *);
typedef void   (APIENTRY *PFNGLGENFRAMEBUFFERSPROC)(GLsizei, GLuint *);
typedef void   (APIENTRY *PFNGLDELETEFRAMEBUFFERSPROC)(GLsizei, const GLuint *);
typedef void   (APIENTRY *PFNGLBINDFRAMEBUFFERPROC)(GLenum, GLuint);
typedef void   (APIENTRY *PFNGLFRAMEBUFFERTEXTURE2DPROC)(GLenum, GLenum, GLenum, GLuint, GLint);
typedef GLenum (APIENTRY *PFNGLCHECKFRAMEBUFFERSTATUSPROC)(GLenum);
typedef void   (APIENTRY *PFNGLGENRENDERBUFFERSPROC)(GLsizei, GLuint *);
typedef void   (APIENTRY *PFNGLDELETERENDERBUFFERSPROC)(GLsizei, const GLuint *);
typedef void   (APIENTRY *PFNGLBINDRENDERBUFFERPROC)(GLenum, GLuint);
typedef void   (APIENTRY *PFNGLRENDERBUFFERSTORAGEPROC)(GLenum, GLenum, GLsizei, GLsizei);
typedef void   (APIENTRY *PFNGLFRAMEBUFFERRENDERBUFFERPROC)(GLenum, GLenum, GLenum, GLuint);

typedef struct ShGL {
    PFNWGLCREATECONTEXTATTRIBSARBPROC wglCreateContextAttribsARB;
    PFNWGLSWAPINTERVALEXTPROC         wglSwapIntervalEXT;

    PFNGLACTIVETEXTUREPROC            ActiveTexture;
    PFNGLGENBUFFERSPROC               GenBuffers;
    PFNGLDELETEBUFFERSPROC            DeleteBuffers;
    PFNGLBINDBUFFERPROC               BindBuffer;
    PFNGLBUFFERDATAPROC               BufferData;
    PFNGLBUFFERSUBDATAPROC            BufferSubData;
    PFNGLGENVERTEXARRAYSPROC          GenVertexArrays;
    PFNGLDELETEVERTEXARRAYSPROC       DeleteVertexArrays;
    PFNGLBINDVERTEXARRAYPROC          BindVertexArray;
    PFNGLENABLEVERTEXATTRIBARRAYPROC  EnableVertexAttribArray;
    PFNGLVERTEXATTRIBPOINTERPROC      VertexAttribPointer;
    PFNGLCREATESHADERPROC             CreateShader;
    PFNGLDELETESHADERPROC             DeleteShader;
    PFNGLSHADERSOURCEPROC             ShaderSource;
    PFNGLCOMPILESHADERPROC            CompileShader;
    PFNGLGETSHADERIVPROC              GetShaderiv;
    PFNGLGETSHADERINFOLOGPROC         GetShaderInfoLog;
    PFNGLCREATEPROGRAMPROC            CreateProgram;
    PFNGLDELETEPROGRAMPROC            DeleteProgram;
    PFNGLATTACHSHADERPROC             AttachShader;
    PFNGLLINKPROGRAMPROC              LinkProgram;
    PFNGLUSEPROGRAMPROC               UseProgram;
    PFNGLGETPROGRAMIVPROC             GetProgramiv;
    PFNGLGETPROGRAMINFOLOGPROC        GetProgramInfoLog;
    PFNGLGETUNIFORMLOCATIONPROC       GetUniformLocation;
    PFNGLUNIFORM1IPROC                Uniform1i;
    PFNGLUNIFORM1FPROC                Uniform1f;
    PFNGLUNIFORM2FPROC                Uniform2f;
    PFNGLUNIFORM4FPROC                Uniform4f;
    PFNGLUNIFORMMATRIX4FVPROC         UniformMatrix4fv;
    PFNGLGENFRAMEBUFFERSPROC          GenFramebuffers;
    PFNGLDELETEFRAMEBUFFERSPROC       DeleteFramebuffers;
    PFNGLBINDFRAMEBUFFERPROC          BindFramebuffer;
    PFNGLFRAMEBUFFERTEXTURE2DPROC     FramebufferTexture2D;
    PFNGLCHECKFRAMEBUFFERSTATUSPROC   CheckFramebufferStatus;
    PFNGLGENRENDERBUFFERSPROC         GenRenderbuffers;
    PFNGLDELETERENDERBUFFERSPROC      DeleteRenderbuffers;
    PFNGLBINDRENDERBUFFERPROC         BindRenderbuffer;
    PFNGLRENDERBUFFERSTORAGEPROC      RenderbufferStorage;
    PFNGLFRAMEBUFFERRENDERBUFFERPROC  FramebufferRenderbuffer;
} ShGL;

extern ShGL g_gl;

/* Load WGL extension pointers (call while a bootstrap WGL context is current). */
void sh_gl_load_wgl_exts(void);

/* Load all OpenGL 3.3 Core entry points. Returns 0 on success, -1 if missing required symbols. */
int sh_gl_load_core33(void);

/* Helper: compile and link a GLSL vertex + fragment shader program (0 on failure). */
GLuint sh_gl_build_program(const char *vs_src, const char *fs_src, const char *tag);

#endif /* SH_GL_LOADER_H */
