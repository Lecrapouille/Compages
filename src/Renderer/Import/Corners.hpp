// SPDX-License-Identifier: GPL-3.0-or-later OR LicenseRef-Compages-Commercial
// Copyright (c) 2018-2026 Quentin Quadrat
//
// This file is part of Compages. It is available under the GNU GPL v3 or,
// for users who cannot use the GPL, under a commercial license.
// See LICENSING.md for details.

#pragma once

#include "Compages/Renderer/Assets/MeshAsset.hpp"

#include <vector>

// ****************************************************************************
//! \file Corners.hpp
//! \brief What the mesh readers of triangles share (STL, OBJ, COLLADA): a list
//! of corners, three per triangle, merged into an indexed mesh.
// ****************************************************************************

namespace compages::renderer::import
{

// ****************************************************************************
//! \brief One corner of a triangle as read from a file, before merging.
// ****************************************************************************
struct Corner
{
    compages::Vector3f position;
    compages::Vector3f normal;
};

//! \brief \p p_stored normalized, or the normal of the triangle when the file
//! stored a null one (+z for a triangle without area).
compages::Vector3f facetNormal(compages::Vector3f const& p_stored,
                               compages::Vector3f const& p_a,
                               compages::Vector3f const& p_b,
                               compages::Vector3f const& p_c);

//! \brief Add the three corners of a triangle, all with the normal of
//! facetNormal().
void addFacet(std::vector<Corner>& p_corners,
              compages::Vector3f const& p_normal,
              compages::Vector3f const& p_a,
              compages::Vector3f const& p_b,
              compages::Vector3f const& p_c);

//! \brief An indexed mesh of the corners. Corners with the same position and
//! the same normal, bit for bit, share one vertex: the flat faces of a CAD
//! part share their vertices, its sharp edges keep one normal per face. Not
//! sent to the GPU.
MeshAsset merge(std::vector<Corner> const& p_corners);

} // namespace compages::renderer::import
