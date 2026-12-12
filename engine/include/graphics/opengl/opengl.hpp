#ifndef OPENGL_HPP
#define OPENGL_HPP

#ifdef __APPLE__
#include <OpenGL/gl3.h>
#else
#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>
#endif

#endif // OPENGL_HPP
