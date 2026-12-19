#pragma once
#include <GL/glew.h>

void ShaderLog(GLuint shader);
void checkOpenGLerror();
GLuint createCheckerTexture(int size = 64);
GLuint createWhiteTexture();