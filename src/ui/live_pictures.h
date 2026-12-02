#pragma once
#include "ui/atlas.h"
#include <cstddef>
#include <cstdint>

namespace ui {

void LivePicture(char slot, const uint8_t* rgba, size_t bytes, int width, int height);
void LivePictureClear(char slot);
void LiveAtlas(const Atlas& atlas);

}
