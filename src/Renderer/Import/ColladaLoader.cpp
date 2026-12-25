// SPDX-License-Identifier: GPL-3.0-or-later OR LicenseRef-Compages-Commercial
// Copyright (c) 2018-2026 Quentin Quadrat
//
// This file is part of Compages. It is available under the GNU GPL v3 or,
// for users who cannot use the GPL, under a commercial license.
// See LICENSING.md for details.

#include "Compages/Renderer/Import/ColladaLoader.hpp"
#include "Compages/GPU/Device.hpp"
#include "Corners.hpp"

#include <pugixml.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iterator>
#include <numbers>
#include <optional>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace compages::renderer
{

namespace
{

//! \brief A 4x4 matrix, row major, in double: the transforms of the nodes
//! are multiplied down the tree before the corners become floats.
using Matrix = std::array<double, 16u>;

constexpr Matrix IDENTITY = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };

//! \brief \p p_a times \p p_b.
Matrix multiply(Matrix const& p_a, Matrix const& p_b)
{
    Matrix result{};
    for (std::size_t row = 0u; row < 4u; ++row)
    {
        for (std::size_t column = 0u; column < 4u; ++column)
        {
            double sum = 0.0;
            for (std::size_t k = 0u; k < 4u; ++k)
            {
                sum += p_a[row * 4u + k] * p_b[k * 4u + column];
            }
            result[row * 4u + column] = sum;
        }
    }
    return result;
}

//! \brief The point \p p_point moved by \p p_matrix.
compages::Vector3f transformPoint(Matrix const& p_matrix,
                                  compages::Vector3f const& p_point)
{
    double const x = double(p_point.x);
    double const y = double(p_point.y);
    double const z = double(p_point.z);
    std::array<double, 3u> out{};
    for (std::size_t row = 0u; row < 3u; ++row)
    {
        out[row] = p_matrix[row * 4u + 0u] * x + p_matrix[row * 4u + 1u] * y +
                   p_matrix[row * 4u + 2u] * z + p_matrix[row * 4u + 3u];
    }
    return compages::Vector3f(float(out[0]), float(out[1]), float(out[2]));
}

//! \brief The inverse transpose of the 3x3 part of \p p_matrix: it turns the
//! normals, also under a scale that is not the same on each axis.
std::array<double, 9u> normalMatrix(Matrix const& p_matrix)
{
    auto const m = [&](std::size_t r, std::size_t c)
    { return p_matrix[r * 4u + c]; };
    std::array<double, 9u> cofactor = {
        m(1, 1) * m(2, 2) - m(1, 2) * m(2, 1),
        m(1, 2) * m(2, 0) - m(1, 0) * m(2, 2),
        m(1, 0) * m(2, 1) - m(1, 1) * m(2, 0),
        m(0, 2) * m(2, 1) - m(0, 1) * m(2, 2),
        m(0, 0) * m(2, 2) - m(0, 2) * m(2, 0),
        m(0, 1) * m(2, 0) - m(0, 0) * m(2, 1),
        m(0, 1) * m(1, 2) - m(0, 2) * m(1, 1),
        m(0, 2) * m(1, 0) - m(0, 0) * m(1, 2),
        m(0, 0) * m(1, 1) - m(0, 1) * m(1, 0),
    };
    // The cofactor matrix is the inverse transpose times the determinant;
    // only the direction of a normal counts, so the sign of the determinant
    // is enough.
    double const determinant =
        m(0, 0) * cofactor[0] + m(0, 1) * cofactor[1] + m(0, 2) * cofactor[2];
    double const sign = determinant < 0.0 ? -1.0 : 1.0;
    for (double& value : cofactor)
    {
        value *= sign;
    }
    return cofactor;
}

//! \brief The normal \p p_normal turned by \p p_matrix (from normalMatrix()).
compages::Vector3f transformNormal(std::array<double, 9u> const& p_matrix,
                                   compages::Vector3f const& p_normal)
{
    double const x = double(p_normal.x);
    double const y = double(p_normal.y);
    double const z = double(p_normal.z);
    std::array<double, 3u> const turned = {
        p_matrix[0] * x + p_matrix[1] * y + p_matrix[2] * z,
        p_matrix[3] * x + p_matrix[4] * y + p_matrix[5] * z,
        p_matrix[6] * x + p_matrix[7] * y + p_matrix[8] * z,
    };
    // In double: a file in millimetres makes this matrix about 1e-6 times the
    // turn, which a float threshold would take for a null normal.
    double const norm = std::sqrt(
        turned[0] * turned[0] + turned[1] * turned[1] + turned[2] * turned[2]);
    if (!(norm > 0.0))
    {
        return compages::Vector3f(0.0f, 0.0f, 0.0f);
    }
    return compages::Vector3f(float(turned[0] / norm),
                              float(turned[1] / norm),
                              float(turned[2] / norm));
}

//! \brief The numbers of the text of \p p_node.
std::vector<double> numbers(pugi::xml_node p_node)
{
    std::vector<double> values;
    std::istringstream in(p_node.child_value());
    double value = 0.0;
    while (in >> value)
    {
        values.push_back(value);
    }
    return values;
}

//! \brief The transform of a node: its matrix, translate, rotate and scale
//! children, in the order of the file.
Matrix localTransform(pugi::xml_node p_node)
{
    Matrix result = IDENTITY;
    for (pugi::xml_node child : p_node.children())
    {
        std::string_view const name = child.name();
        std::vector<double> const v = numbers(child);
        Matrix step = IDENTITY;
        if ((name == "matrix") && (v.size() == 16u))
        {
            std::copy(v.begin(), v.end(), step.begin());
        }
        else if ((name == "translate") && (v.size() == 3u))
        {
            step[3] = v[0];
            step[7] = v[1];
            step[11] = v[2];
        }
        else if ((name == "scale") && (v.size() == 3u))
        {
            step[0] = v[0];
            step[5] = v[1];
            step[10] = v[2];
        }
        else if ((name == "rotate") && (v.size() == 4u))
        {
            double const norm =
                std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
            if (norm <= 0.0)
            {
                continue;
            }
            double const x = v[0] / norm;
            double const y = v[1] / norm;
            double const z = v[2] / norm;
            double const angle = v[3] * std::numbers::pi / 180.0;
            double const c = std::cos(angle);
            double const s = std::sin(angle);
            double const t = 1.0 - c;
            step = { t * x * x + c,
                     t * x * y - s * z,
                     t * x * z + s * y,
                     0,
                     t * x * y + s * z,
                     t * y * y + c,
                     t * y * z - s * x,
                     0,
                     t * x * z - s * y,
                     t * y * z + s * x,
                     t * z * z + c,
                     0,
                     0,
                     0,
                     0,
                     1 };
        }
        else
        {
            continue;
        }
        result = multiply(result, step);
    }
    return result;
}

//! \brief The id named by a url "#id".
std::string target(char const* p_url)
{
    std::string_view const url(p_url);
    return std::string(url.starts_with('#') ? url.substr(1u) : url);
}

//! \brief Reads the COLLADA document and fills the corners.
class Reader
{
public:

    explicit Reader(pugi::xml_node p_root) : m_root(p_root)
    {
        for (pugi::xpath_node const& found : m_root.select_nodes("//*[@id]"))
        {
            pugi::xml_node const node = found.node();
            m_ids.try_emplace(node.attribute("id").as_string(), node);
        }
    }

    //! \brief The corners of the whole file, placed by its visual scene.
    Result<std::vector<import::Corner>> read()
    {
        Matrix const base = multiply(upAxis(), unitScale());
        pugi::xml_node const scene = visualScene();
        if (scene)
        {
            for (pugi::xml_node node : scene.children("node"))
            {
                COMPAGES_TRY(addNode(node, base, 0u));
            }
        }
        else
        {
            for (pugi::xml_node geometry :
                 m_root.child("library_geometries").children("geometry"))
            {
                COMPAGES_TRY(addGeometry(geometry, base));
            }
        }
        return std::move(m_corners);
    }

private:

    //! \brief The scene named by \c scene/instance_visual_scene, else the
    //! first one of the library.
    pugi::xml_node visualScene() const
    {
        std::string const url = target(m_root.child("scene")
                                           .child("instance_visual_scene")
                                           .attribute("url")
                                           .as_string());
        if (auto found = m_ids.find(url); found != m_ids.end())
        {
            return found->second;
        }
        return m_root.child("library_visual_scenes").child("visual_scene");
    }

    //! \brief The size of one unit of the file, in metres (1 when unset).
    Matrix unitScale() const
    {
        double const meter =
            m_root.child("asset").child("unit").attribute("meter").as_double(
                1.0);
        Matrix scale = IDENTITY;
        scale[0] = scale[5] = scale[10] = meter > 0.0 ? meter : 1.0;
        return scale;
    }

    //! \brief The turn from the up axis of the file to z up.
    Matrix upAxis() const
    {
        std::string_view const axis =
            m_root.child("asset").child("up_axis").child_value();
        if (axis == "Y_UP")
        {
            // (x, y, z) -> (x, -z, y): a quarter turn about x.
            return { 1, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0, 0, 0, 0, 0, 1 };
        }
        if (axis == "X_UP")
        {
            // (x, y, z) -> (-z, y, x): a quarter turn about y.
            return { 0, 0, -1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1 };
        }
        return IDENTITY;
    }

    //! \brief A node, its geometries and its child nodes.
    Status
    addNode(pugi::xml_node p_node, Matrix const& p_parent, std::size_t p_depth)
    {
        constexpr std::size_t MAX_DEPTH = 64u;
        if (p_depth > MAX_DEPTH)
        {
            return failure("the COLLADA nodes nest too deep (a node "
                           "instantiates itself?)");
        }
        Matrix const placed = multiply(p_parent, localTransform(p_node));
        for (pugi::xml_node instance : p_node.children("instance_geometry"))
        {
            auto found =
                m_ids.find(target(instance.attribute("url").as_string()));
            if (found == m_ids.end())
            {
                return failure(std::string("instance_geometry names '") +
                               instance.attribute("url").as_string() +
                               "', which the file does not have");
            }
            COMPAGES_TRY(addGeometry(found->second, placed));
        }
        for (pugi::xml_node instance : p_node.children("instance_node"))
        {
            auto found =
                m_ids.find(target(instance.attribute("url").as_string()));
            if (found != m_ids.end())
            {
                COMPAGES_TRY(addNode(found->second, placed, p_depth + 1u));
            }
        }
        for (pugi::xml_node child : p_node.children("node"))
        {
            COMPAGES_TRY(addNode(child, placed, p_depth + 1u));
        }
        return success();
    }

    //! \brief The values of a \c source as points of \c stride numbers.
    Result<std::vector<compages::Vector3f>> points(std::string const& p_id)
    {
        auto found = m_ids.find(p_id);
        if (found == m_ids.end())
        {
            return failure("the COLLADA source '" + p_id + "' is missing");
        }
        pugi::xml_node source = found->second;
        if (std::string_view(source.name()) == "vertices")
        {
            // <vertices> points to the source of the positions.
            pugi::xml_node const input =
                source.find_child_by_attribute("input", "semantic", "POSITION");
            return points(target(input.attribute("source").as_string()));
        }
        std::vector<double> const values = numbers(source.child("float_array"));
        pugi::xml_node const accessor =
            source.child("technique_common").child("accessor");
        std::size_t const stride = accessor.attribute("stride").as_uint(3u);
        if (stride < 3u)
        {
            return failure("the COLLADA source '" + p_id +
                           "' has fewer than three values per point");
        }
        std::vector<compages::Vector3f> result;
        result.reserve(values.size() / stride);
        for (std::size_t i = 0u; i + 2u < values.size(); i += stride)
        {
            result.emplace_back(
                float(values[i]), float(values[i + 1u]), float(values[i + 2u]));
        }
        return result;
    }

    //! \brief The triangles of the mesh of \p p_geometry, placed by \p
    //! p_matrix.
    Status addGeometry(pugi::xml_node p_geometry, Matrix const& p_matrix)
    {
        pugi::xml_node const mesh = p_geometry.child("mesh");
        if (!mesh)
        {
            return success(); // a spline or a convex hull: no triangle.
        }
        auto const normals = normalMatrix(p_matrix);
        for (pugi::xml_node primitive : mesh.children())
        {
            std::string_view const kind = primitive.name();
            if ((kind != "triangles") && (kind != "polylist") &&
                (kind != "polygons"))
            {
                continue; // lines, linestrips, trifans...: not read.
            }
            COMPAGES_TRY(addPrimitive(primitive, kind, p_matrix, normals));
        }
        return success();
    }

    //! \brief One \c triangles, \c polylist or \c polygons element.
    Status addPrimitive(pugi::xml_node p_primitive,
                        std::string_view p_kind,
                        Matrix const& p_matrix,
                        std::array<double, 9u> const& p_normals)
    {
        std::vector<compages::Vector3f> positions;
        std::vector<compages::Vector3f> normals;
        std::size_t position_offset = 0u;
        std::optional<std::size_t> normal_offset;
        std::size_t stride = 0u;
        for (pugi::xml_node input : p_primitive.children("input"))
        {
            std::size_t const offset = input.attribute("offset").as_uint(0u);
            stride = std::max(stride, offset + 1u);
            std::string_view const semantic =
                input.attribute("semantic").as_string();
            std::string const source =
                target(input.attribute("source").as_string());
            if (semantic == "VERTEX")
            {
                COMPAGES_TRY_ASSIGN(positions, points(source));
                position_offset = offset;
            }
            else if (semantic == "NORMAL")
            {
                COMPAGES_TRY_ASSIGN(normals, points(source));
                normal_offset = offset;
            }
        }
        if (positions.empty() || stride == 0u)
        {
            return success();
        }

        // The polygons: their number of corners and their indices.
        std::vector<std::vector<double>> polygons;
        if (p_kind == "triangles")
        {
            std::vector<double> const all = numbers(p_primitive.child("p"));
            std::size_t const per_triangle = 3u * stride;
            for (std::size_t i = 0u; i + per_triangle <= all.size();
                 i += per_triangle)
            {
                polygons.emplace_back(all.begin() + long(i),
                                      all.begin() + long(i + per_triangle));
            }
        }
        else if (p_kind == "polylist")
        {
            std::vector<double> const counts =
                numbers(p_primitive.child("vcount"));
            std::vector<double> const all = numbers(p_primitive.child("p"));
            std::size_t at = 0u;
            for (double count : counts)
            {
                std::size_t const size = std::size_t(count) * stride;
                if (at + size > all.size())
                {
                    return failure("a COLLADA polylist has fewer indices than "
                                   "its vcount says");
                }
                polygons.emplace_back(all.begin() + long(at),
                                      all.begin() + long(at + size));
                at += size;
            }
        }
        else
        {
            for (pugi::xml_node p : p_primitive.children("p"))
            {
                polygons.push_back(numbers(p));
            }
        }

        auto const index = [&](std::vector<double> const& p_polygon,
                               std::size_t p_corner,
                               std::size_t p_offset)
        { return std::size_t(p_polygon[p_corner * stride + p_offset]); };
        for (std::vector<double> const& polygon : polygons)
        {
            std::size_t const count = polygon.size() / stride;
            for (std::size_t i = 1u; i + 1u < count; ++i)
            {
                std::array<std::size_t, 3u> const corner = { 0u, i, i + 1u };
                std::array<compages::Vector3f, 3u> placed;
                std::array<compages::Vector3f, 3u> turned;
                bool with_normals = normal_offset.has_value();
                for (std::size_t k = 0u; k < 3u; ++k)
                {
                    std::size_t const p =
                        index(polygon, corner[k], position_offset);
                    if (p >= positions.size())
                    {
                        return failure("a COLLADA polygon names a position "
                                       "that does not exist");
                    }
                    placed[k] = transformPoint(p_matrix, positions[p]);
                    if (with_normals)
                    {
                        std::size_t const n =
                            index(polygon, corner[k], *normal_offset);
                        with_normals = n < normals.size();
                        if (with_normals)
                        {
                            turned[k] = transformNormal(p_normals, normals[n]);
                            // A null normal: the normal of the triangle
                            // instead.
                            with_normals =
                                compages::vector::squaredNorm(turned[k]) > 0.0f;
                        }
                    }
                }
                if (!with_normals)
                {
                    import::addFacet(m_corners,
                                     compages::Vector3f(0.0f, 0.0f, 0.0f),
                                     placed[0],
                                     placed[1],
                                     placed[2]);
                    continue;
                }
                for (std::size_t k = 0u; k < 3u; ++k)
                {
                    m_corners.push_back(import::Corner{ placed[k], turned[k] });
                }
            }
        }
        return success();
    }

    pugi::xml_node m_root;
    std::unordered_map<std::string, pugi::xml_node> m_ids;
    std::vector<import::Corner> m_corners;
};

} // namespace

