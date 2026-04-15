#ifndef camera_h
#define camera_h

#include "aabb.h"
#include "bvh.h"
#include "rand.h"
#include "ray.h"
#include "shape.h"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <vector>
#include <omp.h>
#include <OpenImageDenoise/oidn.hpp>

using namespace std;

vec3 reflect(const vec3 &direction, const vec3 &normal) {
  return (direction - normal * 2 * dot(direction, normal));
}

vec3 refract(const vec3 &direction, const vec3 &normal, float ir) {
  float cos_theta = fminf(dot(-direction, normal), 1.0f);
  float sin_theta = sqrtf(1.0f - cos_theta * cos_theta);

  // total internal reflection — must reflect instead
  if (ir * sin_theta > 1.0f) {
    return reflect(direction, normal);
  }

  vec3 r_out_perp = (normal * cos_theta + direction) * ir;
  vec3 r_out_parallel = normal * -sqrtf(fabsf(1.0f - dot(r_out_perp, r_out_perp)));
  return r_out_perp + r_out_parallel;
}

float schlick(float cos_theta, float ir) {
  float r0 = (1 - ir) / (1 + ir);
  r0 = r0 * r0;
  return r0 + (1 - r0) * powf(1 - cos_theta, 5);
}

vec3 ray_color(ray &r, vector<shape *> &shapes, int bounces_left, bvh &BVH, vector<shape*> &lights) {
  vec3 throughput(255, 255, 255);
  vec3 light(0, 0, 0);
  ray current_ray = r;

  for (int bounce = 0; bounce < bounces_left; bounce++) {
    hit h;
    BVH.IntersectBVH(current_ray, 0, h);

    // miss
    if (h.t > 10000) break;

    // hit light directly
    if (h.mat.emissive) {
      light += throughput * h.mat.color / 255;
      break;
    }

    vec3 hit_origin = h.location + h.normal * 0.001f;

    // NEE
    for (shape* l : lights) {
      vec3 to_light = l->random_point() - h.location;
      float dist_sq = dot(to_light, to_light);
      float dist = sqrtf(dist_sq);
      vec3 to_light_n = to_light / dist;

      // surface must face light
      float cos_theta = dot(h.normal, to_light_n);
      if (cos_theta <= 0) continue;

      // light must face surface
      float cos_light = dot(l->normal, -to_light_n);
      if (cos_light <= 0) continue;

      // shadow ray
      hit shadow_h;
      ray shadow_ray(hit_origin, to_light_n);
      BVH.IntersectBVH(shadow_ray, 0, shadow_h);

      // check shadow ray reached the light unblocked
      if (shadow_h.t < dist * 0.9f) continue;

      // solid angle pdf
      float pdf = dist_sq / (cos_light * l->area());

      light += throughput * (h.mat.color / 255) * (l->mat.color / 255) * cos_theta / pdf;
    }

    // russian roulette
    float p = fmaxf(throughput.v[0], fmaxf(throughput.v[1], throughput.v[2])) / 255.0f;
    if (bounce > 3) {
      if (random_float() > p) break;
      throughput /= p;
    }

    // bounce
    vec3 albedo = h.mat.color / 255;
    if (h.mat.dielectric) {
      float ir = h.front ? h.mat.ir : 1.0f / h.mat.ir;
      float cos_theta = fminf(dot(-current_ray.direction, h.normal), 1.0f);
      float sin_theta = sqrtf(1.0f - cos_theta * cos_theta);

      vec3 dir;
      if (ir * sin_theta > 1.0f || random_float() < schlick(cos_theta, ir)) {
        dir = reflect(current_ray.direction, h.normal);
        current_ray = ray(h.location + h.normal * 0.001f, dir);
      } else {
        dir = refract(current_ray.direction, h.normal, ir);
        current_ray = ray(h.location + dir * 0.001f, dir);
      }
      throughput *= albedo;
    } else if (h.mat.reflective) {
      vec3 dir = (reflect(current_ray.direction, h.normal) +
                 random_unit_vector() * h.mat.fuzz).normalize();
      current_ray = ray(hit_origin, dir);
      throughput *= albedo;
    } else {
      vec3 dir = (h.normal + random_unit_vector()).normalize();
      current_ray = ray(hit_origin, dir);
      throughput *= albedo;
    }
  }

  return light;
}

class camera {
public:
  float aspect_ratio;
  int image_height;
  int samples;
  int bounces;
  float fov;
  vec3 camera_origin;
  vec3 lookat;
  vec3 vup;
  vector<shape *> scene;
  vector<shape*> lights;
  bvh BVH;

  vec3 u, v, w;

