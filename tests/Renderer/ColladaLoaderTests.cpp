// SPDX-License-Identifier: GPL-3.0-or-later OR LicenseRef-Compages-Commercial
// Copyright (c) 2018-2026 Quentin Quadrat
//
// This file is part of Compages. It is available under the GNU GPL v3 or,
// for users who cannot use the GPL, under a commercial license.
// See LICENSING.md for details.

#include "main.hpp"

#include "Compages/Renderer/Import/ColladaLoader.hpp"

#include <filesystem>
#include <fstream>
#include <string>

namespace
{

//! \brief A COLLADA file with one geometry: \p p_primitive, over the points
//! (0,0,0) (1,0,0) (1,1,0) (0,1,0), normals +z, placed by \p p_scene.
std::string collada(std::string const& p_asset,
                    std::string const& p_primitive,
                    std::string const& p_scene)
{
    return R"(<?xml version="1.0"?>
<COLLADA xmlns="http://www.collada.org/2005/11/COLLADASchema" version="1.4.1">
  <asset>)" +
           p_asset + R"(</asset>
  <library_geometries>
    <geometry id="square">
      <mesh>
        <source id="square-positions">
          <float_array id="square-positions-array" count="12">0 0 0 1 0 0 1 1 0 0 1 0</float_array>
          <technique_common><accessor source="#square-positions-array" count="4" stride="3"/></technique_common>
        </source>
        <source id="square-normals">
          <float_array id="square-normals-array" count="3">0 0 1</float_array>
          <technique_common><accessor source="#square-normals-array" count="1" stride="3"/></technique_common>
        </source>
        <vertices id="square-vertices">
          <input semantic="POSITION" source="#square-positions"/>
        </vertices>
        )" +
           p_primitive + R"(
      </mesh>
    </geometry>
  </library_geometries>
  )" + p_scene +
           R"(
</COLLADA>
)";
}

constexpr char const* POLYLIST = R"(<polylist count="1">
  <input semantic="VERTEX" source="#square-vertices" offset="0"/>
  <input semantic="NORMAL" source="#square-normals" offset="1"/>
  <vcount>4</vcount>
  <p>0 0 1 0 2 0 3 0</p>
</polylist>)";

} // namespace

TEST(ColladaLoader, ReadsAPolylistWithItsNormals)
{
    // No visual scene: the geometry as it is. One quad, two triangles.
    auto mesh = compages::renderer::parseCollada(collada("", POLYLIST, ""));
    ASSERT_TRUE(bool(mesh)) << mesh.error();
    EXPECT_EQ(mesh.value().source_indices.size(), 6u);
    EXPECT_EQ(mesh.value().source_vertices.size(), 4u);
    for (compages::renderer::MeshVertex const& vertex :
         mesh.value().source_vertices)
    {
        EXPECT_NEAR(vertex.normal.z, 1.0f, 1.0e-6f);
    }
}

TEST(ColladaLoader, PlacesTheNodesInMetresWithZUp)
{
    // Millimetres, y up, a node moved by 1000 along x: the square ends at
    // 1 m to 1.001 m along x, stands in the xz plane, and faces -y.
    std::string const asset =
        R"(<unit name="millimeter" meter="0.001"/><up_axis>Y_UP</up_axis>)";
    std::string const triangles = R"(<triangles count="2">
  <input semantic="VERTEX" source="#square-vertices" offset="0"/>
  <input semantic="NORMAL" source="#square-normals" offset="1"/>
  <p>0 0 1 0 2 0 0 0 2 0 3 0</p>
</triangles>)";
    std::string const scene = R"(<library_visual_scenes>
    <visual_scene id="scene">
      <node id="part"><translate>1000 0 0</translate>
        <instance_geometry url="#square"/>
      </node>
    </visual_scene>
  </library_visual_scenes>
  <scene><instance_visual_scene url="#scene"/></scene>)";
    auto mesh =
        compages::renderer::parseCollada(collada(asset, triangles, scene));
    ASSERT_TRUE(bool(mesh)) << mesh.error();
    compages::AABB const& box = mesh.value().local_bounds;
    EXPECT_NEAR(box.min.x, 1.0f, 1.0e-6f);
    EXPECT_NEAR(box.max.x, 1.001f, 1.0e-6f);
    EXPECT_NEAR(box.max.y, 0.0f, 1.0e-6f);
    EXPECT_NEAR(box.max.z, 0.001f, 1.0e-6f);
    for (compages::renderer::MeshVertex const& vertex :
         mesh.value().source_vertices)
    {
        EXPECT_NEAR(vertex.normal.y, -1.0f, 1.0e-6f);
    }
}

TEST(ColladaLoader, SaysWhatIsWrong)
{
    EXPECT_FALSE(bool(compages::renderer::parseCollada("not xml <")));
    auto other =
        compages::renderer::parseCollada("<?xml version=\"1.0\"?><robot/>");
    ASSERT_FALSE(bool(other));
    EXPECT_NE(other.error().find("not a COLLADA file"), std::string::npos);

    std::string const scene = R"(<library_visual_scenes><visual_scene id="s">
      <node><instance_geometry url="#nothing"/></node></visual_scene></library_visual_scenes>)";
    auto missing =
        compages::renderer::parseCollada(collada("", POLYLIST, scene));
    ASSERT_FALSE(bool(missing));
    EXPECT_NE(missing.error().find("#nothing"), std::string::npos)
        << missing.error();
}

TEST(ColladaLoader, LoadsAFile)
{
    std::filesystem::path const path =
        std::filesystem::temp_directory_path() / "compages_square.dae";
    {
        std::ofstream file(path);
        file << collada("", POLYLIST, "");
    }
    auto mesh = compages::renderer::loadCollada(path);
    std::filesystem::remove(path);
    ASSERT_TRUE(bool(mesh)) << mesh.error();
    EXPECT_EQ(mesh.value().source_indices.size(), 6u);
}
