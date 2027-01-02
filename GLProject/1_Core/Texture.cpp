#include "Texture.h"
#include <glad/glad.h>
#include <stb_image.h>
#include <iostream>

unsigned int loadTexture(const char* path)
{
    int width, height, channels;
    stbi_set_flip_vertically_on_load(1);
    unsigned char* pixels = stbi_load(path, &width, &height, &channels, 3);
    if (!pixels)
    {
        std::cout << "Cannot load texture: " << path << std::endl;
        return 0;
    }
    unsigned int texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, pixels);
    glGenerateMipmap(GL_TEXTURE_2D);
    stbi_image_free(pixels);
    return texture;
}