  void time_estimate(int height, int s) {
    auto start = chrono::high_resolution_clock::now();

    w = (camera_origin - lookat).normalize();
    u = (cross(vup, w)).normalize();
    v = cross(w, u);

    float focal_length = (camera_origin - lookat).length();

    float theta = fov * 3.14159265 / 180;
    float h = tan(theta / 2);
    float scene_height = 2 * h * focal_length;
    float scene_width = scene_height * aspect_ratio;

    int image_width = round(100 * aspect_ratio);

    vec3 scene_u = u * scene_width;
    vec3 scene_v = -v * scene_height;

    vec3 du = scene_u / image_width;
    vec3 dv = scene_v / 100;

    clog << "Estimating time...\n";

    int tilesize = 2;
    vector<vec3> color_buffer(image_width * tilesize);

    #pragma omp parallel for schedule(dynamic, 1)
    for (int i = 0; i < 100; i += tilesize) {
      for (int j = 0; j < image_width; j += tilesize) {
        for (int itile = 0; itile < tilesize; itile++) {
          for (int jtile = 0; jtile < tilesize; jtile++) {
            vec3 color;
            for (int k = 0; k < 10; k++) {
              vec3 direction = camera_origin - (w * focal_length) -
                               scene_u / 2 - scene_v / 2 +
                               du * (j + jtile + random_float()) +
                               dv * (i + itile + random_float());
              ray r(camera_origin, direction.normalize());

              color += ray_color(r, scene, bounces, BVH, lights);
            }

            color /= samples;
            color.v[0] = fminf(255.0, round(sqrtf(color.v[0] / 255) * 255));
            color.v[1] = fminf(255.0, round(sqrtf(color.v[1] / 255) * 255));
            color.v[2] = fminf(255.0, round(sqrtf(color.v[2] / 255) * 255));
            int index = itile * image_width + (j + jtile);
          }
        }
      }
    }

    float timescale = (s / 10.0) * (height / 100.0) * (height / 100.0);
    auto stop = chrono::high_resolution_clock::now();
    clog << "Estimated time to render: "
         << chrono::duration_cast<chrono::microseconds>(stop - start).count() /
                1000000.0 * 450
         << " seconds.\n";
  }

  void render() {
    auto start = chrono::high_resolution_clock::now();

    w = (camera_origin - lookat).normalize();
    u = (cross(vup, w)).normalize();
    v = cross(w, u);

    float focal_length = (camera_origin - lookat).length();

    float theta = fov * 3.14159265 / 180;
    float h = tan(theta / 2);
    float scene_height = 2 * h * focal_length;
    float scene_width = scene_height * aspect_ratio;

    int image_width = round(image_height * aspect_ratio);

    vec3 scene_u = u * scene_width;
    vec3 scene_v = -v * scene_height;

    vec3 du = scene_u / image_width;
    vec3 dv = scene_v / image_height;

    cout << "P3\n" << image_width << " " << image_height << "\n255\n";

    int tilesize = 2;
    // Allocate full image
    vector<vec3> color_buffer(image_width * image_height);

    #pragma omp parallel for schedule(dynamic, 1)
    for (int i = 0; i < image_height; i += tilesize) {
      clog << "\r" << i << " / " << image_height;
      for (int j = 0; j < image_width; j += tilesize) {
        for (int itile = 0; itile < tilesize; itile++) {
          for (int jtile = 0; jtile < tilesize; jtile++) {
            vec3 color;
            for (int k = 0; k < samples; k++) {
              vec3 direction = camera_origin - (w * focal_length) -
                              scene_u / 2 - scene_v / 2 +
                              du * (j + jtile + random_float()) +
                              dv * (i + itile + random_float());
              ray r(camera_origin, direction.normalize());
              color += ray_color(r, scene, bounces, BVH, lights);
            }

            color /= samples;
            color.v[0] = fminf(255.0, round(sqrtf(color.v[0] / 255) * 255));
            color.v[1] = fminf(255.0, round(sqrtf(color.v[1] / 255) * 255));
            color.v[2] = fminf(255.0, round(sqrtf(color.v[2] / 255) * 255));
            // Full image index
            color_buffer[(i + itile) * image_width + (j + jtile)] = color;
          }
        }
      }
    }

    // normalize to 0-1
    vector<float> hdr_buffer(image_width * image_height * 3);
    for (int i = 0; i < image_width * image_height; i++) {
      hdr_buffer[i*3+0] = color_buffer[i].v[0] / 255.0f;
      hdr_buffer[i*3+1] = color_buffer[i].v[1] / 255.0f;
      hdr_buffer[i*3+2] = color_buffer[i].v[2] / 255.0f;
    }

    // denoise
    oidn::DeviceRef device = oidn::newDevice();
    device.commit();

    oidn::FilterRef filter = device.newFilter("RT");
    filter.setImage("color", hdr_buffer.data(), oidn::Format::Float3, image_width, image_height);
    filter.setImage("output", hdr_buffer.data(), oidn::Format::Float3, image_width, image_height);
    filter.set("hdr", false);  // LDR since we're in 0-1
    filter.commit();
    filter.execute();

    // check for errors
    const char* error;
    if (device.getError(error) != oidn::Error::None)
      clog << "OIDN error: " << error << "\n";

    // scale back to 0-255
    for (int i = 0; i < image_width * image_height; i++) {
      color_buffer[i].v[0] = fminf(255.0, round(hdr_buffer[i*3+0] * 255.0f));
      color_buffer[i].v[1] = fminf(255.0, round(hdr_buffer[i*3+1] * 255.0f));
      color_buffer[i].v[2] = fminf(255.0, round(hdr_buffer[i*3+2] * 255.0f));
    }


    for (int i = 0; i < image_height; i++) {
      for (int j = 0; j < image_width; j++) {
        cout << color_buffer[i * image_width + j] << " ";
      }
      cout << "\n";
    }

    auto stop = chrono::high_resolution_clock::now();
    clog << "\nRender complete in: "
         << chrono::duration_cast<chrono::microseconds>(stop - start).count() /
                1000000.0
         << " seconds.\n";
  }
};

#endif // camera_h
