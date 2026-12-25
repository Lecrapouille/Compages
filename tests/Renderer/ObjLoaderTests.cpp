// SPDX-License-Identifier: GPL-3.0-or-later OR LicenseRef-Compages-Commercial
// Copyright (c) 2018-2026 Quentin Quadrat
//
// This file is part of Compages. It is available under the GNU GPL v3 or,
// for users who cannot use the GPL, under a commercial license.
// See LICENSING.md for details.

#include "main.hpp"

#include "Compages/Renderer/Import/ObjLoader.hpp"

#include <filesystem>
#include <fstream>
#include <string>

TEST(ObjLoader, CutsAQuadIntoTwoTrianglesWithFlatNormals)
{
    // One face of four corners, no vn: two triangles sharing a diagonal,
    // the normal of the face (+z) on each corner.
    auto mesh =
        compages::renderer::parseObj("# a unit square\n"
                                     "o square\n"
                                     "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\n"
                                     "usemtl grey\n"
                                     "f 1 2 3 4\n");
    ASSERT_TRUE(bool(mesh)) << mesh.error();
    EXPECT_EQ(mesh.value().source_indices.size(), 6u);
    EXPECT_EQ(mesh.value().source_vertices.size(), 4u);
    for (compages::renderer::MeshVertex const& vertex :
         mesh.value().source_vertices)
    {
        EXPECT_NEAR(vertex.normal.z, 1.0f, 1.0e-6f);
    }
    EXPECT_NEAR(mesh.value().local_bounds.max.x, 1.0f, 1.0e-6f);
    EXPECT_NEAR(mesh.value().local_bounds.max.y, 1.0f, 1.0e-6f);
}

TEST(ObjLoader, ReadsNormalsTextureCornersAndNegativeIndices)
{
    // v/t/n and v//n corners, indices counted from the end: the normals of
    // the file are kept (here -z, against the winding).
    auto mesh = compages::renderer::parseObj("v 0 0 0\nv 1 0 0\nv 0 1 0\n"
                                             "vt 0 0\nvn 0 0 -2\n"
                                             "f -3/1/1 -2//1 -1/1/-1\n");
    ASSERT_TRUE(bool(mesh)) << mesh.error();
    ASSERT_EQ(mesh.value().source_vertices.size(), 3u);
    for (compages::renderer::MeshVertex const& vertex :
         mesh.value().source_vertices)
    {
        EXPECT_NEAR(vertex.normal.z, -1.0f, 1.0e-6f);
    }
}

TEST(ObjLoader, SaysWhichLineIsWrong)
{
    auto missing = compages::renderer::parseObj("v 0 0 0\nv 1 0 0\nf 1 2 3\n");
    ASSERT_FALSE(bool(missing));
    EXPECT_NE(missing.error().find("line 3"), std::string::npos)
        << missing.error();
    EXPECT_NE(missing.error().find("position that does not exist"),
              std::string::npos);

    auto word = compages::renderer::parseObj("v 0 0 0\nf 1 a 1\n");
    ASSERT_FALSE(bool(word));
    EXPECT_NE(word.error().find("is not a face vertex"), std::string::npos)
        << word.error();

    EXPECT_FALSE(bool(compages::renderer::parseObj("v 0 0 0\n")));
}

TEST(ObjLoader, LoadsAFile)
{
    std::filesystem::path const path =
        std::filesystem::temp_directory_path() / "compages_triangle.obj";
    {
        std::ofstream file(path);
        file << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    }
    auto mesh = compages::renderer::loadObj(path);
    std::filesystem::remove(path);
    ASSERT_TRUE(bool(mesh)) << mesh.error();
    EXPECT_EQ(mesh.value().source_indices.size(), 3u);
    EXPECT_FALSE(bool(compages::renderer::loadObj(path)));
}
