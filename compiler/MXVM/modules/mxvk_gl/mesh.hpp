#pragma once

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace mxvk_gl {

using Vec2 = std::array<float, 2>;
using Vec3 = std::array<float, 3>;
using Vec4 = std::array<float, 4>;
using Mat4 = std::array<float, 16>;
constexpr float pi = 3.14159265358979323846f;
constexpr Mat4 identity{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

inline Vec3 subtract(Vec3 a, Vec3 b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

inline Vec3 cross(Vec3 a, Vec3 b) {
    return {a[1]*b[2] - a[2]*b[1], a[2]*b[0] - a[0]*b[2], a[0]*b[1] - a[1]*b[0]};
}

inline float dot(Vec3 a, Vec3 b) {
    return a[0]*b[0] + a[1]*b[1] + a[2]*b[2];
}

inline Vec3 unit(Vec3 value) {
    const float length = std::sqrt(dot(value, value));
    if (!std::isfinite(length) || length <= 0)
        return {};
    for (auto &component : value)
        component /= length;
    return value;
}

inline Mat4 multiply(const Mat4 &a, const Mat4 &b) {
    Mat4 matrix{};
    for (int column = 0; column < 4; ++column)
        for (int row = 0; row < 4; ++row)
            for (int k = 0; k < 4; ++k)
                matrix[4*column + row] += a[4*k + row] * b[4*column + k];
    return matrix;
}

inline Mat4 translate(Vec3 offset) {
    Mat4 matrix = identity;
    std::copy(offset.begin(), offset.end(), matrix.begin() + 12);
    return matrix;
}

inline Mat4 rotate(float angle, int axis) {
    Mat4 matrix = identity;
    const int a = (axis + 1) % 3, b = (axis + 2) % 3;
    matrix[4*a + a] = matrix[4*b + b] = std::cos(angle);
    matrix[4*a + b] = std::sin(angle);
    matrix[4*b + a] = -matrix[4*a + b];
    return matrix;
}

struct Vertex {
    Vec3 position;
    Vec2 uv;
    Vec3 normal;
};

struct MeshRange {
    size_t first;
    size_t count;
    size_t texture;
};

inline bool obj_index(std::string_view token, size_t count, size_t &index) {
    int value = 0;
    const auto result = std::from_chars(token.data(), token.data() + token.size(), value);
    if (result.ec != std::errc{} || result.ptr != token.data() + token.size() || !value)
        return false;
    const auto resolved = value > 0 ? value - 1LL : static_cast<long long>(count) + value;
    if (resolved < 0 || static_cast<size_t>(resolved) >= count)
        return false;
    index = static_cast<size_t>(resolved);
    return true;
}

inline bool load_obj(const char *path, std::vector<Vertex> &vertices,
                     std::vector<MeshRange> &ranges) {
    std::ifstream file(path);
    std::vector<Vec3> positions, normals;
    std::vector<Vec2> coordinates;
    std::vector<Vertex> face;
    std::string line, kind, value, material;
    size_t first_vertex = 0;
    std::vector<std::string> materials;
    const auto finish_range = [&] {
        if (vertices.size() > first_vertex) {
            ranges.push_back({first_vertex, vertices.size() - first_vertex, 0});
            materials.push_back(material);
            first_vertex = vertices.size();
        }
    };
    std::filesystem::path library;
    while (std::getline(file, line)) {
        std::istringstream input(line);
        input >> kind;
        if (kind == "v" || kind == "vn") {
            Vec3 vector{};
            if (!(input >> vector[0] >> vector[1] >> vector[2]))
                return false;
            (kind == "v" ? positions : normals).push_back(vector);
        } else if (kind == "vt") {
            Vec2 uv{};
            if (!(input >> uv[0] >> uv[1]))
                return false;
            coordinates.push_back({uv[0], 1.0f - uv[1]});
        } else if (kind == "mtllib") {
            std::getline(input >> std::ws, value);
            value.erase(value.find_last_not_of(" \t\r") + 1);
            library = value;
        } else if (kind == "g" || kind == "o") {
            finish_range();
        } else if (kind == "usemtl" && input >> value && value != material) {
            finish_range();
            material = value;
        } else if (kind == "f") {
            face.clear();
            while (input >> value && value.front() != '#') {
                std::string_view fields(value);
                const auto first = fields.find('/');
                size_t index;
                if (!obj_index(fields.substr(0, first), positions.size(), index))
                    return false;
                Vertex vertex{positions[index], {}, {}};
                if (first != fields.npos) {
                    fields.remove_prefix(first + 1);
                    const auto second = fields.find('/');
                    const auto uv = fields.substr(0, second);
                    if (!uv.empty()) {
                        if (!obj_index(uv, coordinates.size(), index))
                            return false;
                        vertex.uv = coordinates[index];
                    }
                    if (second != fields.npos && second + 1 < fields.size()) {
                        if (!obj_index(fields.substr(second + 1), normals.size(), index))
                            return false;
                        vertex.normal = normals[index];
                    }
                }
                face.push_back(vertex);
            }
            if (face.size() < 3)
                return false;
            for (size_t i = 2; i < face.size(); ++i) {
                const auto normal = unit(cross(subtract(face[i-1].position, face[0].position),
                                               subtract(face[i].position, face[0].position)));
                for (auto vertex : {face[0], face[i-1], face[i]}) {
                    if (vertex.normal == Vec3{})
                        vertex.normal = normal;
                    vertices.push_back(vertex);
                }
            }
        }
        kind.clear();
    }
    finish_range();
    if (!library.empty()) {
        if (library.is_absolute()) library = library.filename();
        std::ifstream mtl(std::filesystem::path(path).parent_path() / library);
        std::unordered_map<std::string, size_t> indices;
        size_t index = 0;
        while (std::getline(mtl, line)) {
            line.resize(std::min(line.find('#'), line.size()));
            std::istringstream input(line);
            if (input >> kind && kind == "newmtl") {
                std::getline(input >> std::ws, value);
                value.erase(value.find_last_not_of(" \t\r") + 1);
                if (!value.empty()) indices.try_emplace(value, index++);
            }
        }
        for (size_t i = 0; i < ranges.size(); ++i)
            if (auto found = indices.find(materials[i]); found != indices.end())
                ranges[i].texture = found->second;
    }
    return !vertices.empty() && file.eof();
}

} // namespace mxvk_gl
