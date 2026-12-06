#!/usr/bin/env python3
"""Builds firmware/shot_tracker/course_data.h (green outlines and pars) from OpenStreetMap.

Everything the device needs is compiled in, so nothing is downloaded at the course. The header
holds one or more courses; the device asks which one when a round starts.

  python3 tools/course/make_course.py --list tools/course/courses.json   # the courses the repo ships
  python3 tools/course/make_course.py --course "Chambers Bay"            # just one course
  python3 tools/course/make_course.py --osm-json chambers.json           # offline, from a saved query
  python3 tools/course/make_course.py --course "Chambers Bay" --save-osm chambers.json
  python3 tools/course/make_course.py --course "Gold Mountain" --subcourse Olympic --name "Gold Mountain Olympic"

Each golf=hole line runs tee -> pin, so a hole's green is the golf=green polygon that its last
point falls in (or the nearest one). Pars come from the hole's par tag (or golf:par); --par
overrides them.

Where one golf_course area holds several courses, --subcourse picks one: it matches the name of
a type=sport + golf=course relation the hole belongs to (the OSM wiki's preferred tagging), else
the hole's golf:course:name or description tag.

A --list file is a JSON array with one object per course, using the option names as keys:
  [{"course": "Gold Mountain", "subcourse": "Olympic", "name": "Gold Mountain Olympic",
    "short_name": "Gold Mtn Olympic", "par": [4, 4, ...]}, ...]
"osm_json" and "save_osm" paths are relative to the list file. The order is the order on the
device's menu; saved rounds remember their course by position, so add new courses at the end.

Map data (c) OpenStreetMap contributors, ODbL 1.0.
"""
import argparse
import json
import math
import os
import re
import sys
import time
import urllib.parse
import urllib.request

OVERPASS_URL = "https://overpass-api.de/api/interpreter"
USER_AGENT = "open-gps-make-course/1.0"
REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DEFAULT_OUT = os.path.join(REPO, "firmware", "shot_tracker", "course_data.h")
R_EARTH = 6371008.8
MAX_GREEN_GAP_M = 30  # a hole line ending further than this from every green is an error
MAX_COURSES = 8       # the course menu holds 10 rows, and needs "No course data" and "Back"
SHORT_NAME_MAX = 20   # fits a menu row


def fetch(name):
    """All golf features inside the course whose name matches `name`, plus the golf=course
    relations (with their members) that group its holes into courses."""
    esc = name.replace("\\", "\\\\").replace('"', '\\"')
    q = (f'[out:json][timeout:90];'
         f'(way["leisure"="golf_course"]["name"~"{esc}",i];'
         f'relation["leisure"="golf_course"]["name"~"{esc}",i];)->.c;'
         f'.c out tags;.c map_to_area->.a;'
         f'(way(area.a)["golf"];relation(area.a)["golf"];node(area.a)["golf"];);out tags geom;'
         f'way(area.a)["golf"="hole"];rel(bw)["type"="sport"]["golf"="course"];out body;')
    req = urllib.request.Request(OVERPASS_URL, data=urllib.parse.urlencode({"data": q}).encode(),
                                 headers={"User-Agent": USER_AGENT})
    for attempt in range(3):  # Overpass answers 429/502/504 when busy
        try:
            with urllib.request.urlopen(req, timeout=120) as r:
                return json.load(r)
        except urllib.error.HTTPError as e:
            if e.code not in (429, 502, 503, 504) or attempt == 2:
                raise
            print(f"note: Overpass said {e.code}; retrying in {15 * (attempt + 1)} s", file=sys.stderr)
            time.sleep(15 * (attempt + 1))


def dist_m(a, b):
    p1, p2 = math.radians(a[0]), math.radians(b[0])
    dp, dl = p2 - p1, math.radians(b[1] - a[1])
    h = math.sin(dp / 2) ** 2 + math.cos(p1) * math.cos(p2) * math.sin(dl / 2) ** 2
    return 2 * R_EARTH * math.asin(math.sqrt(h))


