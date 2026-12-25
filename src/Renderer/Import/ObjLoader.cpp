// SPDX-License-Identifier: GPL-3.0-or-later OR LicenseRef-Compages-Commercial
// Copyright (c) 2018-2026 Quentin Quadrat
//
// This file is part of Compages. It is available under the GNU GPL v3 or,
// for users who cannot use the GPL, under a commercial license.
// See LICENSING.md for details.

#include "Compages/Renderer/Import/ObjLoader.hpp"
#include "Compages/GPU/Device.hpp"
#include "Corners.hpp"

#include <array>
#include <charconv>
#include <fstream>
#include <iterator>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace compages::renderer
{

namespace
{

//! \brief Indices of one corner of a face, already turned into 0-based
//! positions in the arrays; no normal when the corner names none.
struct FaceCorner
{
    std::size_t position = 0u;
    std::optional<std::size_t> normal;
};

//! \brief An OBJ index (1-based, or negative from the end) as a 0-based one,
//! or nothing when it is 0 or outside the @p_count items read so far.
std::optional<std::size_t> resolveIndex(long p_index, std::size_t p_count)
{
    long const count = static_cast<long>(p_count);
    long const zero_based = (p_index < 0) ? (count + p_index) : (p_index - 1);
    if ((p_index == 0) || (zero_based < 0) || (zero_based >= count))
    {
        return std::nullopt;
    }
    return static_cast<std::size_t>(zero_based);
}

//! \brief A whole number of an OBJ face, or nothing when \p p_text is not one.
std::optional<long> readNumber(std::string_view p_text)
{
    long value = 0;
    auto const [end, error] =
        std::from_chars(p_text.data(), p_text.data() + p_text.size(), value);
    if ((error != std::errc()) || (end != p_text.data() + p_text.size()))
    {
        return std::nullopt;
    }
    return value;
}

//! \brief Read "v", "v/t", "v//n" or "v/t/n".
Result<FaceCorner> readCorner(std::string_view p_word,
                              std::size_t p_positions,
                              std::size_t p_normals,
                              std::size_t p_line)
{
    std::string const where = "OBJ line " + std::to_string(p_line) +
                              ": the vertex '" + std::string(p_word) + "'";
    std::size_t const first = p_word.find('/');
    std::optional<long> const index = readNumber(p_word.substr(0u, first));
    if (!index)
    {
        return failure(where + " is not a face vertex");
    }
    auto const position = resolveIndex(*index, p_positions);
    if (!position)
    {
        return failure(where + " names a position that does not exist");
    }
    FaceCorner corner{ *position, std::nullopt };
    if (first == std::string_view::npos)
    {
        return corner;
    }
    std::size_t const second = p_word.find('/', first + 1u);
    if ((second == std::string_view::npos) || (second + 1u == p_word.size()))
    {
        return corner;
    }
    std::optional<long> const normal = readNumber(p_word.substr(second + 1u));
    if (!normal)
    {
        return failure(where + " is not a face vertex");
    }
    corner.normal = resolveIndex(*normal, p_normals);
    if (!corner.normal)
    {
        return failure(where + " names a normal that does not exist");
    }
    return corner;
}

} // namespace

// -----------------------------------------------------------------------------
Result<MeshAsset> parseObj(std::string_view p_text)
{
    std::vector<compages::Vector3f> positions;
    std::vector<compages::Vector3f> normals;
    std::vector<import::Corner> corners;
    std::istringstream lines{ std::string(p_text) };
    std::string line;
    std::size_t number = 0u;
    while (std::getline(lines, line))
    {
        ++number;
        std::istringstream in(line);
        std::string keyword;
        if (!(in >> keyword) || keyword.starts_with('#'))
        {
            continue;
        }
        if ((keyword == "v") || (keyword == "vn"))
        {
            compages::Vector3f value;
            if (!(in >> value.x >> value.y >> value.z))
            {
                return failure("OBJ line " + std::to_string(number) + ": '" +
                               keyword + "' needs three numbers");
            }
            (keyword == "v" ? positions : normals).push_back(value);
        }
        else if (keyword == "f")
        {
            std::vector<FaceCorner> face;
            std::string word;
            while (in >> word)
            {
                auto corner =
                    readCorner(word, positions.size(), normals.size(), number);
                if (!corner)
                {
                    return failure(corner.error());
                }
                face.push_back(corner.take());
            }
            if (face.size() < 3u)
            {
                return failure("OBJ line " + std::to_string(number) +
                               ": a face needs three vertices");
            }
            // A fan from the first corner.
            for (std::size_t i = 1u; i + 1u < face.size(); ++i)
            {
                std::array<FaceCorner const*, 3u> const triangle = {
                    &face[0], &face[i], &face[i + 1u]
                };
                bool const has_normals = triangle[0]->normal &&
                                         triangle[1]->normal &&
                                         triangle[2]->normal;
                if (!has_normals)
                {
                    import::addFacet(corners,
                                     compages::Vector3f(0.0f, 0.0f, 0.0f),
                                     positions[triangle[0]->position],
                                     positions[triangle[1]->position],
                                     positions[triangle[2]->position]);
                    continue;
                }
                for (FaceCorner const* corner : triangle)
                {
                    corners.push_back(
                        import::Corner{ positions[corner->position],
                                        compages::vector::normalize(
                                            normals[*corner->normal]) });
                }
            }
        }
        // o, g, s, vt, mtllib, usemtl, l, p: not needed for the shape.
    }
    if (corners.empty())
    {
        return failure("the OBJ holds no face");
    }
    MeshAsset mesh = import::merge(corners);
    if (compages::gpu::initialized())
    {
        COMPAGES_TRY(mesh.upload());
    }
    return mesh;
}

// -----------------------------------------------------------------------------
Result<MeshAsset> loadObj(std::filesystem::path const& p_path)
{
    std::ifstream file(p_path, std::ios::binary);
    if (!file)
    {
        return failure("cannot open the OBJ file '" + p_path.string() + "'");
    }
    std::string const text((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
    auto mesh = parseObj(text);
    if (!mesh)
    {
        return failure("'" + p_path.string() + "': " + mesh.error());
    }
    return mesh;
}

} // namespace compages::renderer
