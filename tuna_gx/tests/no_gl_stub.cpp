// Para la prueba sin GPU: el destructor de TexImage vive en gl_renderer.cpp
// (borra la textura GL); aquí no hay GL.
#include "gx_record.h"
gpu::TexImage::~TexImage() {}
