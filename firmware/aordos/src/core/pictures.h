// Pictures for apps: JPEG files in the folder system/pictures on the chip. In the project they are in firmware/aordos/pictures.
#pragma once
#include "../engine/scene/photo.h"

namespace pictures {
// Reads name.jpg, and name-mask.jpg if there is one: white is solid, black is see-through. Kept until forget().
// Returns nullptr when it does not work; problem then says why.
const engine::Photo *get(const char *name, const char **problem = nullptr);
void forget();            // when the app closes
}
