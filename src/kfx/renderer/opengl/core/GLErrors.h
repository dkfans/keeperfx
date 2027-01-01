#ifndef RENDERER_OPENGL_GLERRORS_H
#define RENDERER_OPENGL_GLERRORS_H

#include "kfx/renderer/opengl/core/GLFunctions.h"

inline const char* GLErrorName(GLenum err)
{
    switch (err)
    {
        case GL_INVALID_ENUM:                  return "GL_INVALID_ENUM";
        case GL_INVALID_VALUE:                 return "GL_INVALID_VALUE";
        case GL_INVALID_OPERATION:             return "GL_INVALID_OPERATION";
        case GL_INVALID_FRAMEBUFFER_OPERATION: return "GL_INVALID_FRAMEBUFFER_OPERATION";
        case GL_OUT_OF_MEMORY:                 return "GL_OUT_OF_MEMORY";
        case GL_STACK_UNDERFLOW:               return "GL_STACK_UNDERFLOW";
        case GL_STACK_OVERFLOW:                return "GL_STACK_OVERFLOW";
        default:                               return "unknown GL error";
    }
}

#endif // RENDERER_OPENGL_GLERRORS_H
