// SPDX-License-Identifier: GPL-3.0-or-later OR LicenseRef-Compages-Commercial
// Copyright (c) 2018-2026 Quentin Quadrat
//
// This file is part of Compages. It is available under the GNU GPL v3 or,
// for users who cannot use the GPL, under a commercial license.
// See LICENSING.md for details.


#include "GPUContext.hpp"

#include "Compages/GPU/GPU.hpp"
#include "Compages/Renderer/Components/MeshRenderer.hpp"
#include "Compages/Renderer/Import/UrdfLoader.hpp"
#include "Compages/Renderer/Scene/Scene.hpp"
#include "Compages/World/World.hpp"

#include <gmock/gmock.h>

#include <filesystem>
#include <fstream>

using namespace tests;

namespace
{

//! \brief A robot of two links: a red box and a sphere.
constexpr char const* TWO_SHAPES = R"(<robot name="bot">
  <material name="red"><color rgba="1 0 0 1"/></material>
  <link name="base">
    <visual><geometry><box size="0.2 0.3 0.4"/></geometry><material name="red"/></visual>
  </link>
  <link name="tip">
    <visual><geometry><sphere radius="0.1"/></geometry></visual>
  </link>
  <joint name="j" type="revolute">
    <parent link="base"/><child link="tip"/><axis xyz="0 0 1"/>
    <limit lower="-1" upper="1" velocity="1"/>
  </joint>
</robot>)";

//! \brief Counts the children of a link that carry a mesh.
std::size_t meshesUnder(compages::world::Entity p_link)
{
    std::size_t count = 0u;
    p_link.children(
        [&count](compages::world::Entity p_child)
        {
            if (p_child.has<compages::renderer::MeshRenderer>())
            {
                ++count;
            }
        });
    return count;
}

class UrdfVisualsTest: public GPUTest
{
protected:

    void SetUp() override
    {
        GPUTest::SetUp();
        if (IsSkipped())
        {
            return;
        }
        auto ready = compages::gpu::init(GPUContext::procAddress());
        ASSERT_TRUE(bool(ready)) << ready.error();
        m_path = std::filesystem::temp_directory_path() / "compages_two_shapes.urdf";
        std::ofstream(m_path) << TWO_SHAPES;
    }

    void TearDown() override
    {
        std::filesystem::remove(m_path);
        compages::gpu::shutdown();
        GPUTest::TearDown();
    }

    std::filesystem::path m_path;
};

} // namespace

// A World loaded without a Scene keeps the visuals as data and has no mesh;
// a Scene opened afterwards draws them, once.
TEST_F(UrdfVisualsTest, ASceneOpenedAfterTheLoadDrawsTheVisualsOnce)
{
    compages::world::World world;
    auto robot = compages::world::loadUrdf(world, m_path);
    ASSERT_TRUE(bool(robot)) << robot.error();
    compages::world::Entity base = robot.value().lookup("base");
    compages::world::Entity tip = robot.value().lookup("base/tip");
    ASSERT_TRUE(base.has<compages::world::UrdfVisuals>());
    EXPECT_EQ(base.get<compages::world::UrdfVisuals>().folder, m_path.parent_path());
    ASSERT_EQ(base.get<compages::world::UrdfVisuals>().visuals.size(), 1u);
    EXPECT_EQ(meshesUnder(base), 0u);

    compages::renderer::Scene scene(world);
    ASSERT_TRUE(bool(compages::renderer::drawUrdfVisuals(scene)));
    EXPECT_EQ(meshesUnder(base), 1u);
    EXPECT_EQ(meshesUnder(tip), 1u);
    std::size_t const living = world.living();

    ASSERT_TRUE(bool(compages::renderer::drawUrdfVisuals(scene)));
    EXPECT_EQ(world.living(), living);
}

// renderer::loadUrdf builds the same chain as world::loadUrdf, with the
// visuals drawn at once.
TEST_F(UrdfVisualsTest, LoadingWithASceneDrawsAtOnce)
{
    compages::world::World world;
    compages::renderer::Scene scene(world);
    auto robot = compages::renderer::loadUrdf(scene, m_path);
    ASSERT_TRUE(bool(robot)) << robot.error();
    EXPECT_EQ(meshesUnder(robot.value().lookup("base")), 1u);
    EXPECT_TRUE(robot.value().lookup("base").has<compages::renderer::UrdfVisualsDrawn>());
}
