#pragma once

#include "Cubit/Voxel/TerrainGen.h"
#include "Cubit/Voxel/VoxLoader.h"

#include <filesystem>

//Worlds for the suite to test against.

//A file in Tests/fixtures, by absolute path. See CB_TEST_FIXTURES in
//Tests/premake5.lua for why this is not relative to the working directory.
inline std::filesystem::path FixturePath(const char* name)
{
    return std::filesystem::path(CB_TEST_FIXTURES) / name;
}

//The 512 map the harness runs on, generated rather than loaded: default
//TerrainConfig plus a size. Generating is also cheaper, about 0.3 s in Debug
//against 0.9 s to read the 24 MB file.
inline VoxModel ShippedBattlefield()
{
    TerrainConfig config;
    config.Size = glm::ivec3(512, 64, 512);

    return TerrainGen::Generate(config);
}
