// SPDX-License-Identifier: GPL-3.0-or-later OR LicenseRef-Compages-Commercial
// Copyright (c) 2018-2026 Quentin Quadrat
//
// This file is part of Compages. It is available under the GNU GPL v3 or,
// for users who cannot use the GPL, under a commercial license.
// See LICENSING.md for details.

#pragma once

#include "Compages/Core/Matrix.hpp"
#include "Compages/World/Spatial/SpatialGraph.hpp"

#include <vector>

namespace compages::world
{

class TransformStore;

// ****************************************************************************
//! \brief Turns local TRS values into up-to-date world matrices.
//!
//! Walks the graph parents-before-children and recomputes the world matrix of
//! every node whose local pose changed or whose ancestor's pose changed. Nodes
//! that stay dirty because their ancestor changed are marked dirty in the same
//! pass, so the walk itself is what makes the descendant propagation work: no
//! separate up-front sweep of the graph.
//!
//! The composition is the standard TRS one used by Three.js and Unity:
//! \code
//! WorldMatrix(root)  = LocalMatrix(root)
//! WorldMatrix(child) = WorldMatrix(parent) * LocalMatrix(child)
//! \endcode
//! Scale is included in \c localMatrix() and therefore inherited by
//! children through this multiplication.
//!
//! The walk uses an explicit stack, not recursion, so a very deep chain
//! cannot overflow the call stack. The system keeps this stack between two
//! passes: a pass reuses its memory and allocates nothing once the stack
//! has grown to the size the graph needs. This matters for a program that
//! updates the world at each control period (a robot, a physics loop) and
//! must not allocate there.
//!
//! The stack is the only state, and it is empty between two passes. Two
//! Worlds can share one system for as long as one is running \c update() at
//! a time; never call \c update() from two threads at once.
//!
//! \code
//! compages::world::TransformSystem sys;
//! sys.update(world.spatial(), world.transforms());
//! \endcode
// ****************************************************************************
class TransformSystem
{
public:

    // ------------------------------------------------------------------------
    //! \brief Recompute every dirty world matrix.
    //!
    //! \param[in] p_graph the spatial graph to walk.
    //! \param[in,out] p_transforms the store to read locals from and write
    //! world matrices into.
    // ------------------------------------------------------------------------
    void update(SpatialGraph const& p_graph, TransformStore& p_transforms) const;

private:

    //! \brief A node waiting to be visited, with what its parent left for it.
    struct Pending
    {
        NodeId node;
        compages::Matrix44f parent_world;
        bool parent_was_dirty;
    };

    //! \brief Nodes still to visit. Kept between passes for its memory only:
    //! \c update() leaves it empty. \c mutable because \c update() changes
    //! no observable state of the system.
    mutable std::vector<Pending> m_stack;
};

} // namespace compages::world
