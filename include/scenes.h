#ifndef SCENES_H
#define SCENES_H

#include "utils.h"
#include "box.h"
#include "quad.h"
#include "sphere.h"

enum class ScenePreset { cornell_box, materials, color_bleed, lighting_test };

struct Scene {
  std::vector<quad> quads;
  std::vector<triangle> mesh;
  std::vector<sphere> spheres;
  std::vector<box> boxes;

  std::vector<shape *> shapes() {
    std::vector<shape *> result;
    result.reserve(quads.size() + mesh.size() + spheres.size() + boxes.size());
    const auto append = [&result](auto &surfaces) {
      for (auto &surface : surfaces)
        result.push_back(&surface);
    };
    append(quads);
    append(mesh);
    append(spheres);
    append(boxes);
    return result;
  }
};

inline constexpr float room_half_width = 0.5f;
inline constexpr float floor_y = -room_half_width;

inline quad make_floor() {
  constexpr float edge = room_half_width;
  quad floor({edge, floor_y, -edge}, {edge, floor_y, edge}, {-edge, floor_y, edge});
  floor.mat.color = {186, 186, 186};
  return floor;
}

inline Scene make_room(vec3 left_color, vec3 right_color, vec3 back_color) {
  constexpr float edge = room_half_width;
  quad right_wall({edge, -edge, -edge}, {edge, edge, -edge}, {edge, edge, edge});
  quad left_wall({-edge, edge, edge}, {-edge, edge, -edge}, {-edge, -edge, -edge});
  quad ceiling({-edge, edge, edge}, {edge, edge, edge}, {edge, edge, -edge});
  quad back_wall({edge, -edge, -edge}, {-edge, -edge, -edge}, {-edge, edge, -edge});

  right_wall.mat.color = right_color;
  left_wall.mat.color = left_color;
  ceiling.mat.color = {255, 255, 255};
  back_wall.mat.color = back_color;

  Scene scene;
  scene.quads = {right_wall, left_wall, ceiling, make_floor(), back_wall};
  return scene;
}

inline quad make_ceiling_light(vec3 center, float half_width, float half_depth,
                               vec3 emission) {
  quad light(center + vec3{half_width, 0, -half_depth},
             center + vec3{half_width, 0, half_depth},
             center + vec3{-half_width, 0, half_depth});
  light.mat.color = emission;
  light.mat.emissive = true;
  light.flip_normal();
  return light;
}

inline material glass_material() {
  material glass;
  glass.color = {255, 255, 255};
  glass.dielectric = true;
  glass.ir = 1.5f;
  return glass;
}

inline std::vector<triangle> load_scene_mesh(const std::string &path,
                                             float mesh_height,
                                             const material &surface,
                                             float base_y = floor_y) {
  constexpr float wall_clearance = 0.1f;
  constexpr float max_span = 2 * (room_half_width - wall_clearance);
  return load_obj(path, surface, {max_span, mesh_height, max_span},
                  {0, base_y, 0});
}

inline Scene make_cornell_box(const std::string &mesh_path, float mesh_height) {
  auto scene = make_room({166, 13, 13}, {31, 115, 38}, {186, 186, 186});
  scene.quads.push_back(make_ceiling_light({0, 0.4999f, 0}, 0.26f, 0.14f,
                                          vec3{255, 220, 244} * 4));

  material brass;
  brass.color = {235, 193, 133};
  brass.reflective = true;
  brass.fuzz = 0.08f;
  scene.mesh = load_scene_mesh(mesh_path, mesh_height, brass);
  return scene;
}

inline Scene make_materials_scene() {
  auto scene = make_room({153, 161, 173}, {153, 161, 173}, {124, 138, 153});
  scene.quads.push_back(make_ceiling_light({0, 0.4999f, 0.10f}, 0.26f, 0.14f,
                                          vec3{255, 250, 244} * 4));

  quad softbox({0.12f, 0.45f, 0.95f}, {0.12f, 0.59f, 0.95f},
               {-0.12f, 0.59f, 0.95f});
  softbox.mat.color = vec3{255, 250, 244} * 9;
  softbox.mat.emissive = true;
  scene.quads.push_back(softbox);

  constexpr float radius = 0.125f;
  constexpr float center_y = floor_y + radius;
  sphere ceramic({-0.29f, center_y, 0.10f}, radius);
  ceramic.mat.color = {192, 48, 58};

  sphere silver({0, center_y, 0.10f}, radius);
  silver.mat.color = {220, 227, 235};
  silver.mat.reflective = true;
  silver.mat.fuzz = 0.08f;

  sphere glass({0.29f, center_y, 0.10f}, radius);
  glass.mat = glass_material();
  glass.mat.color = {187, 195, 255};

  scene.spheres = {ceramic, silver, glass};
  return scene;
}

inline Scene make_color_bleed_scene() {
  auto scene = make_room({233, 74, 118}, {31, 155, 188}, {210, 210, 210});
  scene.quads.push_back(make_ceiling_light({0, 0.4999f, 0.10f}, 0.24f, 0.11f,
                                          vec3{255, 255, 255} * 4));

  box low_block({-0.38f, floor_y, -0.13f}, {-0.04f, -0.27f, 0.20f});
  box tall_block({0.07f, floor_y, -0.34f}, {0.36f, 0.04f, -0.04f});
  low_block.mat.color = {216, 216, 216};
  tall_block.mat.color = low_block.mat.color;

  scene.boxes = {low_block, tall_block};
  return scene;
}

inline Scene make_lighting_test(const std::string &mesh_path, float mesh_height) {
  constexpr float studio_half_width = 1.25f;
  constexpr float backdrop_z = -0.55f;
  quad floor({studio_half_width, floor_y, backdrop_z},
             {studio_half_width, floor_y, 0.9f},
             {-studio_half_width, floor_y, 0.9f});
  floor.mat.color = {153, 171, 194};

  quad backdrop({-studio_half_width, floor_y, backdrop_z},
                {studio_half_width, floor_y, backdrop_z},
                {studio_half_width, 0.9f, backdrop_z});
  backdrop.mat.color = {74, 106, 150};

  constexpr float plinth_top = -0.42f;
  box plinth({-0.41f, floor_y, -0.22f}, {0.41f, plinth_top, 0.22f});
  plinth.mat.color = {70, 91, 127};

  box brass({0.31f, floor_y, -0.44f}, {0.58f, -0.18f, -0.25f});
  brass.mat.color = {229, 182, 104};
  brass.mat.reflective = true;
  brass.mat.fuzz = 0.13f;

  Scene scene;
  scene.quads = {floor, backdrop,
                 make_ceiling_light({-0.22f, 0.76f, 0.16f}, 0.36f, 0.24f,
                                    vec3{255, 220, 176} * 3.3f),
                 make_ceiling_light({0.40f, 0.70f, 0.27f}, 0.20f, 0.22f,
                                    vec3{169, 204, 255} * 2.3f)};
  scene.boxes = {plinth, brass};
  scene.mesh = load_scene_mesh(mesh_path, mesh_height, glass_material(), plinth_top);
  return scene;
}

inline Scene make_scene(ScenePreset preset, const std::string &mesh_path,
                        float mesh_height) {
  switch (preset) {
  case ScenePreset::cornell_box:
    return make_cornell_box(mesh_path, mesh_height);
  case ScenePreset::materials:
    return make_materials_scene();
  case ScenePreset::color_bleed:
    return make_color_bleed_scene();
  case ScenePreset::lighting_test:
    return make_lighting_test(mesh_path, mesh_height);
  }
  std::abort();
}

#endif