def inside(p, poly):
    y, x = p
    c = False
    for i in range(len(poly)):
        (y1, x1), (y2, x2) = poly[i], poly[i - 1]
        if (y1 > y) != (y2 > y) and x < (x2 - x1) * (y - y1) / (y2 - y1) + x1:
            c = not c
    return c


def centroid(poly):
    """Area centroid of a lat/lon ring (flat approximation, fine at green scale).

    Works relative to the first vertex: on raw degrees the shoelace terms are ~1e4 while a green's
    area is ~1e-8, and the cancellation can put the "centroid" outside the green."""
    lat0, lon0 = poly[0]
    k = math.cos(math.radians(lat0))
    a = cx = cy = 0.0
    for i in range(len(poly)):
        y1, x1 = poly[i - 1][0] - lat0, (poly[i - 1][1] - lon0) * k
        y2, x2 = poly[i][0] - lat0, (poly[i][1] - lon0) * k
        cr = x1 * y2 - x2 * y1
        a += cr
        cx += (x1 + x2) * cr
        cy += (y1 + y2) * cr
    if abs(a) < 1e-18:
        return (sum(p[0] for p in poly) / len(poly), sum(p[1] for p in poly) / len(poly))
    return (lat0 + cy / (3 * a), lon0 + cx / (3 * a) / k)


def ring(way):
    pts = [(g["lat"], g["lon"]) for g in way.get("geometry", [])]
    if len(pts) > 1 and pts[0] == pts[-1]:
        pts.pop()  # closed way: drop the repeated first node
    return pts


def subcourse_names(els):
    """For each hole way id, the names that say which course it belongs to."""
    names = {}
    for e in els:
        t = e.get("tags", {})
        if e["type"] == "relation" and t.get("type") == "sport" and t.get("golf") == "course" and t.get("name"):
            for m in e.get("members", []):
                if m["type"] == "way":
                    names.setdefault(m["ref"], []).append(t["name"])
    for e in els:
        t = e.get("tags", {})
        if e["type"] == "way" and t.get("golf") == "hole":
            names.setdefault(e["id"], []).extend(t[k] for k in ("golf:course:name", "description") if t.get(k))
    return names


def hole_par(t, ref):
    """The hole's par tag, else golf:par (some mappers use it on holes). 0 when neither is a number."""
    vals = {}
    for k in ("par", "golf:par"):
        try:
            vals[k] = int(t[k])
        except (KeyError, ValueError):
            pass
    if len(vals) == 2 and vals["par"] != vals["golf:par"]:
        print(f"note: hole {ref} has par={vals['par']} and golf:par={vals['golf:par']}; using par", file=sys.stderr)
    return vals.get("par", vals.get("golf:par", 0))


def build(data, par_override, subcourse=None):
    els = data["elements"]
    course = next((e.get("tags", {}) for e in els if e.get("tags", {}).get("leisure") == "golf_course"), {})
    holes = [e for e in els if e["type"] == "way" and e.get("tags", {}).get("golf") == "hole"]
    greens = [ring(e) for e in els if e["type"] == "way" and e.get("tags", {}).get("golf") == "green"]
    greens = [g for g in greens if len(g) >= 3]
    names = subcourse_names(els)
    if subcourse:
        pat = re.compile(subcourse, re.I)
        holes = [h for h in holes if any(pat.search(n) for n in names.get(h["id"], []))]
    if not holes or not greens:
        what = f" matching --subcourse {subcourse!r}" if subcourse else ""
        sys.exit(f"error: found {len(holes)} golf=hole lines{what} and {len(greens)} golf=green areas; need both")

    out = {}
    for h in holes:
        t = h["tags"]
        try:
            ref = int(t.get("ref", ""))
        except ValueError:
            sys.exit(f"error: hole way {h['id']} has no numeric ref tag")
        if ref in out:
            found = sorted({n for h in holes for n in names.get(h["id"], [])})
            hint = f"; the area holds more than one course, pick one with --subcourse (names seen: {found})" if found \
                else "; the area may hold more than one course, which needs golf=course relations on the map"
            sys.exit(f"error: two golf=hole lines have ref={ref}{'' if subcourse else hint}")
        line = [(g["lat"], g["lon"]) for g in h["geometry"]]
        end = line[-1]
        hits = [g for g in greens if inside(end, g)]
        green = hits[0] if hits else min(greens, key=lambda g: min(dist_m(end, p) for p in g))
        gap = 0 if hits else min(dist_m(end, p) for p in green)
        if gap > MAX_GREEN_GAP_M:
            sys.exit(f"error: hole {ref} ends {gap:.0f} m from the nearest green; check the map")
        out[ref] = {
            "par": hole_par(t, ref),
            "length_m": sum(dist_m(line[i], line[i + 1]) for i in range(len(line) - 1)),
            "tee": line[0],
            "green": green,
            "center": centroid(green),
            "gap": gap,
        }

    refs = sorted(out)
    if refs != list(range(1, len(refs) + 1)):
        sys.exit(f"error: hole numbers aren't 1..N: {refs}")
    if par_override:
        if len(par_override) != len(refs):
            sys.exit(f"error: --par has {len(par_override)} values for {len(refs)} holes")
        for r, p in zip(refs, par_override):
            out[r]["par"] = p
    missing = [r for r in refs if out[r]["par"] not in (3, 4, 5, 6)]
    if missing:
        sys.exit(f"error: no par for hole(s) {missing}; pass --par with one value per hole")
    shared = {}
    for r in refs:
        shared.setdefault(id(out[r]["green"]), []).append(r)
    for rs in shared.values():
        if len(rs) > 1:
            print(f"note: holes {rs} share one green (double green?)", file=sys.stderr)
    return course, [out[r] for r in refs]


