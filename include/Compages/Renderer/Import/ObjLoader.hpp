// SPDX-License-Identifier: GPL-3.0-or-later OR LicenseRef-Compages-Commercial
// Copyright (c) 2018-2026 Quentin Quadrat
//
// This file is part of Compages. It is available under the GNU GPL v3 or,
// for users who cannot use the GPL, under a commercial license.
// See LICENSING.md for details.

#pragma once

#include "Compages/Core/Result.hpp"
#include "Compages/Renderer/Assets/MeshAsset.hpp"

#include <filesystem>
#include <string_view>

namespace compages::renderer
{

// ****************************************************************************
//! \brief Read a Wavefront OBJ file into one indexed mesh.
//!
//! Many robot descriptions (ROS packages, MuJoCo models) give their parts as
//! OBJ files. The reader keeps the shape: the positions (\c v), the normals
//! (\c vn) and the faces (\c f, with \c v, \c v/t, \c v//n or \c v/t/n
//! corners, negative indices counted from the end). A face with more than
//! three corners is cut into triangles from its first corner, which is right
//! for the convex faces that CAD tools write. A face without normals gets the
//! normal of each triangle (flat shading). All the objects and groups of the
//! file become one mesh.
//!
//! Limits: the materials (\c mtllib, \c usemtl), the texture coordinates and
//! the smoothing groups are skipped; the look comes from the caller (the
//! colour of a URDF link). The mesh is sent to the GPU when a device exists.
//!
//! \code
//! auto mesh = compages::renderer::loadObj("meshes/forearm.obj");
//! if (mesh) { scene.mesh(mesh.take(), "Forearm"); }
//! \endcode
// ****************************************************************************
[[nodiscard]] Result<MeshAsset> loadObj(std::filesystem::path const& p_path);

//! \brief Same, from the text of a file already in memory.
[[nodiscard]] Result<MeshAsset> parseObj(std::string_view p_text);

} // namespace compages::renderer
