#ifndef sphere_h
#define sphere_h

#include "shape.h"
#include <algorithm>

class sphere : public shape {
public:
  sphere();
  sphere(vec3 c, float r) : center(c), radius(r) {
    bb.bbmin = {center.v[0] - r, center.v[1] - r, center.v[2] - r};
    bb.bbmax = {center.v[0] + r, center.v[1] + r, center.v[2] + r};
    bb.pad();
    centroid = center;
    type = SPHERE;
  }

  bool ray_intersect(ray &r, hit &hit) override {
    vec3 oc = center - r.point;
    float a = dot(r.direction, r.direction);
    float h = dot(r.direction, oc);
    float c = dot(oc, oc) - radius * radius;
    float discriminant = h * h - a * c;

    if (discriminant < 0) return false;

    float sqrtd = sqrtf(discriminant);
    float t = (h - sqrtd) / a;
    if (t < 0.001f) {
      t = (h + sqrtd) / a; // try far intersection
      if (t < 0.001f) return false;
    }

    hit.t = t;
    hit.mat = mat;
    hit.location = r.p(t);
    vec3 outward_normal = (hit.location - center) / radius;
    hit.front = dot(r.direction, outward_normal) <= 0;
    hit.normal = hit.front ? outward_normal : -outward_normal;

    return true;
  }

  vec3 random_point() override {
    // uniform random point on sphere surface
    float theta = 2.0f * M_PI * random_float();
    float phi = acosf(1.0f - 2.0f * random_float());
    return center + vec3(
      sinf(phi) * cosf(theta),
      sinf(phi) * sinf(theta),
      cosf(phi)
    ) * radius;
  }

  float area() override {
    return 4.0f * M_PI * radius * radius;
  }

  vec3 center;
  float radius;

private:
};

#endif // sphere_h