// -----------------------------------------------------------------------------
Result<MeshAsset> parseCollada(std::string_view p_text)
{
    pugi::xml_document document;
    pugi::xml_parse_result const parsed =
        document.load_buffer(p_text.data(), p_text.size());
    if (!parsed)
    {
        return failure(std::string("not an XML file: ") + parsed.description());
    }
    pugi::xml_node const root = document.child("COLLADA");
    if (!root)
    {
        return failure("not a COLLADA file (no <COLLADA> element)");
    }
    std::vector<import::Corner> corners;
    COMPAGES_TRY_ASSIGN(corners, Reader(root).read());
    if (corners.empty())
    {
        return failure("the COLLADA file holds no triangle");
    }
    MeshAsset mesh = import::merge(corners);
    if (compages::gpu::initialized())
    {
        COMPAGES_TRY(mesh.upload());
    }
    return mesh;
}

// -----------------------------------------------------------------------------
Result<MeshAsset> loadCollada(std::filesystem::path const& p_path)
{
    std::ifstream file(p_path, std::ios::binary);
    if (!file)
    {
        return failure("cannot open the COLLADA file '" + p_path.string() +
                       "'");
    }
    std::string const text((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
    auto mesh = parseCollada(text);
    if (!mesh)
    {
        return failure("'" + p_path.string() + "': " + mesh.error());
    }
    return mesh;
}

} // namespace compages::renderer
