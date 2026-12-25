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
//! \brief Read a COLLADA file (.dae) into one indexed mesh.
//!
//! The visual meshes of many ROS robots are COLLADA files. The reader keeps
//! the shape, in metres, with z up, as the URDF frames expect:
//! - the triangles of each geometry (\c triangles, \c polylist, \c polygons;
//!   a polygon is cut into triangles from its first corner), with their
//!   normals when the file gives them, else the normal of each triangle;
//! - the nodes of the visual scene, with their \c matrix, \c translate,
//!   \c rotate and \c scale, and \c instance_node, so that each part is where
//!   the file places it; a file without a visual scene gives its geometries
//!   as they are;
//! - the unit of the file (\c unit \c meter) and its up axis (\c Y_UP is
//!   turned to z up, as ROS does).
//!
//! Limits: the materials, the textures, the lines and the animations are
//! skipped; the look comes from the caller (the colour of a URDF link). All
//! the parts become one mesh. The mesh is sent to the GPU when a device
//! exists.
//!
//! \code
//! auto mesh = compages::renderer::loadCollada("meshes/visual/base.dae");
//! if (mesh) { scene.mesh(mesh.take(), "Base"); }
//! \endcode
// ****************************************************************************
[[nodiscard]] Result<MeshAsset>
loadCollada(std::filesystem::path const& p_path);

//! \brief Same, from the text of a file already in memory.
[[nodiscard]] Result<MeshAsset> parseCollada(std::string_view p_text);

} // namespace compages::renderer
