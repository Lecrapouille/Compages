// SPDX-License-Identifier: GPL-3.0-or-later OR LicenseRef-Compages-Commercial
// Copyright (c) 2018-2026 Quentin Quadrat
//
// This file is part of Compages. It is available under the GNU GPL v3 or,
// for users who cannot use the GPL, under a commercial license.
// See LICENSING.md for details.

#include "Corners.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <unordered_map>

namespace compages::renderer::import
{

namespace
{

// ****************************************************************************
//! \brief The six floats of a corner, compared and hashed bit for bit.
// ****************************************************************************
struct CornerKey
{
    std::array<std::uint32_t, 6u> bits;

    explicit CornerKey(Corner const& p_corner)
    {
        const std::array<float, 6u> values = {
            p_corner.position.x, p_corner.position.y, p_corner.position.z,
            p_corner.normal.x,   p_corner.normal.y,   p_corner.normal.z
        };
        std::memcpy(bits.data(), values.data(), sizeof(values));
    }

    bool operator==(CornerKey const& p_other) const = default;
};

struct CornerHash
{
    std::size_t operator()(CornerKey const& p_key) const
    {
        std::size_t seed = 0u;
        for (std::uint32_t const word : p_key.bits)
        {
            seed ^=
                std::size_t(word) + 0x9e3779b9u + (seed << 6u) + (seed >> 2u);
        }
        return seed;
    }
};

} // namespace

//! \brief The normal of the facet, or that of its triangle when the file
//! stored a null one.
compages::Vector3f facetNormal(compages::Vector3f const& p_stored,
                               compages::Vector3f const& p_a,
                               compages::Vector3f const& p_b,
                               compages::Vector3f const& p_c)
{
    constexpr float TINY = 1e-12f;
    if (compages::vector::squaredNorm(p_stored) > TINY)
    {
        return compages::vector::normalize(p_stored);
    }
    const compages::Vector3f computed =
        compages::vector::cross(p_b - p_a, p_c - p_a);
    if (compages::vector::squaredNorm(computed) > TINY)
    {
        return compages::vector::normalize(computed);
    }
    return compages::Vector3f(0.0f, 0.0f, 1.0f);
}

void addFacet(std::vector<Corner>& p_corners,
              compages::Vector3f const& p_normal,
              compages::Vector3f const& p_a,
              compages::Vector3f const& p_b,
              compages::Vector3f const& p_c)
{
    const compages::Vector3f normal = facetNormal(p_normal, p_a, p_b, p_c);
    p_corners.push_back(Corner{ p_a, normal });
    p_corners.push_back(Corner{ p_b, normal });
    p_corners.push_back(Corner{ p_c, normal });
}

MeshAsset merge(std::vector<Corner> const& p_corners)
{
    MeshAsset mesh;
    std::unordered_map<CornerKey, std::uint32_t, CornerHash> seen;
    seen.reserve(p_corners.size());
    mesh.source_indices.reserve(p_corners.size());
    compages::AABB bounds;
    for (Corner const& corner : p_corners)
    {
        const auto [slot, added] = seen.try_emplace(
            CornerKey(corner),
            static_cast<std::uint32_t>(mesh.source_vertices.size()));
        if (added)
        {
            MeshVertex vertex;
            vertex.position = corner.position;
            vertex.normal = corner.normal;
            mesh.source_vertices.push_back(vertex);
            bounds.expand(corner.position);
        }
        mesh.source_indices.push_back(slot->second);
    }
    mesh.index_count = mesh.source_indices.size();
    mesh.local_bounds = bounds;
    return mesh;
}

} // namespace compages::renderer::import