def short_name(name, limit=SHORT_NAME_MAX):
    """Fits a menu row: drops a trailing "Golf Course"/"Golf Club"/"Golf Links", then truncates."""
    for suffix in (" Golf Course", " Golf Club", " Golf Links", " Golf & Country Club", " Country Club"):
        if name.lower().endswith(suffix.lower()) and len(name) > len(suffix):
            name = name[: -len(suffix)]
            break
    return name[:limit].rstrip()


def c_string(s):
    return s.replace("\\", "\\\\").replace('"', '\\"')


def e7(p):
    return f"{{{round(p[0] * 1e7)}, {round(p[1] * 1e7)}}}"


def write_header(path, courses):
    """courses: dicts with name, short_name, holes and source."""
    pts, rows, infos = [], [], []
    first_pt = first_hole = 0  # indexes into the arrays, which the comment lines don't count
    for c in courses:
        total = sum(h["par"] for h in c["holes"])
        pts.append(f"    // {c['name']}")
        rows.append(f"    // {c['name']}, par {total}")
        infos.append(f"    {{\"{c_string(c['name'])}\", \"{c_string(c['short_name'])}\", {len(c['holes'])}, {first_hole}, "
                     f"{e7(c['holes'][0]['tee'])}}},  // par {total}, {c['source']}")
        first_hole += len(c["holes"])
        for i, h in enumerate(c["holes"], 1):
            pts += [f"    {e7(p)}," for p in h["green"]]
            rows.append(f"    {{{h['par']}, {round(h['length_m'])}, {e7(h['center'])}, {first_pt}, {len(h['green'])}}},  // {i}")
            first_pt += len(h["green"])
    if first_pt > 0xFFFF:
        sys.exit(f"error: {first_pt} green outline points don't fit the header's 16-bit indexes; build fewer courses")
    text = f"""// Generated by tools/course/make_course.py on {time.strftime('%Y-%m-%d')}.
// Regenerate rather than editing by hand.
// Map data (c) OpenStreetMap contributors, ODbL 1.0: https://www.openstreetmap.org/copyright
#pragma once
#include <stdint.h>

constexpr uint8_t COURSE_COUNT = {len(courses)};

struct CourseLatLon {{ int32_t lat_e7, lon_e7; }};
struct CourseHole {{
  uint8_t par;
  uint16_t length_m;     // along the mapped hole line, tee to pin
  CourseLatLon center;   // centre of the green
  uint16_t first, count; // its outline in COURSE_GREEN_PTS
}};
struct CourseInfo {{
  const char* name;
  const char* short_name;  // fits a menu row
  uint8_t hole_count;
  uint16_t first_hole;     // its holes in COURSE_HOLES
  CourseLatLon first_tee;  // start of hole 1's line; picks between courses that share a site
}};

static const CourseLatLon COURSE_GREEN_PTS[] = {{
{chr(10).join(pts)}
}};

static const CourseHole COURSE_HOLES[] = {{
{chr(10).join(rows)}
}};

// In menu order. Saved rounds refer to a course by its position here (1 = first).
static const CourseInfo COURSES[COURSE_COUNT] = {{
{chr(10).join(infos)}
}};
"""
    with open(path, "w") as f:
        f.write(text)


