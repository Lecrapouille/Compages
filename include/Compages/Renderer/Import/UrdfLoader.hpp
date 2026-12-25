// SPDX-License-Identifier: GPL-3.0-or-later OR LicenseRef-Compages-Commercial
// Copyright (c) 2018-2026 Quentin Quadrat
//
// This file is part of Compages. It is available under the GNU GPL v3 or,
// for users who cannot use the GPL, under a commercial license.
// See LICENSING.md for details.

#pragma once

#include "Compages/Core/Result.hpp"
#include "Compages/World/Import/UrdfLoader.hpp"

#include <filesystem>
#include <string>

namespace compages::renderer
{

class Scene;

// ****************************************************************************
//! \brief A URDF robot with the visuals of its links: STL meshes, glTF
//! models, boxes, cylinders and spheres, in the colour of their URDF material.
//! Mesh paths are relative to the URDF file, or absolute; a name with a
//! scheme (package://, file://) is an error: resolve it before.
//! What Scene::loadFile() does for a ".urdf" file.
//!
//! The chain and its visuals as data are built by compages::world::loadUrdf();
//! this then draws the visuals (drawUrdfVisuals). Without a picture, use
//! compages::world::loadUrdf() alone. On failure nothing is left.
//!
//! \code
//! auto robot = compages::renderer::loadUrdf(scene, "irb2400.urdf");
//! \endcode
// ****************************************************************************
//! \brief Tag of a link whose UrdfVisuals drawUrdfVisuals() already drew.
struct UrdfVisualsDrawn
{
    //! \brief Not read: EnTT stores no value of an empty type, and
    //! World::set() returns a reference to the stored value.
    bool drawn = true;
};

// ****************************************************************************
//! \brief Draw the visuals that compages::world::loadUrdf() kept in the World
//! (UrdfVisuals components) and that no call drew yet: each visual becomes
//! a child entity of its link, with a mesh or a shape.
//!
//! Why: the World of a simulation is built the same way with or without a
//! picture. A program that opens a Scene on a World already full of robots
//! calls this once; call it again after loading more robots. Each link is
//! drawn once (tag UrdfVisualsDrawn), so a second call draws only the new
//! ones. An STL file used by several links is read once per call.
//!
//! Limits: the visual entities and their mesh assets belong to this Scene.
//! A link already drawn by another Scene on the same World is not drawn
//! again. On failure (a mesh file that cannot be read), the links before it
//! are drawn and tagged, the others are not.
//!
//! \code
//! auto robot = compages::world::loadUrdf(scene.world(), "irb2400.urdf");
//! COMPAGES_TRY(compages::renderer::drawUrdfVisuals(scene));
//! \endcode
// ****************************************************************************
[[nodiscard]] Status drawUrdfVisuals(Scene& p_scene);

// ****************************************************************************
//! \brief A URDF robot with the visuals of its links, drawn at once.
// ****************************************************************************
[[nodiscard]] Result<compages::world::Entity>
loadUrdf(Scene& p_scene,
         std::filesystem::path const& p_path,
         compages::world::EntityId p_parent = {});

} // namespace compages::renderer
