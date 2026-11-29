# Monte Carlo Path Tracer

<p align="center">
  <img src="images/cornell.png" width="100%">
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

Scenes are defined in `main.cpp`. The default scene consists of a Cornell box containing a glass dragon.

Additional meshes can be loaded from the `objs/` directory. Meshes may need to be scaled and translated to fit the scene.

Image resolution, samples per pixel, camera parameters, and material properties can all be modified directly in the source.
