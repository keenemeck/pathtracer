#include "camera.h"
#include "scenes.h"

int main() {

  // Preset scenes: cornell_box, materials, color_bleed, lighting_test
  constexpr auto scene_preset = ScenePreset::lighting_test;
  constexpr float mesh_height = 0.5f;

  // Preset objs: bunny, dragon, icosahedron, low-poly-sphere
  auto scene = make_scene(scene_preset, "objs/dragon.obj", mesh_height);

  camera cam;
  cam.image_height = 800;
  cam.samples = scene_preset == ScenePreset::lighting_test ? 200 : 100;
  cam.bounces = 20;
  cam.aspect_ratio = 1.0;

  cam.fov = 13;
  cam.camera_origin = {0, 0, 2};
  cam.lookat = {0, 0, -1};
  cam.vup = {0, 1, 0};

  cam.scene = scene.shapes();
  for (shape *surface : cam.scene) {
    if (surface->mat.emissive)
      cam.lights.push_back(surface);
  }
  cam.BVH = bvh(cam.scene);

  cam.render();
}
