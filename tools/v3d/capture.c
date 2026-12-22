/* Draws a small scene through Mesa's own V3D driver, to see what it gives
 * the chip (original; docs/3D.md). Needs no Pi: Mesa's drm-shim stands in
 * for the kernel and nothing is drawn. The two GLSL programs here are the
 * ones src/gfx/v3dlist.c holds the machine words of.
 *
 * In a Mesa source tree (25.2.8 was used):
 *   meson setup b -Dgallium-drivers=v3d -Dvulkan-drivers= -Dtools=drm-shim
 *   ninja -C b
 *   cc capture.c -lEGL -lgbm -lGLESv2 -o capture
 *   LD_PRELOAD=b/src/broadcom/drm-shim/libv3d_noop_drm_shim.so \
 *     V3D_DEBUG=vs,fs,qpu ./capture         the shaders' machine words
 *   ... V3D_DEBUG=cl ./capture              the control lists, spelled out
 */
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
#include <gbm.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
static const char *vs = "#version 300 es\n"
 "layout(location=0) in highp ivec3 pos; layout(location=1) in mediump vec4 col;\n"
 "uniform highp vec4 k; flat out mediump vec4 c;\n"
 "void main(){ highp vec3 p = vec3(pos); gl_Position = vec4(p.x*k.x, p.y*k.y, p.z*k.z+k.w, p.z); c = col; }\n";
static const char *fs = "#version 300 es\nflat in mediump vec4 c; out mediump vec4 o; void main(){ o = c; }\n";
static GLuint sh(GLenum t, const char *s){ GLuint x=glCreateShader(t); glShaderSource(x,1,&s,0); glCompileShader(x); GLint ok; glGetShaderiv(x,GL_COMPILE_STATUS,&ok); if(!ok){char b[999];glGetShaderInfoLog(x,999,0,b);fprintf(stderr,"%s\n",b);exit(1);} return x; }
int main(int c, char **v)
{
    int W = c > 1 ? atoi(v[1]) : 800, H = c > 2 ? atoi(v[2]) : 520, ms = c > 3 ? atoi(v[3]) : 4;
    int fd = open("/dev/dri/renderD128", O_RDWR); if (fd < 0) { perror("dri"); return 1; }
    struct gbm_device *g = gbm_create_device(fd);
    EGLDisplay d = eglGetPlatformDisplay(EGL_PLATFORM_GBM_KHR, g, 0);
    if (!eglInitialize(d, 0, 0)) { fprintf(stderr, "init %x\n", eglGetError()); return 1; }
    eglBindAPI(EGL_OPENGL_ES_API);
    EGLint ca[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
    EGLContext x = eglCreateContext(d, EGL_NO_CONFIG_KHR, 0, ca);
    if (!eglMakeCurrent(d, 0, 0, x)) { fprintf(stderr, "cur %x\n", eglGetError()); return 1; }
    fprintf(stderr, "%s / %s\n", glGetString(GL_RENDERER), glGetString(GL_VERSION));
    GLuint t, f[2], r[2];
    glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, W, H);
    glGenFramebuffers(2, f); glGenRenderbuffers(2, r);
    glBindFramebuffer(GL_FRAMEBUFFER, f[0]); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0);
    fprintf(stderr, "fb0 %x\n", glCheckFramebufferStatus(GL_FRAMEBUFFER));
    glBindFramebuffer(GL_FRAMEBUFFER, f[1]);
    glBindRenderbuffer(GL_RENDERBUFFER, r[0]); glRenderbufferStorageMultisample(GL_RENDERBUFFER, ms, GL_RGBA8, W, H);
    glBindRenderbuffer(GL_RENDERBUFFER, r[1]); glRenderbufferStorageMultisample(GL_RENDERBUFFER, ms, GL_DEPTH_COMPONENT24, W, H);
    if (ms) glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, r[0]);
    else glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, r[1]);
    fprintf(stderr, "fb1 %x\n", glCheckFramebufferStatus(GL_FRAMEBUFFER));
    GLuint p = glCreateProgram(); glAttachShader(p, sh(GL_VERTEX_SHADER, vs)); glAttachShader(p, sh(GL_FRAGMENT_SHADER, fs)); glLinkProgram(p); glUseProgram(p);
    glUniform4f(glGetUniformLocation(p, "k"), 2.0*600/800, -2.0*600/520, (4194304.0+300)/(4194304.0-300), -2.0*4194304*300/(4194304.0-300));
    static struct { int32_t x, y, z; uint8_t c[4]; } q[9]; 
    for (int i = 0; i < 9; i++) q[i].x = i * 100 - 300, q[i].y = (i % 3) * 200 - 150, q[i].z = 1000 + i * 10, q[i].c[0] = 255, q[i].c[1] = i * 20, q[i].c[3] = i < 6 ? 255 : 128;
    GLuint b; glGenBuffers(1, &b); glBindBuffer(GL_ARRAY_BUFFER, b); glBufferData(GL_ARRAY_BUFFER, sizeof q, q, GL_STATIC_DRAW);
    glVertexAttribIPointer(0, 3, GL_INT, 16, 0); glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, 16, (void *)12);
    glEnableVertexAttribArray(0); glEnableVertexAttribArray(1);
    glViewport(0, 0, W, H);
    glClearColor(0, 0, 0, 0); glClearDepthf(1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glDepthMask(1);
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glDepthMask(0);
    glDrawArrays(GL_TRIANGLES, 6, 3);
    if (ms) {
        GLenum da = GL_DEPTH_ATTACHMENT;
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, f[0]);
        glBlitFramebuffer(0, 0, W, H, 0, 0, W, H, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        GLenum a2[] = { GL_COLOR_ATTACHMENT0, GL_DEPTH_ATTACHMENT };
        glInvalidateFramebuffer(GL_READ_FRAMEBUFFER, 2, a2);
    }
    glFinish();
    fprintf(stderr, "err %x\n", glGetError());
    return 0;
}
