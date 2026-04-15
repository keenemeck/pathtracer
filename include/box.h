#ifndef box_h
#define box_h

#include "math.h"
#include "ray.h"
#include "shape.h"
#include "rand.h"
#include <algorithm>

class box : public shape {
public:
  box() {}
  box(vec3 point0, vec3 point1) : p0(point0), p1(point1) {
    bb.bbmin = {std::min(point0.v[0], point1.v[0]),
                std::min(point0.v[1], point1.v[1]),
                std::min(point0.v[2], point1.v[2])};
    bb.bbmax = {std::max(point0.v[0], point1.v[0]),
                std::max(point0.v[1], point1.v[1]),
                std::max(point0.v[2], point1.v[2])};
    bb.pad();
    centroid = (bb.bbmin + bb.bbmax) / 2.0f;
    type = BOX;
  }

  bool ray_intersect(ray &r, hit &hit) override {
    vec3 bmin = bb.bbmin;
    vec3 bmax = bb.bbmax;

    float tmin = -1e30f, tmax = 1e30f;
    int hit_axis = 0;

    for (int i = 0; i < 3; i++) {
      float inv = 1.0f / r.direction.v[i];
      float t0 = (bmin.v[i] - r.point.v[i]) * inv;
      float t1 = (bmax.v[i] - r.point.v[i]) * inv;
      if (inv < 0) std::swap(t0, t1);
      if (t0 > tmin) { tmin = t0; hit_axis = i; }
      tmax = std::min(tmax, t1);
      if (tmax < tmin) return false;
    }

    float t = (tmin > 0.001f) ? tmin : tmax;
    if (t < 0.001f) return false;

    hit.t = t;
    hit.mat = mat;
    hit.location = r.p(t);

    // axis-aligned normal based on which slab was hit
    hit.normal = {0, 0, 0};
    hit.normal.v[hit_axis] = (r.point.v[hit_axis] < (bmin.v[hit_axis] + bmax.v[hit_axis]) * 0.5f) ? -1.0f : 1.0f;

    hit.front = dot(r.direction, hit.normal) <= 0;
    if (!hit.front) hit.normal = -hit.normal;

    return true;
  }

  vec3 random_point() override {
    vec3 size = bb.bbmax - bb.bbmin;
    float ax = size.v[1] * size.v[2];
    float ay = size.v[0] * size.v[2];
    float az = size.v[0] * size.v[1];
    float total = 2.0f * (ax + ay + az);
    float r = random_float() * total;

    if (r < 2*ax) {
      float side = (r < ax) ? bb.bbmin.v[0] : bb.bbmax.v[0];
      return {side,
              bb.bbmin.v[1] + random_float() * size.v[1],
              bb.bbmin.v[2] + random_float() * size.v[2]};
    } else if (r < 2*(ax+ay)) {
      float side = (r < 2*ax+ay) ? bb.bbmin.v[1] : bb.bbmax.v[1];
      return {bb.bbmin.v[0] + random_float() * size.v[0],
              side,
              bb.bbmin.v[2] + random_float() * size.v[2]};
    } else {
      float side = (r < 2*(ax+ay)+az) ? bb.bbmin.v[2] : bb.bbmax.v[2];
      return {bb.bbmin.v[0] + random_float() * size.v[0],
              bb.bbmin.v[1] + random_float() * size.v[1],
              side};
    }
  }

  float area() override {
    vec3 size = bb.bbmax - bb.bbmin;
    return 2.0f * (size.v[0]*size.v[1] + size.v[1]*size.v[2] + size.v[0]*size.v[2]);
  }

  vec3 p0;
  vec3 p1;
};

#endif // box_h
