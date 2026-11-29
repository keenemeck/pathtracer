#ifndef UTILS_H
#define UTILS_H

#define TINYOBJLOADER_IMPLEMENTATION
#include "tiny_obj_loader.h"

#include "vec3.h"
#include "rand.h"
#include "triangle.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

// Fit the mesh inside max_size and place the center of the base at
// base_center. Only vertices used by faces contribute to the bounds.
inline std::vector<triangle> load_obj(const std::string &path,
                                      const material &surface,
                                      const vec3 &max_size,
                                      const vec3 &base_center) {
  tinyobj::ObjReaderConfig config;
  config.triangulate = true;
  tinyobj::ObjReader reader;
  if (!reader.ParseFromFile(path, config)) {
    std::cerr << "Could not load " << path << ": " << reader.Error() << '\n';
    std::exit(EXIT_FAILURE);
  }
  if (!reader.Warning().empty())
    std::clog << reader.Warning();

  const auto &positions = reader.GetAttrib().vertices;
  const auto vertex_at = [&positions](int index) {
    const auto offset = static_cast<std::size_t>(index) * 3;
    return vec3{positions[offset], positions[offset + 1], positions[offset + 2]};
  };

  aabb bounds;
  std::size_t triangle_count = 0;
  for (const auto &obj_shape : reader.GetShapes()) {
    const auto &indices = obj_shape.mesh.indices;
    triangle_count += indices.size() / 3;
    for (const auto &index : indices) {
      if (index.vertex_index < 0 ||
          static_cast<std::size_t>(index.vertex_index) >= positions.size() / 3) {
        std::cerr << "Invalid vertex index in " << path << '\n';
        std::exit(EXIT_FAILURE);
      }
      const vec3 vertex = vertex_at(index.vertex_index);
      bounds.bbmin = min(bounds.bbmin, vertex);
      bounds.bbmax = max(bounds.bbmax, vertex);
    }
  }

  const vec3 extent = bounds.bbmax - bounds.bbmin;
  if (triangle_count == 0 || std::max({extent.v[0], extent.v[1], extent.v[2]}) <= 0 ||
      max_size.v[0] <= 0 || max_size.v[1] <= 0 || max_size.v[2] <= 0) {
    std::cerr << "Cannot fit " << path
              << ": expected triangles with nonzero extent and positive fit dimensions\n";
    std::exit(EXIT_FAILURE);
  }

  const vec3 mesh_base_center{bounds.bbmin.v[0] + extent.v[0] / 2,
                             bounds.bbmin.v[1],
                             bounds.bbmin.v[2] + extent.v[2] / 2};
  const vec3 relative_size = extent / max_size;
  const float scale = 1.0f / std::max({relative_size.v[0], relative_size.v[1],
                                      relative_size.v[2]});
  const auto placed_vertex = [&](const tinyobj::index_t &index) {
    return (vertex_at(index.vertex_index) - mesh_base_center) * scale + base_center;
  };

  std::vector<triangle> triangles;
  triangles.reserve(triangle_count);
  for (const auto &obj_shape : reader.GetShapes()) {
    const auto &indices = obj_shape.mesh.indices;
    for (std::size_t i = 0; i < indices.size(); i += 3) {
      auto &face = triangles.emplace_back(placed_vertex(indices[i]),
                                          placed_vertex(indices[i + 1]),
                                          placed_vertex(indices[i + 2]));
      face.mat = surface;
    }
  }
  return triangles;
}

#endif
