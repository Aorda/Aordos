// The icons of apps: a picture of the app's 3D model on a tile in the app's colour. The GIGA draws them itself, once
// for every size that is used, so one model in the app's file is enough for all of them.
#pragma once
#include "apps.h"

namespace icons {
const int LARGEST = 200;
void draw(App &app, float x, float y, int size, float solid = 1);
void forget(App &app);      // when the app is replaced
}