def load_course(spec, base_dir, cache):
    """One course from a spec dict (the option names as keys). cache saves re-downloading a site
    that holds several courses."""
    if spec.get("osm_json"):
        p = os.path.join(base_dir, spec["osm_json"])
        with open(p) as f:
            data = json.load(f)
        source = f"OpenStreetMap (saved Overpass query {os.path.basename(p)})"
    else:
        q = spec["course"]
        if q not in cache:
            cache[q] = fetch(q)
        data = cache[q]
        source = f"OpenStreetMap (Overpass, \"{q}\")"
        if spec.get("save_osm"):
            with open(os.path.join(base_dir, spec["save_osm"]), "w") as f:
                json.dump(data, f)
    par = spec.get("par")
    if isinstance(par, str):
        par = [int(p) for p in par.split(",")]
    sub = spec.get("subcourse")
    course, holes = build(data, par, sub)
    name = spec.get("name") or course.get("name", "Unknown course")
    short = spec.get("short_name") or short_name(name)
    if len(short) > SHORT_NAME_MAX:
        sys.exit(f"error: short name {short!r} is longer than {SHORT_NAME_MAX} characters")
    if sub:
        source += f", subcourse \"{sub}\""
    return {"name": name, "short_name": short, "holes": holes, "source": source}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    src = ap.add_mutually_exclusive_group(required=True)
    src.add_argument("--course", help="course name to look up on OpenStreetMap (regex, case-insensitive)")
    src.add_argument("--osm-json", help="saved Overpass JSON to build from instead of downloading")
    src.add_argument("--list", help="JSON file listing several courses to build into one header")
    ap.add_argument("--save-osm", help="also save the downloaded Overpass JSON here")
    ap.add_argument("--subcourse", help="pick one course of a site with several (regex, case-insensitive)")
    ap.add_argument("--name", help="course name to show, instead of the map's")
    ap.add_argument("--short-name", help=f"name for the menu, at most {SHORT_NAME_MAX} characters")
    ap.add_argument("--par", help="comma-separated pars for holes 1..N, overriding the map")
    ap.add_argument("--out", default=DEFAULT_OUT, help="header to write (default: %(default)s)")
    a = ap.parse_args()

    if a.list:
        if any([a.save_osm, a.subcourse, a.name, a.short_name, a.par]):
            sys.exit("error: with --list, put per-course options in the list file")
        with open(a.list) as f:
            specs = json.load(f)
        base = os.path.dirname(os.path.abspath(a.list))
    else:
        specs = [{"course": a.course, "osm_json": a.osm_json, "save_osm": a.save_osm, "subcourse": a.subcourse,
                  "name": a.name, "short_name": a.short_name, "par": a.par}]
        base = os.getcwd()
    if not 1 <= len(specs) <= MAX_COURSES:
        sys.exit(f"error: {len(specs)} courses; the device menu holds 1 to {MAX_COURSES}")

    cache, courses = {}, []
    for spec in specs:
        courses.append(load_course(spec, base, cache))
    write_header(a.out, courses)

    for c in courses:
        total = sum(h["par"] for h in c["holes"])
        print(f"{c['name']} ({c['short_name']}): {len(c['holes'])} holes, par {total}")
        for i, h in enumerate(c["holes"], 1):
            note = f"  (line ends {h['gap']:.0f} m off the green)" if h["gap"] else ""
            print(f"  {i:2}  par {h['par']}  {h['length_m'] * 1.0936133:4.0f} yds  green {len(h['green'])} pts{note}")
    print(f"-> {os.path.relpath(a.out)}")


if __name__ == "__main__":
    main()
