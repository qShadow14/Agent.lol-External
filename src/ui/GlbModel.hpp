#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Minimal glTF 2.0 binary (.glb) loader for the preview character.
//
// Reads every mesh reachable from the default scene, applies node transforms
// and returns a flat triangle soup in model space. Only what the preview
// needs: POSITION attributes and indices - materials, textures, skins and
// animations are ignored (the character is drawn monochrome).
namespace UI::Glb
{
    // One mesh primitive of the character (e.g. "Head_Geo", "Left Arm") with
    // its vertex range in positions. Lets the preview place overlays exactly.
    struct Part
    {
        std::string name;
        size_t firstVertex = 0;
        size_t vertexCount = 0;
    };

    struct Model
    {
        std::vector<float>    positions; // xyz per vertex
        std::vector<uint32_t> indices;   // triangle list into positions
        std::vector<Part>     parts;

        void Clear()
        {
            positions.clear();
            indices.clear();
            parts.clear();
        }
        bool Empty() const { return indices.empty(); }
    };

    bool LoadFromFile(const std::string& path, Model& out);
}
