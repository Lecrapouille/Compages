// SPDX-License-Identifier: GPL-3.0-or-later OR LicenseRef-Compages-Commercial
// Copyright (c) 2018-2026 Quentin Quadrat
//
// This file is part of Compages. It is available under the GNU GPL v3 or,
// for users who cannot use the GPL, under a commercial license.
// See LICENSING.md for details.

#include "Compages/Renderer/Import/StlLoader.hpp"
#include "Compages/GPU/Device.hpp"
#include "Corners.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace compages::renderer
{

namespace
{

using import::addFacet;
using import::Corner;
using import::merge;

constexpr std::size_t BINARY_HEADER_BYTES = 80u;
constexpr std::size_t BINARY_PREAMBLE_BYTES = BINARY_HEADER_BYTES + 4u;
constexpr std::size_t BINARY_FACET_BYTES = 50u;

compages::Vector3f readVector(std::byte const* p_at)
{
    std::array<float, 3u> xyz;
    std::memcpy(xyz.data(), p_at, sizeof(xyz));
    return compages::Vector3f(xyz[0], xyz[1], xyz[2]);
}

//! \brief A binary STL is an 80-byte header, a facet count, then 50 bytes per
//! facet. Its size is the only reliable sign: some binary files start with
//! "solid" too.
bool isBinary(std::span<const std::byte> p_bytes)
{
    if (p_bytes.size() < BINARY_PREAMBLE_BYTES)
    {
        return false;
    }
    std::uint32_t count = 0u;
    std::memcpy(&count, p_bytes.data() + BINARY_HEADER_BYTES, sizeof(count));
    return p_bytes.size() ==
           BINARY_PREAMBLE_BYTES + (std::size_t(count) * BINARY_FACET_BYTES);
}

std::vector<Corner> readBinary(std::span<const std::byte> p_bytes)
{
    std::uint32_t count = 0u;
    std::memcpy(&count, p_bytes.data() + BINARY_HEADER_BYTES, sizeof(count));
    std::vector<Corner> corners;
    corners.reserve(std::size_t(count) * 3u);
    std::byte const* facet = p_bytes.data() + BINARY_PREAMBLE_BYTES;
    for (std::uint32_t i = 0u; i < count; ++i)
    {
        addFacet(corners,
                 readVector(facet),
                 readVector(facet + 12u),
                 readVector(facet + 24u),
                 readVector(facet + 36u));
        facet += BINARY_FACET_BYTES;
    }
    return corners;
}

Result<std::vector<Corner>> readAscii(std::span<const std::byte> p_bytes)
{
    const std::string_view text(reinterpret_cast<char const*>(p_bytes.data()),
                                p_bytes.size());
    std::istringstream in{ std::string(text) };
    std::string word;
    if (!(in >> word) || (word != "solid"))
    {
        return failure(
            "neither a binary STL (wrong size for its facet count) nor an "
            "ASCII one (no 'solid' keyword)");
    }

    std::vector<Corner> corners;
    compages::Vector3f normal(0.0f, 0.0f, 0.0f);
    std::array<compages::Vector3f, 3u> triangle;
    std::size_t in_triangle = 0u;
    while (in >> word)
    {
        if (word == "facet")
        {
            if (!(in >> word) || (word != "normal") ||
                !(in >> normal.x >> normal.y >> normal.z))
            {
                return failure("malformed 'facet normal' in STL");
            }
            in_triangle = 0u;
        }
        else if (word == "vertex")
        {
            compages::Vector3f& corner = triangle[in_triangle % 3u];
            if (!(in >> corner.x >> corner.y >> corner.z))
            {
                return failure("malformed 'vertex' in STL");
            }
            if (++in_triangle == 3u)
            {
                addFacet(
                    corners, normal, triangle[0], triangle[1], triangle[2]);
            }
            else if (in_triangle > 3u)
            {
                return failure("an STL facet has more than three "
                               "vertices");
            }
        }
        else if (word == "endfacet")
        {
            if (in_triangle != 3u)
            {
                return failure("an STL facet has fewer than three "
                               "vertices");
            }
        }
    }
    return corners;
}

} // namespace

Result<MeshAsset> parseStl(std::span<const std::byte> p_bytes)
{
    std::vector<Corner> corners;
    if (isBinary(p_bytes))
    {
        corners = readBinary(p_bytes);
    }
    else
    {
        auto ascii = readAscii(p_bytes);
        if (!ascii)
        {
            return failure(ascii.error());
        }
        corners = ascii.take();
    }
    if (corners.empty())
    {
        return failure("the STL holds no triangle");
    }

    MeshAsset mesh = merge(corners);
    if (compages::gpu::initialized())
    {
        COMPAGES_TRY(mesh.upload());
    }
    return mesh;
}

Result<MeshAsset> loadStl(std::filesystem::path const& p_path)
{
    std::ifstream file(p_path, std::ios::binary);
    if (!file)
    {
        return failure("cannot open the STL file '" + p_path.string() + "'");
    }
    const std::vector<char> content((std::istreambuf_iterator<char>(file)),
                                    std::istreambuf_iterator<char>());
    auto mesh = parseStl(std::as_bytes(std::span<const char>(content)));
    if (!mesh)
    {
        return failure("'" + p_path.string() + "': " + mesh.error());
    }
    return mesh;
}

} // namespace compages::renderer
