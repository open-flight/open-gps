#pragma once
#include <Arduino.h>
#include <math.h>
#include "model.h"

// Distances to the green of the current hole, from course_data.h (built offline by
// tools/course/make_course.py, so nothing is downloaded at the course). The header can hold
// several courses; a round stores which one as a number, 1 = the first, 0 = played without.
// Without that file the tracker works as before and simply shows no green distances.
#if __has_include("course_data.h")
#include "course_data.h"
#ifdef COURSE_NAME
#error "course_data.h is from an older make_course.py (one course); regenerate it"
#endif
#define HAVE_COURSE 1
#else
#define HAVE_COURSE 0
#endif

namespace course {

constexpr double MAX_RANGE_M = 1500;  // further than this from the green = not on the course
constexpr double NEAR_COURSE_M = 2000;  // New round pre-selects a course within this of any green

// Front, centre and back of the green, metres, measured along the line from the player to the
// green's centre. Front is 0 when standing on the green.
struct GreenDist { double front, center, back; };

#if HAVE_COURSE
static_assert(COURSE_COUNT >= 1 && COURSE_COUNT <= 8, "the course menu holds 1 to 8 courses");
using ::CourseHole;
using ::CourseInfo;
constexpr uint8_t count() { return COURSE_COUNT; }
// Course c (1..count()), or nullptr for 0 or a course this build doesn't have.
inline const CourseInfo* info(uint8_t c) { return c >= 1 && c <= COURSE_COUNT ? &COURSES[c - 1] : nullptr; }
inline const CourseHole* hole(uint8_t c, uint8_t n) {
  const CourseInfo* ci = info(c);
  return ci && n >= 1 && n <= ci->hole_count ? &COURSE_HOLES[ci->first_hole + n - 1] : nullptr;
}

// The course to pre-select at (lat, lon), or 0 when no course has a green within NEAR_COURSE_M.
// Courses sharing a site are all "near", so the one whose first tee is closest wins.
inline uint8_t nearest(int32_t lat_e7, int32_t lon_e7) {
  uint8_t best = 0;
  double bestTee = INFINITY;
  for (uint8_t c = 1; c <= COURSE_COUNT; c++) {
    const CourseInfo* ci = info(c);
    bool near = false;
    for (uint8_t n = 1; n <= ci->hole_count && !near; n++)
      near = distanceMeters(lat_e7, lon_e7, hole(c, n)->center.lat_e7, hole(c, n)->center.lon_e7) < NEAR_COURSE_M;
    double tee = distanceMeters(lat_e7, lon_e7, ci->first_tee.lat_e7, ci->first_tee.lon_e7);
    if (near && tee < bestTee) { best = c; bestTee = tee; }
  }
  return best;
}

inline bool greenDistances(uint8_t c, uint8_t n, int32_t lat_e7, int32_t lon_e7, GreenDist& d) {
  const CourseHole* h = hole(c, n);
  if (!h) return false;
  d.center = distanceMeters(lat_e7, lon_e7, h->center.lat_e7, h->center.lon_e7);
  if (d.center > MAX_RANGE_M) return false;
  // Flat metres around the green centre; the error is far below GPS noise at these ranges.
  const double ky = M_PI / 180.0 / 1e7 * 6371008.8;
  const double kx = ky * cos(h->center.lat_e7 * (M_PI / 180.0 / 1e7));
  auto x = [&](int32_t lon) { return (lon - h->center.lon_e7) * kx; };
  auto y = [&](int32_t lat) { return (lat - h->center.lat_e7) * ky; };
  const double px = x(lon_e7), py = y(lat_e7);
  const double dx = -px, dy = -py;  // player -> centre; t = 1 at the centre

  // Where the player->centre line crosses the outline, as fractions t of the way to the centre.
  double tMin = INFINITY, tMax = -INFINITY;
  bool in = false;
  const CourseLatLon* g = &COURSE_GREEN_PTS[h->first];
  for (uint16_t i = 0, j = h->count - 1; i < h->count; j = i++) {
    double ax = x(g[j].lon_e7), ay = y(g[j].lat_e7), bx = x(g[i].lon_e7), by = y(g[i].lat_e7);
    if ((ay > py) != (by > py) && px < (bx - ax) * (py - ay) / (by - ay) + ax) in = !in;
    double ex = bx - ax, ey = by - ay, den = dx * ey - dy * ex;
    if (fabs(den) < 1e-9) continue;  // parallel
    double t = ((ax - px) * ey - (ay - py) * ex) / den;
    double u = ((ax - px) * dy - (ay - py) * dx) / den;
    if (u < 0 || u > 1 || t < 0) continue;
    tMin = fmin(tMin, t);
    tMax = fmax(tMax, t);
  }
  if (tMax < 0) { d.front = d.back = d.center; return true; }  // degenerate outline
  d.front = in ? 0 : tMin * d.center;
  d.back = tMax * d.center;
  return true;
}
#else
struct CourseHole { uint8_t par; uint16_t length_m; };
struct CourseInfo { const char* name; const char* short_name; };
constexpr uint8_t count() { return 0; }
inline const CourseInfo* info(uint8_t) { return nullptr; }
inline const CourseHole* hole(uint8_t, uint8_t) { return nullptr; }
inline uint8_t nearest(int32_t, int32_t) { return 0; }
inline bool greenDistances(uint8_t, uint8_t, int32_t, int32_t, GreenDist&) { return false; }
#endif

}  // namespace course
