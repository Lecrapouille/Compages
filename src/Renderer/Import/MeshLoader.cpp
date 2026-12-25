// SPDX-License-Identifier: GPL-3.0-or-later OR LicenseRef-Compages-Commercial
// Copyright (c) 2018-2026 Quentin Quadrat
//
// This file is part of Compages. It is available under the GNU GPL v3 or,
// for users who cannot use the GPL, under a commercial license.
// See LICENSING.md for details.

#include "Compages/Renderer/Import/MeshLoader.hpp"
#include "Compages/Renderer/Import/ColladaLoader.hpp"
#include "Compages/Renderer/Import/ObjLoader.hpp"
#include "Compages/Renderer/Import/StlLoader.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <string>

namespace compages::renderer
{

namespace
{

//! \brief A reader of one mesh file.
using Reader = Result<MeshAsset> (*)(std::filesystem::path const&);

//! \brief The formats of loadMesh(): add a reader here, nothing else.
constexpr std::array<std::string_view, 3u> EXTENSIONS = { ".stl", ".obj", ".dae" };
constexpr std::array<Reader, EXTENSIONS.size()> READERS = { loadStl, loadObj, loadCollada };

//! \brief True when \p p_a and \p p_b are the same, whatever the case of
//! \p p_a (\p p_b is lower case).
bool sameExtension(std::string_view p_a, std::string_view p_b)
{
    return std::ranges::equal(p_a, p_b, [](char a, char b) {
        return char(std::tolower(static_cast<unsigned char>(a))) == b;
    });
}

//! \brief The reader of the extension of \p p_path, or none.
Reader readerOf(std::filesystem::path const& p_path)
{
    std::string const extension = p_path.extension().string();
    for (std::size_t i = 0u; i < EXTENSIONS.size(); ++i)
    {
        if (sameExtension(extension, EXTENSIONS[i]))
        {
            return READERS[i];
        }
    }
    return nullptr;
}

} // namespace

// -----------------------------------------------------------------------------
Result<MeshAsset> loadMesh(std::filesystem::path const& p_path)
{
    if (Reader const read = readerOf(p_path))
    {
        return read(p_path);
    }
    std::string known;
    for (std::string_view extension : EXTENSIONS)
    {
        known += (known.empty() ? "" : " ") + std::string(extension);
    }
    return failure("'" + p_path.string() + "': not a mesh file that is read (" +
                   known + ")");
}

// -----------------------------------------------------------------------------
bool isMeshFile(std::filesystem::path const& p_path)
{
    return readerOf(p_path) != nullptr;
}

// -----------------------------------------------------------------------------
std::span<std::string_view const> meshExtensions()
{
    return EXTENSIONS;
}

} // namespace compages::renderer
