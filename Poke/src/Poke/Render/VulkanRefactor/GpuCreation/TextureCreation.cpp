#include "TextureCreation.h"

using namespace Poke;

TextureCreation& TextureCreation::SetSize(uint16_t width, uint16_t height)
{
    this->width = width;
    this->height = height;

    return *this;
}

TextureCreation& TextureCreation::SetFlags(uint8_t mipmaps, uint8_t flags)
{
    this->mipmaps = mipmaps;
    this->flags = flags;

    return *this;
}

TextureCreation& TextureCreation::SetFormat(VkFormat format)
{
    this->format = format;

    return *this;
}

TextureCreation& TextureCreation::SetData(const void *data)
{
    this->initialData = data;
    return *this;
}

TextureCreation& TextureCreation::SetName(const char *name)
{
    this->name = name;
    return *this;
}
