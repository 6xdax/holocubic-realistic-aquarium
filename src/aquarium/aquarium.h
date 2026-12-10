#pragma once

namespace fs
{
class FS;
}

bool loadAquariumTheme(fs::FS &storage, const char *directory = nullptr);
void beginAquarium();
void updateAquarium();
