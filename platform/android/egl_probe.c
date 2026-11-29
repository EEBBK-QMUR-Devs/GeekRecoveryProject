#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

typedef EGLDisplay (*FnGetDisplay)(EGLNativeDisplayType);
typedef EGLBoolean (*FnInitialize)(EGLDisplay, EGLint*, EGLint*);
typedef const char* (*FnQueryString)(EGLDisplay, EGLint);
typedef EGLBoolean (*FnChooseConfig)(EGLDisplay, const EGLint*, EGLConfig*, EGLint, EGLint*);
typedef EGLSurface (*FnCreatePbuffer)(EGLDisplay, EGLConfig, const EGLint*);
typedef EGLContext (*FnCreateContext)(EGLDisplay, EGLConfig, EGLContext, const EGLint*);
typedef EGLBoolean (*FnMakeCurrent)(EGLDisplay, EGLSurface, EGLSurface, EGLContext);
typedef EGLBoolean (*FnDestroyContext)(EGLDisplay, EGLContext);
typedef EGLBoolean (*FnDestroySurface)(EGLDisplay, EGLSurface);
typedef EGLBoolean (*FnTerminate)(EGLDisplay);
typedef const GLubyte* (*FnGetString)(GLenum);
typedef EGLint (*FnGetError)(void);

static void* must_sym(void* h, const char* n) {
    void* p = dlsym(h, n);
    if (!p) printf("missing symbol %s\n", n);
    return p;
}

int main(void) {
    void* egl = dlopen("/vendor/lib64/egl/libEGL_adreno.so", RTLD_NOW | RTLD_GLOBAL);
    if (!egl) { printf("dlopen EGL failed: %s\n", dlerror()); return 1; }
    void* gles = dlopen("/vendor/lib64/egl/libGLESv2_adreno.so", RTLD_NOW | RTLD_GLOBAL);
    if (!gles) { printf("dlopen GLES failed: %s\n", dlerror()); return 1; }

    FnGetDisplay getDisplay = (FnGetDisplay)must_sym(egl, "eglGetDisplay");
    FnInitialize initialize = (FnInitialize)must_sym(egl, "eglInitialize");
    FnQueryString queryString = (FnQueryString)must_sym(egl, "eglQueryString");
    FnChooseConfig chooseConfig = (FnChooseConfig)must_sym(egl, "eglChooseConfig");
    FnCreatePbuffer createPbuffer = (FnCreatePbuffer)must_sym(egl, "eglCreatePbufferSurface");
    FnCreateContext createContext = (FnCreateContext)must_sym(egl, "eglCreateContext");
    FnMakeCurrent makeCurrent = (FnMakeCurrent)must_sym(egl, "eglMakeCurrent");
    FnGetString glGetString = (FnGetString)must_sym(gles, "glGetString");
    FnGetError eglGetError = (FnGetError)must_sym(egl, "eglGetError");
    if (!getDisplay || !initialize || !queryString || !chooseConfig || !createPbuffer ||
        !createContext || !makeCurrent || !glGetString) return 1;

    EGLDisplay dpy = getDisplay(EGL_DEFAULT_DISPLAY);
    if (dpy == EGL_NO_DISPLAY) { printf("no display\n"); return 1; }
    EGLint major = 0, minor = 0;
    if (!initialize(dpy, &major, &minor)) { printf("eglInitialize failed 0x%x\n", eglGetError()); return 1; }
    printf("EGL %d.%d vendor=%s version=%s\n", major, minor,
           queryString(dpy, EGL_VENDOR), queryString(dpy, EGL_VERSION));
    const char* egext = queryString(dpy, EGL_EXTENSIONS);
    printf("== EGL_EXTENSIONS ==\n%s\n", egext ? egext : "(null)");

    const EGLint cfg_attr[] = {
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_NONE
    };
    EGLConfig cfg = NULL; EGLint n = 0;
    if (!chooseConfig(dpy, cfg_attr, &cfg, 1, &n) || n < 1) {
        printf("choose config failed 0x%x\n", eglGetError()); return 1;
    }
    const EGLint pb[] = {EGL_WIDTH, 64, EGL_HEIGHT, 64, EGL_NONE};
    EGLSurface surf = createPbuffer(dpy, cfg, pb);
    const EGLint ctx_attr[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    EGLContext ctx = createContext(dpy, cfg, EGL_NO_CONTEXT, ctx_attr);
    if (!makeCurrent(dpy, surf, surf, ctx)) { printf("make current failed 0x%x\n", eglGetError()); return 1; }
    printf("GL vendor=%s renderer=%s version=%s\n", glGetString(GL_VENDOR), glGetString(GL_RENDERER), glGetString(GL_VERSION));
    const char* glext = (const char*)glGetString(GL_EXTENSIONS);
    printf("== GL_EXTENSIONS ==\n%s\n", glext ? glext : "(null)");
    printf("OES_EGL_image=%d dma_buf_import=%d\n",
           glext && strstr(glext, "GL_OES_EGL_image") != NULL,
           egext && strstr(egext, "EGL_EXT_image_dma_buf_import") != NULL);
    return 0;
}
