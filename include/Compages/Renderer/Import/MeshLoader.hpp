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
#include <span>
#include <string_view>

namespace compages::renderer
{

// ****************************************************************************
//! \brief Read a mesh file of any format that holds one mesh: STL, OBJ or
//! COLLADA, chosen by the extension of the file (any case).
//!
//! Why: Scene::loadFile and the URDF visuals both read these files. One table
//! of formats (in MeshLoader.cpp) keeps them in step: a new format is one line
//! of the table, and the error of an unknown file lists what is read.
//!
//! glTF is not in the table: a glTF file is a whole model (nodes, materials,
//! animations), loaded by AssetManager::loadFile. The search walks a fixed
//! table of a few entries, without allocation.
//!
//! \code
//! if (compages::renderer::isMeshFile(path))
//! {
//!     auto mesh = compages::renderer::loadMesh(path);
//!     if (mesh) { scene.mesh(mesh.take(), "Part"); }
//! }
//! \endcode
// ****************************************************************************
[[nodiscard]] Result<MeshAsset> loadMesh(std::filesystem::path const& p_path);

//! \brief True when loadMesh() reads files with the extension of \p p_path.
[[nodiscard]] bool isMeshFile(std::filesystem::path const& p_path);

//! \brief The extensions that loadMesh() reads, lower case with their dot
//! (".stl"...), for a message or a file dialog.
[[nodiscard]] std::span<std::string_view const> meshExtensions();

} // namespace compages::renderer
