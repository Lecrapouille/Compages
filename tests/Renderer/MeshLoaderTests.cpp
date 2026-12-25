// SPDX-License-Identifier: GPL-3.0-or-later OR LicenseRef-Compages-Commercial
// Copyright (c) 2018-2026 Quentin Quadrat
//
// This file is part of Compages. It is available under the GNU GPL v3 or,
// for users who cannot use the GPL, under a commercial license.
// See LICENSING.md for details.

#include "main.hpp"

#include "Compages/Renderer/Import/MeshLoader.hpp"

#include <filesystem>
#include <fstream>
#include <string>

TEST(MeshLoader, ChoosesTheReaderByTheExtensionInAnyCase)
{
    EXPECT_TRUE(compages::renderer::isMeshFile("arm.stl"));
    EXPECT_TRUE(compages::renderer::isMeshFile("meshes/ARM.Obj"));
    EXPECT_TRUE(compages::renderer::isMeshFile("base.DAE"));
    EXPECT_FALSE(compages::renderer::isMeshFile("duck.glb"));
    EXPECT_FALSE(compages::renderer::isMeshFile("robot.urdf"));
    EXPECT_FALSE(compages::renderer::isMeshFile("no_extension"));
    EXPECT_EQ(compages::renderer::meshExtensions().size(), 3u);

    // An upper case OBJ goes to the OBJ reader.
    std::filesystem::path const path =
        std::filesystem::temp_directory_path() / "compages_triangle.OBJ";
    {
        std::ofstream file(path);
        file << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    }
    auto mesh = compages::renderer::loadMesh(path);
    std::filesystem::remove(path);
    ASSERT_TRUE(bool(mesh)) << mesh.error();
    EXPECT_EQ(mesh.value().source_indices.size(), 3u);
}

TEST(MeshLoader, ListsTheFormatsOfAnUnknownFile)
{
    auto mesh = compages::renderer::loadMesh("duck.glb");
    ASSERT_FALSE(bool(mesh));
    EXPECT_NE(mesh.error().find(".stl .obj .dae"), std::string::npos) << mesh.error();
}
