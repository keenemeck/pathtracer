# Monte Carlo Path Tracer

<p align="center">
  <img src="images/cornell.png" width="49%">
  <img src="images/materials.png" width="49%">
  <img src="images/color.png" width="49%">
  <img src="images/lighting.png" width="49%">
</p>
A multithreaded CPU path tracer written in C++. I started this project to explore Monte Carlo methods in rendering and the mathematics behind light transport.

## Features

- Monte Carlo light transport
- Next-event estimation
- Russian roulette path termination
- Bounding volume hierarchies (BVH)
- Diffuse, reflective, dielectric, and emissive materials
- Triangle meshes and OBJ file loading
- Parallel rendering with OpenMP
- Denoising with Intel Open Image Denoise

## Building

Requires a C++17 compiler with OpenMP support, Make, and Intel Open Image Denoise (OIDN).

```sh
git clone https://github.com/keenemeck/raytracing.git
cd raytracing
make run
```

The rendered image is written to `images/image.ppm`. Depending on your OIDN installation, you may need to adjust the include and library paths in the makefile.

## Usage

Choose a scene by changing `scene_preset` near the top of `main.cpp`, then run `make run`.

| Preset | Scene |
| --- | --- |
| `ScenePreset::cornell_box` | Red and green Cornell box with a polished brass dragon |
| `ScenePreset::materials` | Burgundy ceramic, silver, and pale-blue glass spheres under a centered light |
| `ScenePreset::color_bleed` | Off-white blocks lit by bounce light from pink and teal walls |
| `ScenePreset::lighting_test` | Glass mesh on a plinth, a reflective brass block, and warm and cool studio lights |

Scene geometry lives in `include/scenes.h`. For the Cornell box and lighting test, set the OBJ path and target mesh height in `main.cpp`. The renderer scales the mesh uniformly and centers it on the floor or plinth.

During tracing, the renderer reports progress and estimates the remaining tracing time from completed pixels. It shows separate messages for denoising and writing the PPM.

Image resolution, samples per pixel, camera parameters, and material properties can all be modified directly in the source.
