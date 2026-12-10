#pragma once

namespace fs
{
class FS;
}

bool loadAquariumTheme(fs::FS &storage);
void beginAquarium();
void updateAquarium();
