// GLES renderer construction for the libretro core (see lr_video.cpp).
#ifdef HAVE_GLES2
#include "gles_framebuffer.h"

DFrameBuffer *lr_CreateGLESFrameBuffer()
{
	return new OpenGLESRenderer::OpenGLFrameBuffer(nullptr, true);
}
#endif
