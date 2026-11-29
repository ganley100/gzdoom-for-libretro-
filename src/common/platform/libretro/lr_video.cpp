/*
** lr_video.cpp
** Video backend for the libretro core: GZDoom's OpenGL renderer drawing
** into the frontend's hardware-rendering context.
*/

#include "lr_core.h"

#include "hardware.h"
#include "i_system.h"
#include "printf.h"
#include "v_video.h"
#include "c_cvars.h"
#include "gl_sysfb.h"
#include "gl_load.h"
#include "gl_framebuffer.h"

// lr_video_gles.cpp (kept separate: the GLES and GL headers conflict)
DFrameBuffer *lr_CreateGLESFrameBuffer();

IVideo *Video;

EXTERN_CVAR(Bool, vid_fullscreen)

//==========================================================================
//
// The engine binds framebuffer 0 when it wants the screen. Under libretro
// the "screen" is an FBO owned by the frontend, so remap 0 to it.
//
//==========================================================================

static void (CODEGEN_FUNCPTR *RealBindFramebuffer)(GLenum target, GLuint framebuffer);

static void CODEGEN_FUNCPTR BindFramebufferHook(GLenum target, GLuint framebuffer)
{
	if (framebuffer == 0 && lr::hw_render.get_current_framebuffer)
		framebuffer = (GLuint)lr::hw_render.get_current_framebuffer();
	RealBindFramebuffer(target, framebuffer);
}

extern "C" void lr_gl_after_load()
{
	if (_ptrc_glBindFramebuffer && _ptrc_glBindFramebuffer != BindFramebufferHook)
	{
		RealBindFramebuffer = _ptrc_glBindFramebuffer;
		_ptrc_glBindFramebuffer = BindFramebufferHook;
	}
}

//==========================================================================
//
// IVideo
//
//==========================================================================

class LibretroVideo : public IVideo
{
public:
	DFrameBuffer *CreateFrameBuffer() override
	{
		// The backend follows the context the frontend gave us, not the
		// vid_preferbackend setting (whose default, Vulkan, isn't available).
#ifdef HAVE_GLES2
		if (lr::usingGLES)
			return lr_CreateGLESFrameBuffer();
#endif
		return new OpenGLRenderer::OpenGLFrameBuffer(nullptr, true);
	}
};

void I_InitGraphics()
{
	Video = new LibretroVideo;
}

void I_ShutdownGraphics()
{
	if (screen)
	{
		DFrameBuffer *s = screen;
		screen = nullptr;
		delete s;
	}
	delete Video;
	Video = nullptr;
}

void I_SetWindowTitle(const char* caption)
{
}

//==========================================================================
//
// Framebuffer
//
//==========================================================================

SystemBaseFrameBuffer::SystemBaseFrameBuffer(void *, bool)
	: DFrameBuffer(lr::videoWidth, lr::videoHeight)
{
}

bool SystemBaseFrameBuffer::IsFullscreen() { return true; }
int SystemBaseFrameBuffer::GetClientWidth() { return lr::videoWidth; }
int SystemBaseFrameBuffer::GetClientHeight() { return lr::videoHeight; }
void SystemBaseFrameBuffer::ToggleFullscreen(bool) {}
void SystemBaseFrameBuffer::SetWindowSize(int, int) {}

SystemGLFrameBuffer::SystemGLFrameBuffer(void *hMonitor, bool fullscreen)
	: SystemBaseFrameBuffer(hMonitor, fullscreen)
{
}

SystemGLFrameBuffer::~SystemGLFrameBuffer()
{
}

void SystemGLFrameBuffer::SetVSync(bool)
{
	// Pacing is the frontend's job.
}

void SystemGLFrameBuffer::SwapBuffers()
{
	lr::PresentFrame();
}
