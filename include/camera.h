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

bool refract(const vec3 &direction, const vec3 &normal, float eta_ratio,
             float cos_theta, vec3 &transmitted) {
  const vec3 tangent = (direction + normal * cos_theta) * eta_ratio;
  const float sin_squared = dot(tangent, tangent);
  if (sin_squared > 1.0f)
    return false;

  transmitted = tangent - normal * sqrtf(1.0f - sin_squared);
  return true;
}

float schlick(float cos_theta, float eta_ratio) {
  float r0 = (1 - eta_ratio) / (1 + eta_ratio);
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

    constexpr float ray_offset = 0.001f;
    const vec3 hit_origin = h.location + h.normal * ray_offset;

    // Glass receives light through its reflected and transmitted paths.
    if (!h.mat.dielectric) {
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
      const float eta_ratio = h.front ? 1.0f / h.mat.ir : h.mat.ir;
      const float cos_theta = std::clamp(dot(-current_ray.direction, h.normal),
                                         0.0f, 1.0f);
      ray reflected(hit_origin, reflect(current_ray.direction, h.normal));
      vec3 transmitted;
      if (!refract(current_ray.direction, h.normal, eta_ratio, cos_theta,
                   transmitted)) {
        current_ray = reflected;
        continue;
      }

      const float reflectance = schlick(cos_theta, eta_ratio);
      hit reflected_hit;
      // Evaluate a visible light's reflection directly on the first bounce
      // so low-probability highlights don't depend on a few random samples.
      if (bounce == 0 && bounces_left > 1)
        BVH.IntersectBVH(reflected, 0, reflected_hit);
      if (reflected_hit.t <= 10000 && reflected_hit.mat.emissive) {
        light += throughput * reflected_hit.mat.color * reflectance / 255;
        throughput *= 1.0f - reflectance;
      } else if (random_float() < reflectance) {
        current_ray = reflected;
        continue;
      }

      current_ray = ray(h.location - h.normal * ray_offset, transmitted);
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

  void render() {
    using clock = chrono::steady_clock;
    const auto start = clock::now();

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

    constexpr int tile_size = 2;
    const size_t pixel_count = static_cast<size_t>(image_width) * image_height;
    vector<vec3> color_buffer(pixel_count);

    // Spread early work across the image so the ETA samples different regions.
    constexpr int strip_spacing = 8;
    vector<int> strip_rows;
    for (int offset = 0; offset < strip_spacing; ++offset) {
      for (int row = offset * tile_size; row < image_height;
           row += strip_spacing * tile_size)
        strip_rows.push_back(row);
    }
    const int strip_count = static_cast<int>(strip_rows.size());
    size_t pixels_done = 0;
    const auto trace_start = clock::now();
    constexpr auto report_interval = chrono::seconds(1);
    auto next_report = trace_start + report_interval;
    clog << "Tracing " << image_width << " x " << image_height
         << " at " << samples << " samples per pixel..." << endl;

    #pragma omp parallel for schedule(dynamic, 1)
    for (int strip = 0; strip < strip_count; ++strip) {
      const int i = strip_rows[strip];
      const int rows = min(tile_size, image_height - i);
      for (int j = 0; j < image_width; j += tile_size) {
        const int columns = min(tile_size, image_width - j);
        for (int itile = 0; itile < rows; itile++) {
          for (int jtile = 0; jtile < columns; jtile++) {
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
            const size_t index =
                static_cast<size_t>(i + itile) * image_width + j + jtile;
            color_buffer[index] = color;
          }
        }
      }
      #pragma omp critical(render_progress)
      {
        pixels_done += static_cast<size_t>(rows) * image_width;
        const auto now = clock::now();
        if (now >= next_report && pixels_done < pixel_count) {
          const double fraction = static_cast<double>(pixels_done) / pixel_count;
          const double elapsed = chrono::duration<double>(now - trace_start).count();
          const double remaining = elapsed * (1 - fraction) / fraction;
          clog << static_cast<int>(100 * fraction) << "% traced, about "
               << ceil(remaining) << " s of tracing left" << endl;
          next_report = now + report_interval;
        }
      }
    }

    clog << "Denoising..." << endl;
    // normalize to 0-1
    vector<float> hdr_buffer(pixel_count * 3);
    for (size_t i = 0; i < pixel_count; i++) {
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
    for (size_t i = 0; i < pixel_count; i++) {
      color_buffer[i].v[0] = fminf(255.0, round(hdr_buffer[i*3+0] * 255.0f));
      color_buffer[i].v[1] = fminf(255.0, round(hdr_buffer[i*3+1] * 255.0f));
      color_buffer[i].v[2] = fminf(255.0, round(hdr_buffer[i*3+2] * 255.0f));
    }


    clog << "Writing PPM..." << endl;
    for (int i = 0; i < image_height; ++i) {
      const size_t row_start = static_cast<size_t>(i) * image_width;
      for (int j = 0; j < image_width; ++j)
        cout << color_buffer[row_start + j] << ' ';
      cout << '\n';
    }
    cout.flush();

    clog << "Render complete in: "
         << chrono::duration<double>(clock::now() - start).count()
         << " seconds.\n";
  }
};

#endif // camera_h
