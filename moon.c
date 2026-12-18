/* Same moon. Two rooms, two cities, one moon.
   A tiny low-poly renderer: triangles, pixel textures, warm lights,
   cube shadow maps, two people and one long take.
   Reads a time in seconds on stdin, writes one RGB frame + triangle count. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define OW 1080                                   /* what we hand over */
#define OH 1200
#define SS 2                                      /* 2x2 samples a pixel */
#define RW (OW * SS)
#define RH (OH * SS)
#define MAXT 60000
#define PI 3.14159265f

typedef struct { float x, y, z; } v3;
typedef struct { float u, v; } v2;
static v3 V(float x, float y, float z) { v3 r = {x, y, z}; return r; }
static v2 UV(float u, float v) { v2 r = {u, v}; return r; }
static v3 add(v3 a, v3 b) { return V(a.x + b.x, a.y + b.y, a.z + b.z); }
static v3 sub(v3 a, v3 b) { return V(a.x - b.x, a.y - b.y, a.z - b.z); }
static v3 mul(v3 a, float s) { return V(a.x * s, a.y * s, a.z * s); }
static float dot(v3 a, v3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static v3 cross(v3 a, v3 b) {
    return V(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z,
             a.x * b.y - a.y * b.x);
}
static float len(v3 a) { return sqrtf(dot(a, a)); }
static v3 unit(v3 a) { return mul(a, 1 / len(a)); }
static float clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static float ease(float t, float a, float b) {
    t = clamp01((t - a) / (b - a));
    return t * t * (3 - 2 * t);
}
static float lerp(float a, float b, float k) { return a + (b - a) * k; }
static v3 mix(v3 a, v3 b, float k) { return add(a, mul(sub(b, a), k)); }
static float hash(float x, float y) {
    float h = sinf(x * 127.1f + y * 311.7f) * 43758.5453f;
    return h - floorf(h);
}
static v3 rgb(int r, int g, int b) { return V(r / 255.f, g / 255.f, b / 255.f); }

/* ---------- the story, in seconds ---------- */
#define PARIS_SENDS   3.8f      /* his message leaves */
#define PARIS_HEART   4.5f
#define HE_STANDS     5.2f
#define HE_ARRIVES    7.0f
#define THROUGH_MOON  8.6f      /* Paris -> Casablanca */
#define HER_PHONE     9.4f      /* the message lands */
#define SHE_PICKS    10.4f
#define SHE_TYPES    11.2f
#define HER_HEART    12.5f
#define SHE_STANDS   13.4f
#define SHE_ARRIVES  15.2f
#define SPLIT        15.6f

/* ---------- pixel textures ---------- */
enum { PLAIN, WOOD, STRIPES, PLASTER, ZELLIGE, RUG, SHEET, CURTAIN,
       SKY_PARIS, SKY_HOME, PHONE_PARIS, PHONE_HOME, TICKET, LANTERN,
       SCREEN, PHOTO, BULB, TOWER, MINARET, LASER };
static float now;                                  /* time, for textures */

static v3 moon_sky(float u, float v, v3 top, v3 low) {
    v3 c = mix(low, top, clamp01(v * 1.3f - 0.1f));
    float sx = floorf(u * 260), sy = floorf(v * 160);
    float tw = 0.6f + 0.4f * sinf(now * 3 + hash(sx, sy) * 40);
    if (hash(sx, sy) > 0.988f) c = add(c, mul(V(1, 1, 1), 0.45f * tw));
    float dx = (u - 0.62f) * 1.6f, dy = v - 0.74f;  /* the same moon */
    float d = sqrtf(dx * dx + dy * dy);
    if (d < 0.075f) {
        float m = hash(floorf(u * 140), floorf(v * 140));
        float sea = expf(-powf((dx + 0.02f) * 40, 2) - powf((dy - 0.015f) * 30, 2));
        return mul(rgb(250, 244, 220), 2.2f * (m > 0.82f ? 0.86f : 1) * (1 - 0.12f * sea));
    }
    return add(c, mul(rgb(160, 170, 210), 0.5f * expf(-(d - 0.075f) * 14)));
}

static v3 paris_sky(float u, float v) {
    v3 c = moon_sky(u, v, rgb(14, 18, 48), rgb(60, 40, 80));
    float roof = 0.16f + 0.07f * hash(floorf(u * 13), 3);
    if (fmodf(u * 13, 1) < 0.08f) roof += 0.03f;    /* chimneys */
    if (v < roof) {                                 /* zinc roofs, lit windows */
        float wx = fmodf(u * 70, 1), wy = fmodf(v * 50, 1);
        if (wx > 0.3f && wx < 0.7f && wy > 0.25f && wy < 0.75f &&
            hash(floorf(u * 70), floorf(v * 50)) > 0.72f)
            return mul(rgb(255, 196, 120), 1.4f);
        return mix(rgb(30, 32, 52), rgb(52, 56, 82), v / roof);
    }
    return c;
}

static v3 home_sky(float u, float v) {
    v3 c = moon_sky(u, v, rgb(10, 20, 56), rgb(40, 52, 96));
    if (u > 0.36f && u < 0.66f && v > 0.14f) {               /* the prayer hall */
        float hu = (u - 0.36f) / 0.3f;
        float roof = 0.205f + 0.025f * (1 - fabsf(fmodf(hu * 4, 1) * 2 - 1));
        if (v < 0.2f) {
            if (fmodf(hu * 40, 1) > 0.45f && v > 0.155f && v < 0.19f)
                return mul(rgb(255, 210, 140), 1.3f);          /* lit arches */
            return mul(rgb(220, 190, 150), 0.8f);
        }
        if (v < roof) return mul(rgb(40, 150, 100), 0.85f);   /* green tile roofs */
    }
    if (v < 0.17f) {                                          /* the sea */
        v3 sea = mix(rgb(8, 14, 36), rgb(26, 40, 78), v / 0.17f);
        float glint = fabsf(u - 0.62f) < 0.03f * (1 + 4 * (0.17f - v)) &&
                      hash(floorf(u * 160), floorf(v * 90 + now * 3)) > 0.55f;
        if (glint) sea = mul(rgb(220, 225, 255), 0.9f);
        if (v < 0.1f) {                                       /* the city in front */
            float roof = 0.05f + 0.04f * hash(floorf(u * 9), 1);
            if (v < roof) {
                if (hash(floorf(u * 70), floorf(v * 80)) > 0.72f)
                    return mul(rgb(255, 170, 90), 1.2f);
                return rgb(40, 42, 62);
            }
        }
        return sea;
    }
    float px = u - 0.80f;                          /* a palm tree */
    if (fabsf(px + (v - 0.1f) * 0.08f) < 0.006f && v < 0.5f) return rgb(18, 14, 18);
    for (int k = 0; k < 7; k++) {
        float a = k * 0.9f + 0.3f + 0.03f * sinf(now * 1.3f + k);
        float lx = cosf(a), ly = sinf(a) * 0.6f - 0.2f;
        float s = (px * lx + (v - 0.5f) * ly);
        float off2 = fabsf(px * ly - (v - 0.5f) * lx);
        if (s > 0 && s < 0.12f && off2 < 0.01f * (1 - s / 0.12f) + 0.002f)
            return rgb(18, 14, 18);
    }
    return c;
}

/* the phone screens tell the story */
static v3 phone(float u, float v, int home) {
    float on = home ? ease(now, HER_PHONE, HER_PHONE + 0.2f) *
                          (1 - ease(now, SHE_STANDS - 0.2f, SHE_STANDS))
                    : ease(now, 0.4f, 0.6f) * (1 - ease(now, HE_STANDS, HE_STANDS + 0.2f));
    if (on < 0.02f) return rgb(6, 6, 9);
    v3 c = mul(rgb(24, 28, 40), 0.4f + 0.8f * on);
    float x = floorf(u * 24) / 24, y = floorf(v * 44) / 44;
    if (y > 0.9f) return mul(rgb(40, 44, 60), on);                 /* top bar */
    if (!home) {
        if (y > 0.7f && y < 0.8f && x > 0.3f && x < 0.88f && now > PARIS_SENDS)
            return mul(rgb(60, 140, 255), 1.4f * on);                  /* sent */
        if (now < PARIS_SENDS && y > 0.06f && y < 0.12f && x > 0.08f &&
            x < 0.12f + 0.7f * clamp01((now - 1.2f) / 2.4f))
            return mul(rgb(220, 220, 230), 1.2f * on);                 /* typing */
        if (y > 0.55f && y < 0.66f && x > 0.58f && x < 0.88f && now > PARIS_HEART)
            return mul(rgb(255, 80, 110), 1.6f * on);
    } else {
        if (y > 0.7f && y < 0.8f && x > 0.12f && x < 0.7f)
            return mul(rgb(225, 225, 235), 1.3f * on);                 /* his */
        if (y > 0.58f && y < 0.66f && x > 0.12f && x < 0.3f && now > PARIS_HEART)
            return mul(rgb(255, 80, 110), 1.4f * on);
        if (now > SHE_TYPES && now < HER_HEART && y > 0.06f && y < 0.12f &&
            x > 0.08f && x < 0.12f + 0.7f * clamp01((now - SHE_TYPES) / 1.2f))
            return mul(rgb(220, 220, 230), 1.2f * on);
        if (now > HER_HEART && y > 0.42f && y < 0.54f && x > 0.5f && x < 0.88f)
            return mul(rgb(255, 80, 110), 1.7f * on);
    }
    return c;
}

static v3 texture(int tex, v3 col, float u, float v) {
    float n = hash(floorf(u * 32), floorf(v * 32));
    switch (tex) {
    case WOOD: {
        float plank = floorf(v * 6);
        float grain = hash(floorf(u * 48), plank) * 0.1f;
        float edge = fmodf(v * 6, 1) < 0.05f ? 0.6f : 1;
        return mul(col, (0.82f + 0.18f * hash(plank, 7) + grain) * edge);
    }
    case STRIPES: {
        int s = (int)floorf(u * 10) % 2;
        float dot_ = (fmodf(u * 20, 1) < 0.25f && fmodf(v * 12, 1) < 0.2f);
        return mul(s ? col : mul(col, 0.88f), 1 - 0.1f * dot_);
    }
    case PLASTER: return mul(col, 0.95f + 0.05f * n);
    case ZELLIGE: {                                 /* tiles of the home */
        int i = (int)floorf(u * 8), j = (int)floorf(v * 8);
        float fu = fmodf(u * 8, 1) - 0.5f, fv = fmodf(v * 8, 1) - 0.5f;
        if (fabsf(fu) > 0.46f || fabsf(fv) > 0.46f) return rgb(220, 214, 200);
        float star = fabsf(fu) + fabsf(fv);
        if (star < 0.22f) return rgb(230, 190, 90);
        if (star < 0.26f) return rgb(240, 236, 225);
        v3 tiles[3] = {rgb(30, 80, 150), rgb(30, 120, 90), rgb(235, 230, 215)};
        return tiles[(i + j) % 2 ? 2 : (i / 2 + j / 2) % 2];
    }
    case RUG: {
        float d = fabsf(fmodf(u * 6, 1) - 0.5f) + fabsf(fmodf(v * 4, 1) - 0.5f);
        if (fabsf(u - 0.5f) > 0.44f || fabsf(v - 0.5f) > 0.42f) return rgb(230, 200, 140);
        return d < 0.22f ? rgb(240, 200, 120) : d < 0.3f ? rgb(30, 40, 90) : col;
    }
    case SHEET: {
        int c = ((int)floorf(u * 8) + (int)floorf(v * 8)) % 2;
        return mul(col, c ? 1 : 0.92f);
    }
    case CURTAIN: return mul(col, 0.85f + 0.15f * sinf(v * PI * 30));
    case SKY_PARIS: return paris_sky(u, v);
    case SKY_HOME: return home_sky(u, v);
    case PHONE_PARIS: return phone(u, v, 0);
    case PHONE_HOME: return phone(u, v, 1);
    case TICKET: {
        if (u > 0.72f && fmodf(v * 8, 1) < 0.5f) return rgb(60, 60, 70);
        if (v > 0.65f) return rgb(40, 90, 170);
        return fmodf(v * 10, 1) < 0.3f && u < 0.6f ? rgb(90, 90, 100)
                                                  : rgb(245, 242, 232);
    }
    case LANTERN: {
        float holes = (fmodf(u * 10, 1) < 0.4f && fmodf(v * 6, 1) < 0.5f);
        float fl = 1 + 0.1f * sinf(now * 13) + 0.06f * sinf(now * 31);
        return holes ? mul(rgb(255, 170, 70), 2.4f * fl) : rgb(70, 50, 30);
    }
    case SCREEN: return mul(rgb(70, 110, 190), 0.5f + 0.1f * n);
    case PHOTO: return u < 0.5f ? rgb(200, 120, 100) : rgb(90, 120, 170);
    case BULB: return mul(col, 1.6f + 0.6f * sinf(now * 3 + col.x * 40));
    case TOWER: {                                   /* the Eiffel Tower, lit */
        float lat = (fmodf(u * 6 + v * 6, 1) < 0.18f || fmodf(u * 6 - v * 6 + 9, 1) < 0.18f);
        v3 c = mul(rgb(255, 170, 70), lat ? 1.5f : 0.75f);
        if (hash(floorf(u * 12), floorf(v * 40) + floorf(now * 8)) > 0.97f)
            c = mul(rgb(255, 250, 230), 3.0f);       /* it sparkles */
        return c;
    }
    case MINARET: {                                 /* Hassan II, floodlit */
        float lx = u * 2 - 1, ly = v;
        v3 stone = mix(rgb(150, 125, 95), rgb(235, 205, 160), 0.4f + 0.6f * ly);
        if (fabsf(lx) > 0.86f) return mul(stone, 0.75f);
        float band = fmodf(ly * 9, 1);
        if (band > 0.82f) return mul(rgb(40, 150, 110), 1.1f);
        if (fabsf(lx) < 0.4f && band > 0.2f && band < 0.7f)
            return (band > 0.62f - 0.15f * lx * lx) ? stone : mul(rgb(40, 130, 100), 0.9f);
        return mul(stone, 1.1f);
    }
    case LASER: return mul(rgb(90, 255, 140), 1.6f);
    }
    return col;
}
static int glows(int tex) {
    return tex == SKY_PARIS || tex == SKY_HOME || tex == PHONE_PARIS ||
           tex == PHONE_HOME || tex == LANTERN || tex == SCREEN || tex == BULB ||
           tex == TOWER || tex == MINARET || tex == LASER;
}

/* ---------- building with triangles ---------- */
typedef struct { v3 p[3]; v2 t[3]; v3 col, n; int tex; } Tri;
static Tri T[MAXT];
static int nt;
static v3 C;
static int TEX;

static void paint(int tex, v3 col) { TEX = tex; C = col; }
static void tri(v3 a, v3 b, v3 c, v2 ta, v2 tb, v2 tc) {
    if (nt >= MAXT) return;
    Tri *t = &T[nt++];
    t->p[0] = a; t->p[1] = b; t->p[2] = c;
    t->t[0] = ta; t->t[1] = tb; t->t[2] = tc;
    t->col = C; t->tex = TEX;
}
static void quad(v3 a, v3 b, v3 c, v3 d, float su, float sv) {
    tri(a, b, c, UV(0, 0), UV(su, 0), UV(su, sv));
    tri(a, c, d, UV(0, 0), UV(su, sv), UV(0, sv));
}
static void box(v3 lo, v3 hi, float s) {
    float x0 = lo.x, y0 = lo.y, z0 = lo.z, x1 = hi.x, y1 = hi.y, z1 = hi.z;
    float dx = (x1 - x0) * s, dy = (y1 - y0) * s, dz = (z1 - z0) * s;
    quad(V(x0, y1, z0), V(x1, y1, z0), V(x1, y1, z1), V(x0, y1, z1), dx, dz);
    quad(V(x0, y0, z1), V(x1, y0, z1), V(x1, y1, z1), V(x0, y1, z1), dx, dy);
    quad(V(x1, y0, z0), V(x0, y0, z0), V(x0, y1, z0), V(x1, y1, z0), dx, dy);
    quad(V(x0, y0, z0), V(x0, y0, z1), V(x0, y1, z1), V(x0, y1, z0), dz, dy);
    quad(V(x1, y0, z1), V(x1, y0, z0), V(x1, y1, z0), V(x1, y1, z1), dz, dy);
    quad(V(x0, y0, z0), V(x1, y0, z0), V(x1, y0, z1), V(x0, y0, z1), dx, dz);
}
static void cylinder(v3 b, float r, float h, int n, float r2) {
    for (int i = 0; i < n; i++) {
        float a0 = 2 * PI * i / n, a1 = 2 * PI * (i + 1) / n;
        v3 p0 = add(b, V(r * cosf(a0), 0, r * sinf(a0)));
        v3 p1 = add(b, V(r * cosf(a1), 0, r * sinf(a1)));
        v3 q0 = add(b, V(r2 * cosf(a0), h, r2 * sinf(a0)));
        v3 q1 = add(b, V(r2 * cosf(a1), h, r2 * sinf(a1)));
        quad(p0, p1, q1, q0, (float)i / n, 1);
        tri(add(b, V(0, h, 0)), q0, q1, UV(.5f, .5f), UV(0, 0), UV(1, 0));
    }
}
static void ellipsoid(v3 c, float rx, float ry, float rz, int n) {
    for (int i = 0; i < n; i++)
        for (int j = 0; j < 2 * n; j++) {
            float a0 = PI * i / n - PI / 2, a1 = PI * (i + 1) / n - PI / 2;
            float b0 = PI * j / n, b1 = PI * (j + 1) / n;
            v3 p[4] = {V(cosf(a0) * cosf(b0), sinf(a0), cosf(a0) * sinf(b0)),
                       V(cosf(a0) * cosf(b1), sinf(a0), cosf(a0) * sinf(b1)),
                       V(cosf(a1) * cosf(b1), sinf(a1), cosf(a1) * sinf(b1)),
                       V(cosf(a1) * cosf(b0), sinf(a1), cosf(a1) * sinf(b0))};
            for (int k = 0; k < 4; k++) p[k] = add(c, V(p[k].x * rx, p[k].y * ry, p[k].z * rz));
            if (i == 0) tri(p[0], p[2], p[3], UV(0, 0), UV(1, 1), UV(0, 1));
            else if (i == n - 1) tri(p[0], p[1], p[2], UV(0, 0), UV(1, 0), UV(1, 1));
            else quad(p[0], p[1], p[2], p[3], 1, 1);
        }
}
static void ball(v3 c, float r, int n) { ellipsoid(c, r, r, r, n); }
/* a smooth limb: an n-sided prism from a to b, elliptical, tapered */
static void limb(v3 a, v3 b, float ra, float rb, v3 side, float squash, int n) {
    v3 ax = unit(sub(b, a));
    v3 s = unit(sub(side, mul(ax, dot(side, ax))));
    v3 f = cross(ax, s);
    for (int i = 0; i < n; i++) {
        float a0 = 2 * PI * i / n, a1 = 2 * PI * (i + 1) / n;
        v3 d0 = add(mul(s, cosf(a0)), mul(f, sinf(a0) * squash));
        v3 d1 = add(mul(s, cosf(a1)), mul(f, sinf(a1) * squash));
        quad(add(a, mul(d0, ra)), add(a, mul(d1, ra)), add(b, mul(d1, rb)),
             add(b, mul(d0, rb)), 1, 1);
        tri(b, add(b, mul(d0, rb)), add(b, mul(d1, rb)), UV(0, 0), UV(1, 0), UV(1, 1));
        tri(a, add(a, mul(d1, ra)), add(a, mul(d0, ra)), UV(0, 0), UV(1, 0), UV(1, 1));
    }
}

/* a wall with a window hole, facing +z, at depth z */
static void wall_with_window(float z, float w, float h, float wx0, float wx1,
                             float wy0, float wy1, float ox, int tex2,
                             float split) {
    float x0 = ox - w / 2, x1 = ox + w / 2;
    float parts[4][4] = {{x0, 0, x1, wy0}, {x0, wy1, x1, h},
                         {x0, wy0, ox + wx0, wy1}, {ox + wx1, wy0, x1, wy1}};
    for (int k = 0; k < 4; k++) {
        float a = parts[k][0], b = parts[k][1], c = parts[k][2], d = parts[k][3];
        if (tex2 >= 0 && b < split) {              /* tiles below */
            int keep = TEX; v3 kc = C;
            float top = fminf(d, split);
            paint(tex2, C);
            quad(V(a, b, z), V(c, b, z), V(c, top, z), V(a, top, z),
                 (c - a) * .5f, (top - b) * .5f);
            paint(keep, kc);
            if (d > split)
                quad(V(a, split, z), V(c, split, z), V(c, d, z), V(a, d, z),
                     (c - a) * .5f, (d - split) * .5f);
        } else {
            quad(V(a, b, z), V(c, b, z), V(c, d, z), V(a, d, z),
                 (c - a) * .5f, (d - b) * .5f);
        }
    }
}

/* ---------- Paris: a small bedroom, a suitcase, a desk ---------- */
#define HX 30.0f
static const v3 PARIS_PHONE = {0.95f, 0.79f, -1.25f};
static const v3 HOME_PHONE = {HX - 0.55f, 0.47f, -1.35f};
static const v3 MOON_AT = {1.7f, 3.39f, -7};      /* u .62, v .74 */

static void sky_above(float o) {                   /* more sky, for the flight up */
    v3 a = V(o - 4.5f, 5, -7), b = V(o + 5.5f, 5, -7), c = V(o + 5.5f, 11, -7), d = V(o - 4.5f, 11, -7);
    tri(a, b, c, UV(0, 1), UV(1, 1), UV(1, 1.97f));
    tri(a, c, d, UV(0, 1), UV(1, 1.97f), UV(0, 1.97f));
}

static void eiffel(v3 b, float s) {                /* far away, but in 3D */
    paint(TOWER, V(1, 1, 1));
    float lv[5][2] = {{0, 0.42f}, {0.32f, 0.2f}, {0.62f, 0.12f}, {1.2f, 0.05f}, {2.0f, 0.012f}};
    for (int k = 0; k < 4; k++) {
        float sx = k % 2 ? 1 : -1, sz = k / 2 ? 1 : -1;
        for (int i = 0; i < 4; i++) {
            v3 p0 = add(b, mul(V(sx * lv[i][1], lv[i][0], sz * lv[i][1]), s));
            v3 p1 = add(b, mul(V(sx * lv[i + 1][1], lv[i + 1][0], sz * lv[i + 1][1]), s));
            limb(p0, p1, (0.06f - 0.012f * i) * s, (0.05f - 0.012f * i) * s, V(1, 0, 0), 1, 4);
        }
    }
    for (int i = 1; i < 4; i++) {                  /* the platforms */
        float r = lv[i][1] * 1.15f, y = lv[i][0];
        box(add(b, mul(V(-r, y - 0.02f, -r), s)), add(b, mul(V(r, y + 0.02f, r), s)), 1);
    }
    for (int i = 0; i < 9; i++) {                  /* the first-floor arch */
        float a0 = PI * i / 9, a1 = PI * (i + 1) / 9;
        v3 p0 = add(b, mul(V(-0.3f * cosf(a0), 0.08f + 0.2f * sinf(a0), -0.32f), s));
        v3 p1 = add(b, mul(V(-0.3f * cosf(a1), 0.08f + 0.2f * sinf(a1), -0.32f), s));
        limb(p0, p1, 0.015f * s, 0.015f * s, V(0, 0, 1), 1, 4);
    }
    limb(add(b, V(0, 2.0f * s, 0)), add(b, V(0, 2.25f * s, 0)), 0.01f * s, 0.003f, V(1, 0, 0), 1, 4);
}

static void paris(void) {
    paint(WOOD, rgb(150, 95, 60));
    quad(V(-2, 0, 2), V(2, 0, 2), V(2, 0, -2), V(-2, 0, -2), 1, 1);
    paint(PLASTER, rgb(230, 225, 215));
    quad(V(-2, 2.8f, -2), V(2, 2.8f, -2), V(2, 2.8f, 2), V(-2, 2.8f, 2), 2, 2);
    paint(STRIPES, rgb(200, 210, 190));
    wall_with_window(-2, 4, 2.8f, -0.2f, 1.1f, 1.0f, 2.3f, 0, -1, 0);
    quad(V(-2, 0, 2), V(-2, 0, -2), V(-2, 2.8f, -2), V(-2, 2.8f, 2), 2, 1.4f);
    quad(V(2, 0, -2), V(2, 0, 2), V(2, 2.8f, 2), V(2, 2.8f, -2), 2, 1.4f);
    quad(V(2, 0, 2), V(-2, 0, 2), V(-2, 2.8f, 2), V(2, 2.8f, 2), 2, 1.4f);
    paint(SKY_PARIS, V(1, 1, 1));                  /* the city outside */
    quad(V(-4.5f, -1.2f, -7), V(5.5f, -1.2f, -7), V(5.5f, 5, -7),
         V(-4.5f, 5, -7), 1, 1);
    sky_above(0);
    eiffel(V(0.2f, -0.05f, -6.6f), 1.05f);
    paint(PLAIN, rgb(240, 238, 230));              /* window frame */
    box(V(-0.25f, 0.95f, -2.1f), V(1.15f, 1.0f, -1.85f), 1);
    box(V(-0.25f, 2.3f, -2.05f), V(1.15f, 2.35f, -1.95f), 1);
    box(V(-0.25f, 1.0f, -2.04f), V(-0.2f, 2.3f, -1.96f), 1);
    box(V(1.1f, 1.0f, -2.04f), V(1.15f, 2.3f, -1.96f), 1);
    box(V(0.42f, 1.0f, -2.03f), V(0.48f, 2.3f, -1.99f), 1);
    box(V(-0.2f, 1.62f, -2.03f), V(1.1f, 1.66f, -1.99f), 1);
    paint(PLAIN, rgb(60, 60, 64));                 /* the balcony rail */
    box(V(-0.3f, 1.3f, -2.42f), V(1.2f, 1.34f, -2.38f), 1);
    for (int i = 0; i < 16; i++)
        box(V(-0.28f + i * 0.095f, 1.0f, -2.41f), V(-0.26f + i * 0.095f, 1.3f, -2.39f), 1);
    paint(PLAIN, rgb(60, 60, 66));                 /* curtain rod */
    box(V(-0.7f, 2.48f, -1.93f), V(1.6f, 2.51f, -1.9f), 1);
    /* bed and the open suitcase */
    paint(WOOD, rgb(110, 70, 45)); box(V(-2, 0, -1.2f), V(-0.6f, 0.35f, 1.2f), 1);
    box(V(-2, 0.35f, -1.24f), V(-0.6f, 0.95f, -1.2f), 1);
    paint(SHEET, rgb(170, 190, 220)); box(V(-1.98f, 0.35f, -1.15f), V(-0.62f, 0.55f, 1.15f), 1);
    paint(PLAIN, rgb(245, 245, 240)); ellipsoid(V(-1.5f, 0.62f, -0.88f), 0.38f, 0.09f, 0.2f, 5);
    paint(SHEET, rgb(120, 70, 80)); box(V(-1.99f, 0.555f, 0.3f), V(-0.61f, 0.6f, 1.16f), 1);
    paint(PLAIN, rgb(60, 70, 110));
    box(V(-1.6f, 0.6f, 0.0f), V(-0.8f, 0.8f, 0.6f), 1);
    quad(V(-1.6f, 0.8f, 0.0f), V(-0.8f, 0.8f, 0.0f), V(-0.8f, 1.25f, -0.35f),
         V(-1.6f, 1.25f, -0.35f), 1, 1);
    paint(PLAIN, rgb(220, 180, 70)); box(V(-1.5f, 0.8f, 0.1f), V(-1.2f, 0.85f, 0.5f), 1);
    paint(PLAIN, rgb(200, 90, 90)); box(V(-1.15f, 0.8f, 0.15f), V(-0.9f, 0.87f, 0.45f), 1);
    paint(PLAIN, rgb(240, 240, 235)); box(V(-1.45f, 0.85f, 0.15f), V(-1.25f, 0.9f, 0.3f), 1);
    /* desk, lamp, laptop, mug, the ticket */
    paint(WOOD, rgb(140, 100, 65)); box(V(0.3f, 0.72f, -1.7f), V(1.7f, 0.78f, -1.0f), 1);
    for (int i = 0; i < 4; i++)
        box(V(i % 2 ? 1.62f : 0.32f, 0, i / 2 ? -1.08f : -1.68f),
            V(i % 2 ? 1.68f : 0.38f, 0.72f, i / 2 ? -1.02f : -1.62f), 1);
    paint(PLAIN, rgb(50, 50, 55)); cylinder(V(1.45f, 0.78f, -1.55f), 0.09f, 0.03f, 10, 0.09f);
    limb(V(1.45f, 0.8f, -1.55f), V(1.45f, 1.16f, -1.52f), 0.015f, 0.015f, V(1, 0, 0), 1, 6);
    paint(LANTERN, V(1, 1, 1)); cylinder(V(1.4f, 1.12f, -1.5f), 0.14f, 0.16f, 12, 0.06f);
    paint(PLAIN, rgb(70, 70, 78)); box(V(0.45f, 0.78f, -1.6f), V(0.85f, 0.8f, -1.3f), 1);
    quad(V(0.45f, 0.8f, -1.6f), V(0.85f, 0.8f, -1.6f), V(0.85f, 1.05f, -1.66f),
         V(0.45f, 1.05f, -1.66f), 1, 1);
    paint(SCREEN, V(1, 1, 1));
    quad(V(0.47f, 0.82f, -1.595f), V(0.83f, 0.82f, -1.595f),
         V(0.83f, 1.03f, -1.65f), V(0.47f, 1.03f, -1.65f), 1, 1);
    paint(PLAIN, rgb(230, 230, 225)); cylinder(V(1.25f, 0.78f, -1.2f), 0.05f, 0.1f, 10, 0.05f);
    paint(PLAIN, rgb(70, 40, 30)); cylinder(V(1.25f, 0.87f, -1.2f), 0.045f, 0.005f, 10, 0.045f);
    paint(TICKET, V(1, 1, 1));
    quad(V(0.6f, 0.785f, -1.15f), V(0.85f, 0.785f, -1.2f), V(0.87f, 0.785f, -1.08f),
         V(0.62f, 0.785f, -1.03f), 1, 1);
    paint(PLAIN, rgb(40, 40, 46));
    box(V(1.02f, 0.785f, -1.5f), V(1.22f, 0.8f, -1.38f), 1);   /* a notebook */
    paint(PHOTO, V(1, 1, 1));                      /* a photo on the wall */
    quad(V(1.99f, 1.5f, -0.9f), V(1.99f, 1.5f, -0.3f), V(1.99f, 1.95f, -0.3f),
         V(1.99f, 1.95f, -0.9f), 1, 1);
    for (int i = 0; i < 40; i++) {                 /* fairy lights */
        float f = i / 39.0f, x = -1.95f + 3.9f * f;
        v3 cols[3] = {rgb(255, 190, 110), rgb(255, 120, 90), rgb(255, 220, 160)};
        paint(BULB, cols[i % 3]);
        ball(V(x, 2.62f - 0.14f * sinf(f * PI * 4) * sinf(f * PI * 4), -1.97f), 0.02f, 3);
    }
    paint(WOOD, rgb(110, 75, 50));                 /* a shelf of books */
    box(V(-1.98f, 1.6f, 0.4f), V(-1.75f, 1.63f, 1.5f), 1);
    for (int i = 0; i < 12; i++) {
        v3 bc[4] = {rgb(150, 50, 50), rgb(50, 80, 130), rgb(200, 170, 90), rgb(70, 110, 80)};
        paint(PLAIN, bc[i % 4]);
        float h = 0.18f + 0.06f * hash(i, 2);
        box(V(-1.96f, 1.63f, 0.45f + i * 0.08f), V(-1.78f, 1.63f + h, 0.51f + i * 0.08f), 1);
    }
    paint(PLAIN, rgb(70, 55, 90));                 /* a rug */
    quad(V(-0.5f, 0.005f, 1.3f), V(1.3f, 0.005f, 1.3f), V(1.3f, 0.005f, -0.3f),
         V(-0.5f, 0.005f, -0.3f), 1, 1);
    paint(PLAIN, rgb(150, 90, 60));                /* a plant */
    cylinder(V(-0.3f, 0, -1.7f), 0.14f, 0.28f, 10, 0.17f);
    paint(PLAIN, rgb(70, 130, 70));
    for (int i = 0; i < 7; i++) {
        float a = i * 0.9f;
        limb(V(-0.3f, 0.28f, -1.7f), V(-0.3f + 0.25f * cosf(a), 0.62f + 0.1f * hash(i, 4),
             -1.7f + 0.25f * sinf(a)), 0.03f, 0.06f, V(0, 1, 0), 0.3f, 5);
    }
}

/* ---------- home: zellige, a sedari, tea, a lantern ---------- */
static void minaret(v3 b) {                        /* Hassan II, far away */
    float r = 0.2f, h = 2.4f;
    paint(MINARET, V(1, 1, 1));
    for (int k = 0; k < 4; k++) {
        float a0 = PI / 2 * k, a1 = PI / 2 * (k + 1);
        v3 p0 = add(b, V(r * 1.414f * cosf(a0 + PI / 4), 0, r * 1.414f * sinf(a0 + PI / 4)));
        v3 p1 = add(b, V(r * 1.414f * cosf(a1 + PI / 4), 0, r * 1.414f * sinf(a1 + PI / 4)));
        tri(p0, p1, add(p1, V(0, h, 0)), UV(0, 0), UV(1, 0), UV(1, 1));
        tri(p0, add(p1, V(0, h, 0)), add(p0, V(0, h, 0)), UV(0, 0), UV(1, 1), UV(0, 1));
    }
    paint(BULB, rgb(255, 225, 170));
    box(add(b, V(-r - 0.02f, h, -r - 0.02f)), add(b, V(r + 0.02f, h + 0.05f, r + 0.02f)), 1);
    paint(MINARET, V(1, 1, 1));
    box(add(b, V(-0.09f, h + 0.05f, -0.09f)), add(b, V(0.09f, h + 0.25f, 0.09f)), 1);
    paint(LASER, V(1, 1, 1));
    ellipsoid(add(b, V(0, h + 0.27f, 0)), 0.07f, 0.06f, 0.07f, 4);
    v3 top = add(b, V(0, h + 0.3f, 0));            /* the green beam */
    limb(top, add(top, V(-1.6f, 3.5f, -0.2f)), 0.012f, 0.03f, V(0, 0, 1), 1, 4);
    paint(BULB, rgb(255, 210, 140));               /* the prayer hall in front */
    box(add(b, V(0.25f, 0, -0.1f)), add(b, V(1.9f, 0.32f, 0.3f)), 1);
    paint(PLAIN, rgb(40, 140, 100));
    for (int i = 0; i < 4; i++) {
        v3 c = add(b, V(0.45f + i * 0.4f, 0.32f, 0.1f));
        cylinder(c, 0.2f, 0.12f, 4, 0.0f);
    }
}

static void home(void) {
    float o = HX;
    paint(PLASTER, rgb(205, 170, 120));
    quad(V(o - 2, 0, 2), V(o + 2, 0, 2), V(o + 2, 0, -2), V(o - 2, 0, -2), 2, 2);
    paint(PLASTER, rgb(240, 232, 218));
    quad(V(o - 2, 2.8f, -2), V(o + 2, 2.8f, -2), V(o + 2, 2.8f, 2), V(o - 2, 2.8f, 2), 2, 2);
    wall_with_window(-2, 4, 2.8f, -0.2f, 1.1f, 1.0f, 2.3f, o, ZELLIGE, 0.9f);
    for (int s = -1; s <= 1; s += 2) {             /* side walls */
        float x = o + 2 * s;
        paint(ZELLIGE, V(1, 1, 1));
        quad(V(x, 0, -2 * s), V(x, 0, 2 * s), V(x, 0.9f, 2 * s), V(x, 0.9f, -2 * s), 2, .45f);
        paint(PLASTER, rgb(240, 232, 218));
        quad(V(x, 0.9f, -2 * s), V(x, 0.9f, 2 * s), V(x, 2.8f, 2 * s), V(x, 2.8f, -2 * s), 2, 1);
    }
    paint(PLASTER, rgb(240, 232, 218));
    quad(V(o + 2, 0, 2), V(o - 2, 0, 2), V(o - 2, 2.8f, 2), V(o + 2, 2.8f, 2), 2, 1);
    paint(SKY_HOME, V(1, 1, 1));
    quad(V(o - 4.5f, -1.2f, -7), V(o + 5.5f, -1.2f, -7), V(o + 5.5f, 5, -7),
         V(o - 4.5f, 5, -7), 1, 1);
    sky_above(o);
    minaret(V(o - 0.5f, -0.33f, -6.6f));
    paint(PLAIN, rgb(40, 90, 70));                 /* carved window frame */
    box(V(o - 0.25f, 0.95f, -2.1f), V(o + 1.15f, 1.0f, -1.85f), 1);
    box(V(o - 0.25f, 1.0f, -2.04f), V(o - 0.2f, 2.3f, -1.96f), 1);
    box(V(o + 1.1f, 1.0f, -2.04f), V(o + 1.15f, 2.3f, -1.96f), 1);
    for (int i = 0; i < 12; i++) {                 /* the arch */
        float a0 = PI * i / 12, a1 = PI * (i + 1) / 12;
        v3 c = V(o + 0.45f, 2.0f, -1.96f);
        v3 p0 = add(c, V(-0.65f * cosf(a0), 0.3f * sinf(a0), 0));
        v3 p1 = add(c, V(-0.65f * cosf(a1), 0.3f * sinf(a1), 0));
        quad(p0, p1, add(p1, V(0, 0.4f, 0)), add(p0, V(0, 0.4f, 0)), 1, 1);
    }
    paint(PLAIN, rgb(30, 30, 34));                 /* wrought iron grille */
    for (int i = 1; i < 6; i++)
        box(V(o - 0.2f + i * 0.217f - 0.008f, 1.0f, -2.12f),
            V(o - 0.2f + i * 0.217f + 0.008f, 2.15f, -2.1f), 1);
    for (int j = 0; j < 3; j++)
        box(V(o - 0.2f, 1.25f + j * 0.4f, -2.12f), V(o + 1.1f, 1.27f + j * 0.4f, -2.1f), 1);
    paint(RUG, rgb(150, 30, 35));
    quad(V(o - 1.2f, 0.01f, 1.2f), V(o + 1.2f, 0.01f, 1.2f), V(o + 1.2f, 0.01f, -1.0f),
         V(o - 1.2f, 0.01f, -1.0f), 1, 1);
    paint(SHEET, rgb(40, 70, 130));                /* the sedari */
    box(V(o - 2, 0, -1.9f), V(o - 0.3f, 0.35f, -1.2f), 1);
    box(V(o - 2, 0, -1.2f), V(o - 1.3f, 0.35f, 1.5f), 1);
    paint(PLAIN, rgb(200, 150, 60));
    box(V(o - 1.8f, 0.35f, -1.9f), V(o - 1.3f, 0.8f, -1.75f), 1);
    box(V(o - 0.6f, 0.35f, -1.9f), V(o - 0.32f, 0.8f, -1.75f), 1);
    paint(WOOD, rgb(120, 70, 40));                 /* low table, tea */
    cylinder(V(o + 0.2f, 0, -0.2f), 0.5f, 0.38f, 16, 0.5f);
    paint(PLAIN, rgb(200, 170, 80));               /* a brass tray */
    cylinder(V(o + 0.2f, 0.38f, -0.2f), 0.42f, 0.02f, 16, 0.44f);
    paint(PLAIN, rgb(205, 205, 215));              /* the teapot */
    ellipsoid(V(o + 0.2f, 0.5f, -0.25f), 0.12f, 0.1f, 0.12f, 6);
    cylinder(V(o + 0.2f, 0.58f, -0.25f), 0.05f, 0.08f, 8, 0.02f);
    limb(V(o + 0.3f, 0.47f, -0.25f), V(o + 0.42f, 0.6f, -0.25f), 0.02f, 0.01f, V(0, 0, 1), 1, 5);
    paint(PLAIN, rgb(120, 190, 120));              /* tea glasses */
    for (int k = 0; k < 3; k++)
        cylinder(V(o + 0.45f, 0.4f, -0.45f + 0.15f * k), 0.03f, 0.1f, 8, 0.04f);
    paint(PLAIN, rgb(70, 50, 30));                 /* the lantern */
    box(V(o + 1.0f, 2.1f, 0.6f), V(o + 1.02f, 2.8f, 0.62f), 1);
    paint(LANTERN, V(1, 1, 1));
    cylinder(V(o + 1.01f, 1.7f, 0.61f), 0.14f, 0.4f, 8, 0.05f);
    v3 cc[4] = {rgb(200, 60, 60), rgb(230, 170, 60), rgb(40, 110, 90), rgb(160, 60, 120)};
    for (int i = 0; i < 4; i++) {                  /* more cushions */
        paint(PLAIN, cc[i]);
        box(V(o - 1.95f, 0.35f, -1.0f + i * 0.6f), V(o - 1.8f, 0.75f, -0.55f + i * 0.6f), 1);
    }
    paint(PLAIN, rgb(180, 120, 60));               /* a leather pouf */
    cylinder(V(o + 1.1f, 0, 0.9f), 0.3f, 0.32f, 12, 0.28f);
    paint(BULB, rgb(255, 170, 80));                /* a candle */
    cylinder(V(o - 1.6f, 0.35f, -1.58f), 0.03f, 0.12f, 6, 0.03f);
    paint(PLAIN, rgb(220, 200, 150));              /* a mirror frame */
    box(V(o + 1.97f, 1.3f, -0.5f), V(o + 1.99f, 2.1f, 0.3f), 1);
    paint(SCREEN, V(1, 1, 1));
    quad(V(o + 1.965f, 1.38f, -0.42f), V(o + 1.965f, 1.38f, 0.22f),
         V(o + 1.965f, 2.02f, 0.22f), V(o + 1.965f, 2.02f, -0.42f), 1, 1);
    paint(PLAIN, rgb(150, 90, 60));                /* a plant */
    cylinder(V(o + 1.6f, 0, -1.6f), 0.18f, 0.32f, 10, 0.2f);
    paint(PLAIN, rgb(80, 140, 70));
    for (int i = 0; i < 9; i++) {
        float a = i * 0.7f;
        limb(V(o + 1.6f, 0.3f, -1.6f), V(o + 1.6f + 0.32f * cosf(a), 0.8f + 0.2f * hash(i, 5),
             -1.6f + 0.32f * sinf(a)), 0.03f, 0.07f, V(0, 1, 0), 0.3f, 5);
    }
}

/* ---------- the two of them ---------- */
static v3 ORG, FW, RT;
static v3 P(float x, float y, float z) {
    return add(ORG, add(mul(RT, x), add(V(0, y, 0), mul(FW, z))));
}
typedef struct {
    v3 at; float yaw;
    float sit, seat;        /* 0 standing .. 1 seated, seat height */
    float walk, stride;     /* walk phase, how much */
    float hold;             /* 0 arms down .. 1 phone in both hands */
    float tilt;             /* head: + looks up, - looks down */
} Pose;
static v3 HANDS[2];

static void person(Pose q, int she) {
    ORG = q.at; FW = V(sinf(q.yaw), 0, cosf(q.yaw)); RT = V(cosf(q.yaw), 0, -sinf(q.yaw));
    v3 skin = rgb(176, 124, 92), hair = she ? rgb(26, 18, 16) : rgb(34, 24, 20);
    v3 top = she ? rgb(196, 110, 120) : rgb(46, 62, 92);
    v3 legs = she ? rgb(232, 220, 200) : rgb(50, 52, 60);
    v3 shoe = she ? rgb(150, 90, 70) : rgb(235, 235, 235);
    float s = q.sit, hipy = lerp(0.88f, q.seat + 0.06f, s);
    float bob = 0.015f * q.stride * fabsf(cosf(q.walk));
    hipy += bob;
    float lean = 0.06f * s - 0.03f * q.tilt;
    for (int k = -1; k <= 1; k += 2) {              /* legs */
        float sw = q.stride * 0.42f * sinf(q.walk + (k > 0 ? 0 : PI));
        float bend = q.stride * 0.6f * fmaxf(0, sinf(q.walk + (k > 0 ? -1.2f : PI - 1.2f)));
        v3 hip = P(k * 0.09f, hipy, -0.02f * s);
        v3 kneeS = P(k * 0.1f, hipy - 0.43f * cosf(sw), 0.43f * sinf(sw));
        v3 footS = add(kneeS, V(0, -0.43f * cosf(sw - bend), 0));
        footS = add(footS, mul(FW, 0.43f * sinf(sw - bend)));
        v3 kneeD = P(k * 0.11f, q.seat + 0.08f, 0.42f);
        v3 footD = P(k * 0.11f, 0.06f, 0.48f);
        v3 knee = mix(kneeS, kneeD, s), foot = mix(footS, footD, s);
        if (foot.y < 0.06f) foot.y = 0.06f;
        paint(PLAIN, legs);
        limb(hip, knee, 0.075f, 0.055f, RT, 1, 8);
        ball(knee, 0.055f, 4);
        limb(knee, foot, 0.055f, 0.04f, RT, 1, 8);
        paint(PLAIN, shoe);
        ellipsoid(add(foot, add(mul(FW, 0.05f), V(0, -0.02f, 0))), 0.05f, 0.04f, 0.1f, 4);
    }
    v3 pelvis = P(0, hipy, -0.02f * s), chest = P(0, hipy + 0.48f, lean);
    paint(PLAIN, legs);
    ellipsoid(add(pelvis, V(0, 0.02f, 0)), 0.16f, 0.1f, 0.11f, 5);
    paint(PLAIN, top);
    limb(add(pelvis, V(0, 0.03f, 0)), chest, she ? 0.14f : 0.15f, she ? 0.17f : 0.19f, RT, 0.62f, 10);
    ellipsoid(chest, she ? 0.17f : 0.19f, 0.07f, 0.11f, 5);
    if (she) { paint(PLAIN, top); ellipsoid(add(P(0, hipy + 0.32f, lean * 0.6f + 0.05f), V(0, 0, 0)), 0.13f, 0.06f, 0.06f, 4); }
    float sh = hipy + 0.46f;
    for (int k = -1; k <= 1; k += 2) {              /* arms */
        float sw = -q.stride * 0.35f * sinf(q.walk + (k > 0 ? 0 : PI));
        v3 shoulder = P(k * (she ? 0.18f : 0.2f), sh, lean);
        v3 elbowD = P(k * 0.23f, sh - 0.28f * cosf(sw), lean + 0.28f * sinf(sw));
        v3 handD = P(k * 0.23f, sh - 0.55f * cosf(sw * 1.3f), lean + 0.04f + 0.55f * sinf(sw * 1.3f));
        v3 elbowH = P(k * 0.2f, sh - 0.3f, lean + 0.08f);
        v3 handH = P(k * 0.06f, sh - 0.22f, lean + 0.3f);
        v3 elbow = mix(elbowD, elbowH, q.hold), hand = mix(handD, handH, q.hold);
        HANDS[k > 0] = hand;
        paint(PLAIN, top);
        ball(shoulder, 0.065f, 4);
        limb(shoulder, elbow, 0.06f, 0.048f, FW, 1, 7);
        ball(elbow, 0.048f, 4);
        limb(elbow, hand, 0.048f, 0.036f, FW, 1, 7);
        paint(PLAIN, skin);
        ellipsoid(hand, 0.035f, 0.045f, 0.03f, 4);
    }
    paint(PLAIN, skin);
    v3 neck = P(0, sh + 0.02f, lean);
    limb(neck, P(0, sh + 0.12f, lean + 0.01f), 0.045f, 0.045f, RT, 1, 7);
    v3 head = P(0, sh + 0.22f, lean + 0.02f + 0.03f * q.tilt);
    ellipsoid(head, 0.1f, 0.12f, 0.11f, 7);
    ellipsoid(add(head, mul(FW, 0.1f - 0.01f * q.tilt)), 0.02f, 0.025f, 0.02f, 3);  /* nose */
    paint(PLAIN, hair);
    v3 back = mul(FW, -0.025f - 0.02f * q.tilt);
    ellipsoid(add(head, add(V(0, 0.03f, 0), back)), 0.108f, 0.112f, 0.112f, 7);
    if (she) {                                      /* long hair down the back */
        v3 a = add(head, add(mul(FW, -0.06f), V(0, 0.02f, 0)));
        v3 b = P(0, sh - 0.2f, lean - 0.1f);
        limb(a, b, 0.11f, 0.12f, RT, 0.5f, 8);
        ellipsoid(b, 0.12f, 0.04f, 0.06f, 4);
    } else {
        ellipsoid(add(head, add(V(0, 0.09f, 0), mul(FW, 0.02f))), 0.09f, 0.04f, 0.09f, 5);
    }
}

/* the phone: in the hands, or lying where it was left */
static void handset(int home, v3 at, v3 nrm, v3 along) {
    v3 side = unit(cross(nrm, along));
    paint(PLAIN, rgb(20, 20, 24));
    v3 a = add(at, add(mul(side, -0.045f), mul(along, -0.085f)));
    v3 b = add(at, add(mul(side, 0.045f), mul(along, -0.085f)));
    v3 c = add(at, add(mul(side, 0.045f), mul(along, 0.085f)));
    v3 d = add(at, add(mul(side, -0.045f), mul(along, 0.085f)));
    v3 dn = mul(nrm, -0.01f);
    quad(add(a, dn), add(b, dn), add(c, dn), add(d, dn), 1, 1);
    paint(home ? PHONE_HOME : PHONE_PARIS, V(1, 1, 1));
    v3 e = mul(nrm, 0.001f);
    quad(add(mix(a, c, 0.04f), e), add(mix(b, d, 0.04f), e), add(mix(c, a, 0.04f), e),
         add(mix(d, b, 0.04f), e), 1, 1);
}
static void phone_in_hands(int home, float tilt) {
    v3 at = mul(add(HANDS[0], HANDS[1]), 0.5f);
    at = add(at, V(0, 0.03f, 0));
    v3 nrm = unit(add(mul(V(0, 1, 0), 0.75f), mul(FW, -0.65f - tilt)));
    v3 along = unit(cross(RT, nrm));
    if (dot(along, FW) < 0) along = mul(along, -1);
    handset(home, at, nrm, along);
}

/* where he walks, where she walks */
static float path(const v3 *pts, int n, float k, v3 *out, float *yaw) {
    float total = 0, l[8];
    for (int i = 0; i + 1 < n; i++) { l[i] = len(sub(pts[i + 1], pts[i])); total += l[i]; }
    float d = clamp01(k) * total;
    for (int i = 0; i + 1 < n; i++) {
        if (d <= l[i] || i == n - 2) {
            float s = l[i] > 0 ? fminf(d / l[i], 1) : 0;
            *out = mix(pts[i], pts[i + 1], s);
            v3 dir = sub(pts[i + 1], pts[i]);
            *yaw = atan2f(dir.x, dir.z);
            return total;
        }
        d -= l[i];
    }
    return total;
}
static float turn(float a, float b, float k) {      /* shortest way round */
    float d = fmodf(b - a + 3 * PI, 2 * PI) - PI;
    return a + d * k;
}

static void couple(float t) {
    /* the chair slides back when he gets up */
    float back = 0.28f * ease(t, HE_STANDS, HE_STANDS + 0.5f);
    paint(WOOD, rgb(90, 60, 40));
    box(V(0.42f, 0.42f, -0.82f + back), V(0.82f, 0.47f, -0.42f + back), 1);
    box(V(0.42f, 0.47f, -0.42f + back), V(0.82f, 1.0f, -0.38f + back), 1);
    for (int i = 0; i < 4; i++)
        box(V(i % 2 ? 0.77f : 0.43f, 0, (i / 2 ? -0.47f : -0.81f) + back),
            V(i % 2 ? 0.81f : 0.47f, 0.42f, (i / 2 ? -0.43f : -0.77f) + back), 1);

    /* Paris: types, sends, a heart comes back, gets up, goes to the window */
    Pose he = {V(0.62f, 0, -0.62f), PI, 1, 0.47f, 0, 0, 1, -0.6f};
    float up = ease(t, HE_STANDS, HE_STANDS + 0.6f);
    he.sit = 1 - up;
    he.hold = 1 - ease(t, HE_STANDS - 0.3f, HE_STANDS + 0.1f);
    he.tilt = lerp(-0.6f, 0, up);
    if (t > PARIS_HEART && t < HE_STANDS) he.tilt = -0.3f;       /* he smiles at it */
    v3 hp[4] = {V(0.62f, 0, -0.62f), V(0.62f, 0, -0.3f), V(0.06f, 0, -0.55f), V(0.06f, 0, -1.66f)};
    float wk = (t - HE_STANDS - 0.6f) / (HE_ARRIVES - HE_STANDS - 0.6f);
    if (wk > 0) {
        float yaw; float dist = path(hp, 4, wk, &he.at, &yaw);
        he.yaw = turn(PI, yaw, ease(wk, 0, 0.12f));
        if (wk > 0.85f) he.yaw = turn(he.yaw, PI - 0.15f, ease(wk, 0.85f, 1));
        he.stride = (1 - ease(wk, 0.9f, 1.05f)) * ease(wk, 0, 0.1f);
        he.walk = clamp01(wk) * dist / 0.55f * PI;
        he.tilt = lerp(0, 0.9f, ease(t, HE_ARRIVES - 0.2f, HE_ARRIVES + 0.8f));
    }
    person(he, 0);
    if (he.hold > 0.5f) phone_in_hands(0, he.tilt * 0.3f);
    else handset(0, PARIS_PHONE, V(0, 1, 0), V(0, 0, -1));

    /* home: the phone lights up, she picks it up, types, a heart, the window */
    Pose sh_ = {V(HX - 0.95f, 0, -1.58f), 0, 1, 0.35f, 0, 0, 0, 0};
    sh_.hold = ease(t, SHE_PICKS, SHE_PICKS + 0.5f) * (1 - ease(t, SHE_STANDS - 0.4f, SHE_STANDS));
    sh_.tilt = -0.15f - 0.45f * sh_.hold;
    if (t > HER_PHONE && t < SHE_PICKS) sh_.tilt = -0.35f;
    float up2 = ease(t, SHE_STANDS, SHE_STANDS + 0.6f);
    sh_.sit = 1 - up2;
    v3 sp[4] = {V(HX - 0.95f, 0, -1.58f), V(HX - 0.85f, 0, -0.95f), V(HX + 0.5f, 0, -0.95f),
                V(HX + 0.86f, 0, -1.7f)};
    float wk2 = (t - SHE_STANDS - 0.5f) / (SHE_ARRIVES - SHE_STANDS - 0.5f);
    if (wk2 > 0) {
        float yaw; float dist = path(sp, 4, wk2, &sh_.at, &yaw);
        sh_.yaw = turn(0, yaw, ease(wk2, 0, 0.15f));
        if (wk2 > 0.85f) sh_.yaw = turn(sh_.yaw, PI + 0.25f, ease(wk2, 0.85f, 1));
        sh_.stride = (1 - ease(wk2, 0.9f, 1.05f)) * ease(wk2, 0, 0.1f);
        sh_.walk = clamp01(wk2) * dist / 0.5f * PI;
        sh_.tilt = lerp(0, 0.9f, ease(t, SHE_ARRIVES - 0.2f, SHE_ARRIVES + 0.8f));
    }
    person(sh_, 1);
    if (sh_.hold > 0.5f) phone_in_hands(1, -0.2f);
    else handset(1, HOME_PHONE, V(0, 1, 0), V(0, 0, -1));

    /* curtains breathing in the draught */
    paint(CURTAIN, rgb(150, 40, 50));
    for (int c = 0; c < 2; c++) {
        float x0 = c ? 1.08f : -0.62f, w = 0.5f;
        for (int i = 0; i < 10; i++) {
            float u0 = i / 10.0f, u1 = (i + 1) / 10.0f;
            float z0 = -1.9f + 0.04f * sinf(u0 * PI * 6) + 0.015f * sinf(t * 1.4f + u0 * 4 + c);
            float z1 = -1.9f + 0.04f * sinf(u1 * PI * 6) + 0.015f * sinf(t * 1.4f + u1 * 4 + c);
            float sway0 = 0.03f * sinf(t * 0.9f + c) * u0, sway1 = 0.03f * sinf(t * 0.9f + c) * u1;
            quad(V(x0 + w * u0, 0.92f, z0 + sway0), V(x0 + w * u1, 0.92f, z1 + sway1),
                 V(x0 + w * u1, 2.48f, z1), V(x0 + w * u0, 2.48f, z0), 0.1f, 1);
        }
    }
}

/* ---------- lights ---------- */
typedef struct { v3 p; v3 c; float k, fall; int shadow; } Lamp;
static Lamp LP[] = {
    {{1.4f, 1.18f, -1.45f}, {1.6f, 0.95f, 0.5f}, 1.25f, 1.6f, 1},   /* desk lamp */
    {{1.0f, 5.5f, -5.5f}, {0.40f, 0.52f, 0.95f}, 0.55f, 0.02f, 1}, /* the moon */
    {{0.0f, 2.5f, -1.8f}, {1.0f, 0.6f, 0.3f}, 0.22f, 1.2f, 0},     /* fairy lights */
    {{HX + 1.01f, 1.85f, 0.61f}, {1.7f, 0.9f, 0.4f}, 1.0f, 1.6f, 1}, /* lantern */
    {{HX + 1.0f, 5.5f, -5.5f}, {0.40f, 0.52f, 0.95f}, 0.55f, 0.02f, 1},
    {{HX - 1.6f, 0.6f, -1.58f}, {1.0f, 0.6f, 0.3f}, 0.25f, 2.5f, 0}, /* candle */
    {{0, 0, 0}, {0.6f, 0.75f, 1.0f}, 0, 18, 0},                     /* his screen */
    {{0, 0, 0}, {0.6f, 0.75f, 1.0f}, 0, 18, 0},                     /* her screen */
};
#define NLAMP 8

/* ---------- shadows: a cube of depth maps around each lamp ---------- */
#define SM 512
static float shadow_map[4][6][SM * SM];
static int shadow_of[NLAMP];
static const v3 CF[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
static const v3 CR[6] = {{0, 0, -1}, {0, 0, 1}, {1, 0, 0}, {1, 0, 0}, {1, 0, 0}, {-1, 0, 0}};
static const v3 CU[6] = {{0, 1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}, {0, 1, 0}, {0, 1, 0}};

/* clip a triangle (in view space) at z = near; returns the polygon size */
static int clip(const v3 *cs, const int *idx, float near, v3 *q, float *w0, float *w1) {
    int n = 0;
    for (int k = 0; k < 3; k++) {
        int j = (k + 1) % 3;
        float za = cs[k].z - near, zb_ = cs[j].z - near;
        if (za >= 0) { q[n] = cs[k]; w0[n] = idx[k] == 1; w1[n++] = idx[k] == 2; }
        if ((za >= 0) != (zb_ >= 0)) {
            float s = za / (za - zb_);
            q[n] = add(cs[k], mul(sub(cs[j], cs[k]), s));
            w0[n] = lerp(idx[k] == 1, idx[j] == 1, s);
            w1[n++] = lerp(idx[k] == 2, idx[j] == 2, s);
        }
    }
    return n;
}

static void shadow_face(float *map, v3 L, int f) {
    for (int i = 0; i < SM * SM; i++) map[i] = 1e9f;
    float hf = SM / 2.0f;
    for (int i = 0; i < nt; i++) {
        Tri *t = &T[i];
        if (glows(t->tex)) continue;
        v3 cs[3]; int idx[3] = {0, 1, 2};
        int behind = 0, far_ = 0;
        for (int k = 0; k < 3; k++) {
            v3 d = sub(t->p[k], L);
            cs[k] = V(dot(d, CR[f]), dot(d, CU[f]), dot(d, CF[f]));
            behind += cs[k].z < 0.01f;
            far_ += fabsf(d.x) > 8 || fabsf(d.z) > 8;
        }
        if (behind == 3 || far_ == 3) continue;
        v3 q[4]; float w0[4], w1[4];
        int n = clip(cs, idx, 0.01f, q, w0, w1);
        for (int s = 1; s + 1 < n; s++) {
            int id[3] = {0, s, s + 1};
            float sx[3], sy[3], iz[3];
            for (int k = 0; k < 3; k++) {
                iz[k] = 1 / q[id[k]].z;
                sx[k] = hf + q[id[k]].x * hf * iz[k];
                sy[k] = hf - q[id[k]].y * hf * iz[k];
            }
            float area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0]);
            if (fabsf(area) < 1e-7f) continue;
            int bx0 = (int)fmaxf(fminf(fminf(sx[0], sx[1]), sx[2]), 0);
            int bx1 = (int)fminf(fmaxf(fmaxf(sx[0], sx[1]), sx[2]) + 1, SM - 1);
            int by0 = (int)fmaxf(fminf(fminf(sy[0], sy[1]), sy[2]), 0);
            int by1 = (int)fminf(fmaxf(fmaxf(sy[0], sy[1]), sy[2]) + 1, SM - 1);
            for (int y = by0; y <= by1; y++)
                for (int x = bx0; x <= bx1; x++) {
                    float px = x + .5f, py = y + .5f;
                    float b1 = ((px - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (py - sy[0])) / area;
                    float b2 = ((sx[1] - sx[0]) * (py - sy[0]) - (px - sx[0]) * (sy[1] - sy[0])) / area;
                    float b0 = 1 - b1 - b2;
                    if (b0 < 0 || b1 < 0 || b2 < 0) continue;
                    float z = 1 / (b0 * iz[0] + b1 * iz[1] + b2 * iz[2]);
                    float *m = &map[y * SM + x];
                    if (z < *m) *m = z;
                }
        }
    }
}

static float lit(int s, v3 d) {                    /* d = point - lamp */
    float ax = fabsf(d.x), ay = fabsf(d.y), az = fabsf(d.z);
    int f = ax > ay && ax > az ? (d.x > 0 ? 0 : 1) : ay > az ? (d.y > 0 ? 2 : 3) : (d.z > 0 ? 4 : 5);
    float x = dot(d, CR[f]), y = dot(d, CU[f]), z = dot(d, CF[f]);
    float hf = SM / 2.0f;
    float px = hf + x / z * hf - 0.5f, py = hf - y / z * hf - 0.5f;
    float bias = 0.012f + 0.004f * z;
    float sum = 0;
    for (int j = -1; j <= 1; j++)                    /* a soft edge */
        for (int i = -1; i <= 1; i++) {
            int xi = (int)(px + i * 0.9f + 0.5f), yi = (int)(py + j * 0.9f + 0.5f);
            if (xi < 0 || yi < 0 || xi >= SM || yi >= SM) { sum += 1; continue; }
            sum += z - bias < shadow_map[s][f][yi * SM + xi];
        }
    return sum / 9;
}

/* ---------- the rasterizer: depth first, then light every sample once ---------- */
static float zb[RH * RW];
static int idb[RH * RW];
static float kb1[RH * RW], kb2[RH * RW];
static v3 fb[RH * RW];

typedef struct { v3 eye, fwd, right, up; float fov; } Cam;

static Cam look(v3 eye, v3 at, float fov) {
    Cam c;
    c.eye = eye; c.fwd = unit(sub(at, eye));
    c.right = unit(cross(c.fwd, V(0, 1, 0)));
    c.up = cross(c.right, c.fwd); c.fov = fov;
    return c;
}

static void splat(Cam c, int x0, int y0, int w, int h, v3 p, float r, v3 col) {
    float f = w / 2.0f / tanf(c.fov / 2);
    v3 d = sub(p, c.eye);
    float z = dot(d, c.fwd);
    if (z < 0.05f) return;
    float sx = x0 + w / 2.0f + dot(d, c.right) * f / z;
    float sy = y0 + h / 2.0f - dot(d, c.up) * f / z;
    float rad = fmaxf(r * f / z, 1.2f);
    int cx = (int)sx, cy = (int)sy;
    if (cx < x0 || cy < y0 || cx >= x0 + w || cy >= y0 + h) return;
    if (1 / z < zb[cy * RW + cx] * 0.999f) return;  /* behind something */
    int R = (int)(rad * 2) + 1;
    for (int y = cy - R; y <= cy + R; y++)
        for (int x = cx - R; x <= cx + R; x++) {
            if (x < x0 || y < y0 || x >= x0 + w || y >= y0 + h) continue;
            float dd = ((x - sx) * (x - sx) + (y - sy) * (y - sy)) / (rad * rad);
            if (dd > 4) continue;
            float a = expf(-dd * 1.5f);
            fb[y * RW + x] = add(fb[y * RW + x], mul(col, a));
        }
}

static void details(Cam c, int x0, int y0, int w, int h, float t) {
    for (int i = 0; i < 700; i++) {                 /* snow over Paris */
        float fx = hash(i, 1), fz = hash(i, 2), sp = 0.18f + 0.12f * hash(i, 3);
        float y = 4.2f - fmodf(t * sp + hash(i, 4) * 5, 5.2f);
        float x = -2.5f + 6 * fx + 0.08f * sinf(t * 1.3f + i);
        float z = -2.3f - 4.2f * fz;
        splat(c, x0, y0, w, h, V(x, y, z), 0.012f, mul(rgb(200, 210, 240), 0.55f));
    }
    float px = -3 + t * 0.32f;                       /* a plane, far away */
    int blink = fmodf(t, 1.1f) < 0.12f;
    splat(c, x0, y0, w, h, V(px, 3.75f, -6.5f), 0.02f, mul(rgb(255, 60, 60), blink ? 3 : 0.6f));
    splat(c, x0, y0, w, h, V(px + 0.05f, 3.75f, -6.5f), 0.015f,
          mul(V(1, 1, 1), fmodf(t + 0.5f, 1.1f) < 0.08f ? 3 : 0.3f));
    for (int g = 0; g < 4; g++) {                    /* steam from the tea */
        v3 base = g < 3 ? V(HX + 0.45f, 0.5f, -0.45f + 0.15f * g) : V(HX + 0.2f, 0.66f, -0.25f);
        for (int i = 0; i < 14; i++) {
            float life = fmodf(t * 0.35f + i / 14.0f + g * 0.21f, 1);
            v3 p = add(base, V(0.04f * sinf(life * 7 + i + g), life * 0.45f,
                               0.03f * cosf(life * 5 + i)));
            splat(c, x0, y0, w, h, p, 0.012f + 0.03f * life,
                  mul(rgb(230, 225, 220), 0.1f * sinf(life * PI)));
        }
    }
}

static int draw(Cam c, int x0, int y0, int w, int h, float t) {
    float f = w / 2.0f / tanf(c.fov / 2);
    int drawn = 0;
    for (int y = y0; y < y0 + h; y++)
        for (int x = x0; x < x0 + w; x++) { zb[y * RW + x] = 0; idb[y * RW + x] = -1; }
    for (int i = 0; i < nt; i++) {
        Tri *t_ = &T[i];
        v3 cs[3]; int idx[3] = {0, 1, 2};
        int behind = 0;
        for (int k = 0; k < 3; k++) {
            v3 d = sub(t_->p[k], c.eye);
            cs[k] = V(dot(d, c.right), dot(d, c.up), dot(d, c.fwd));
            behind += cs[k].z < 0.03f;
        }
        if (behind == 3) continue;
        v3 q[4]; float w1[4], w2[4];
        int n = clip(cs, idx, 0.03f, q, w1, w2);
        int counted = 0;
        for (int s = 1; s + 1 < n; s++) {
            int id[3] = {0, s, s + 1};
            float sx[3], sy[3], iz[3];
            for (int k = 0; k < 3; k++) {
                iz[k] = 1 / q[id[k]].z;
                sx[k] = x0 + w / 2.0f + q[id[k]].x * f * iz[k];
                sy[k] = y0 + h / 2.0f - q[id[k]].y * f * iz[k];
            }
            float area = (sx[1] - sx[0]) * (sy[2] - sy[0]) -
                         (sx[2] - sx[0]) * (sy[1] - sy[0]);
            if (fabsf(area) < 1e-6f) continue;
            int bx0 = (int)fmaxf(fminf(fminf(sx[0], sx[1]), sx[2]), x0);
            int bx1 = (int)fminf(fmaxf(fmaxf(sx[0], sx[1]), sx[2]) + 1, x0 + w - 1);
            int by0 = (int)fmaxf(fminf(fminf(sy[0], sy[1]), sy[2]), y0);
            int by1 = (int)fminf(fmaxf(fmaxf(sy[0], sy[1]), sy[2]) + 1, y0 + h - 1);
            if (bx0 > bx1 || by0 > by1) continue;
            if (!counted) { drawn++; counted = 1; }
            for (int y = by0; y <= by1; y++)
                for (int x = bx0; x <= bx1; x++) {
                    float px = x + .5f, py = y + .5f;
                    float b1 = ((px - sx[0]) * (sy[2] - sy[0]) -
                                (sx[2] - sx[0]) * (py - sy[0])) / area;
                    float b2 = ((sx[1] - sx[0]) * (py - sy[0]) -
                                (px - sx[0]) * (sy[1] - sy[0])) / area;
                    float b0 = 1 - b1 - b2;
                    if (b0 < 0 || b1 < 0 || b2 < 0) continue;
                    float z = b0 * iz[0] + b1 * iz[1] + b2 * iz[2];
                    int o = y * RW + x;
                    if (z <= zb[o]) continue;
                    zb[o] = z;
                    float k0 = b0 * iz[0] / z, k1 = b1 * iz[1] / z, k2 = b2 * iz[2] / z;
                    idb[o] = i;                     /* back to the original corners */
                    kb1[o] = k0 * w1[id[0]] + k1 * w1[id[1]] + k2 * w1[id[2]];
                    kb2[o] = k0 * w2[id[0]] + k1 * w2[id[1]] + k2 * w2[id[2]];
                }
        }
    }
    for (int y = y0; y < y0 + h; y++)               /* now light it */
        for (int x = x0; x < x0 + w; x++) {
            int o = y * RW + x, i = idb[o];
            if (i < 0) { fb[o] = V(0, 0, 0); continue; }
            Tri *t_ = &T[i];
            float k1 = kb1[o], k2 = kb2[o], k0 = 1 - k1 - k2;
            float u = k0 * t_->t[0].u + k1 * t_->t[1].u + k2 * t_->t[2].u;
            float v = k0 * t_->t[0].v + k1 * t_->t[1].v + k2 * t_->t[2].v;
            int raw = t_->tex == SKY_PARIS || t_->tex == SKY_HOME;
            v3 col = texture(t_->tex, t_->col, raw ? u : u - floorf(u), raw ? v : v - floorf(v));
            if (glows(t_->tex)) { fb[o] = col; continue; }
            v3 p = add(add(mul(t_->p[0], k0), mul(t_->p[1], k1)), mul(t_->p[2], k2));
            v3 nrm = t_->n;
            if (dot(nrm, sub(c.eye, p)) < 0) nrm = mul(nrm, -1);
            v3 light = V(0.03f, 0.032f, 0.05f);
            for (int l = 0; l < NLAMP; l++) {
                if (LP[l].k <= 0) continue;
                v3 d = sub(LP[l].p, p);
                if (fabsf(d.x) > 9) continue;       /* the other city */
                float r2 = dot(d, d), r = sqrtf(r2);
                float ndl = dot(nrm, mul(d, 1 / r));
                float direct = fmaxf(ndl, 0);
                if (direct > 0 && LP[l].shadow) direct *= lit(shadow_of[l], mul(d, -1));
                float e = (0.82f * direct + 0.1f) * LP[l].k / (1 + r2 * LP[l].fall);
                light = add(light, mul(LP[l].c, e));
            }
            fb[o] = V(col.x * light.x, col.y * light.y, col.z * light.z);
        }
    details(c, x0, y0, w, h, t);
    return drawn;
}

/* ---------- one long take ---------- */
typedef struct { float t; v3 eye, at; float fov; } Key;
static const Key PARIS_KEYS[] = {
    {0.0f, {2.1f, 1.75f, 1.9f}, {0.3f, 0.85f, -1.2f}, 1.05f},
    {1.6f, {1.75f, 1.6f, 1.1f}, {0.45f, 0.9f, -1.1f}, 0.98f},
    {3.0f, {1.15f, 1.55f, -0.35f}, {0.62f, 0.9f, -0.94f}, 0.75f},
    {4.7f, {1.0f, 1.5f, -0.66f}, {0.62f, 0.88f, -0.95f}, 0.55f},
    {5.4f, {1.15f, 1.45f, 0.0f}, {0.55f, 1.0f, -1.0f}, 0.8f},
    {6.4f, {1.15f, 1.6f, 0.7f}, {0.2f, 1.2f, -1.6f}, 0.95f},
    {7.4f, {0.55f, 1.65f, -0.5f}, {0.4f, 1.8f, -3.0f}, 0.95f},
    {8.1f, {0.55f, 1.95f, -1.9f}, {1.7f, 3.39f, -7.0f}, 0.9f},
    {8.6f, {1.55f, 3.2f, -6.35f}, {1.7f, 3.39f, -7.0f}, 0.9f},
};
static const Key HOME_KEYS[] = {
    {8.6f, {HX + 1.55f, 3.2f, -6.35f}, {HX + 1.7f, 3.39f, -7.0f}, 0.9f},
    {9.3f, {HX + 0.9f, 2.2f, -2.6f}, {HX + 1.6f, 3.2f, -7.0f}, 0.9f},
    {10.1f, {HX + 0.6f, 1.6f, 0.2f}, {HX + 0.6f, 1.6f, -4.0f}, 1.0f},
    {10.9f, {HX + 0.55f, 1.45f, 0.4f}, {HX - 0.8f, 0.75f, -1.4f}, 1.0f},
    {11.8f, {HX - 0.25f, 1.3f, -0.85f}, {HX - 0.92f, 0.8f, -1.35f}, 0.85f},
    {12.9f, {HX - 0.66f, 1.24f, -1.74f}, {HX - 0.95f, 0.72f, -1.24f}, 0.72f},
    {13.6f, {HX - 0.3f, 1.35f, -0.9f}, {HX - 0.8f, 0.9f, -1.5f}, 0.9f},
    {14.4f, {HX + 0.95f, 1.5f, 0.6f}, {HX + 0.2f, 1.0f, -1.4f}, 0.95f},
    {SPLIT, {HX + 0.55f, 1.6f, -0.2f}, {HX + 0.9f, 1.8f, -3.0f}, 0.95f},
};

static v3 cr(v3 a, v3 b, v3 c, v3 d, float s) {    /* Catmull-Rom */
    float s2 = s * s, s3 = s2 * s;
    return mul(add(add(mul(b, 2), mul(sub(c, a), s)),
                   add(mul(add(sub(mul(a, 2), mul(b, 5)), sub(mul(c, 4), d)), s2),
                       mul(add(sub(mul(b, 3), a), sub(d, mul(c, 3))), s3))), 0.5f);
}
static Cam take(const Key *k, int n, float t) {
    int i = 0;
    while (i < n - 2 && t > k[i + 1].t) i++;
    float s = clamp01((t - k[i].t) / (k[i + 1].t - k[i].t));
    s = s * s * (3 - 2 * s) * 0.35f + s * 0.65f;   /* soft but never stopping */
    int a = i > 0 ? i - 1 : 0, d = i + 2 < n ? i + 2 : n - 1;
    v3 eye = cr(k[a].eye, k[i].eye, k[i + 1].eye, k[d].eye, s);
    v3 at = cr(k[a].at, k[i].at, k[i + 1].at, k[d].at, s);
    v3 hand = V(0.008f * sinf(t * 1.7f), 0.006f * sinf(t * 2.3f), 0);   /* a hand-held breath */
    return look(add(eye, hand), at, lerp(k[i].fov, k[i + 1].fov, s));
}

static int BASE;
static int render(float t) {
    now = t;
    nt = BASE; couple(t);
    for (int i = 0; i < nt; i++)
        T[i].n = unit(cross(sub(T[i].p[1], T[i].p[0]), sub(T[i].p[2], T[i].p[0])));
    /* lamps that change: the lantern and candle flicker, the screens glow */
    float fl = 1 + 0.08f * sinf(t * 13) + 0.05f * sinf(t * 31 + 1);
    LP[3].k = 1.0f * fl; LP[5].k = 0.25f * (1 + 0.15f * sinf(t * 17));
    float his = ease(t, 0.4f, 0.6f) * (1 - ease(t, HE_STANDS, HE_STANDS + 0.2f));
    float hers = ease(t, HER_PHONE, HER_PHONE + 0.2f) * (1 - ease(t, SHE_STANDS - 0.2f, SHE_STANDS));
    LP[6].p = add(V(0.62f, 0.98f, -0.95f), V(0, 0.08f, 0)); LP[6].k = 0.12f * his;
    LP[7].p = V(HX - 0.95f, 0.85f, -1.25f); LP[7].k = 0.12f * hers;
    if (t < SHE_PICKS) LP[7].p = add(HOME_PHONE, V(0, 0.1f, 0));
    int s = 0;
    for (int l = 0; l < NLAMP; l++)
        if (LP[l].shadow) {
            shadow_of[l] = s;
            for (int f = 0; f < 6; f++) shadow_face(shadow_map[s][f], LP[l].p, f);
            s++;
        }
    int drawn;
    if (t < THROUGH_MOON) drawn = draw(take(PARIS_KEYS, 9, t), 0, 0, RW, RH, t);
    else if (t < SPLIT) drawn = draw(take(HOME_KEYS, 9, t), 0, 0, RW, RH, t);
    else {                                          /* the same moon, twice */
        float k = clamp01((t - SPLIT) / 4.4f);
        float push = k * 0.35f;
        Cam a = look(V(0.45f, 1.45f, 0.15f - push), V(0.6f, 2.3f, -7), 0.92f);
        Cam b = look(V(HX + 0.55f, 1.45f, 0.15f - push), V(HX + 0.4f, 2.3f, -7), 0.92f);
        drawn = draw(a, 0, 0, RW, RH / 2, t) + draw(b, 0, RH / 2, RW, RH / 2, t);
    }
    float flash = ease(t, THROUGH_MOON - 0.5f, THROUGH_MOON) *
                  (1 - ease(t, THROUGH_MOON, THROUGH_MOON + 0.6f));
    if (flash > 0)
        for (int i = 0; i < RW * RH; i++) fb[i] = mix(fb[i], V(3, 3, 2.8f), flash);
    (void)drawn;
    return nt;
}

int main(void) {
    static uint8_t out[OW * OH * 3];
    static uint8_t lut[4096];
    for (int i = 0; i < 4096; i++) {                /* tone map, once */
        float e = i / 4095.0f * 6;
        lut[i] = (uint8_t)(255 * powf(clamp01(1 - expf(-e * 1.15f)), 1 / 2.0f));
    }
    float t;
    paris(); home(); BASE = nt;
    while (scanf("%f", &t) == 1) {
        int n = render(t);
        for (int y = 0; y < OH; y++)                /* average 2x2 samples */
            for (int x = 0; x < OW; x++) {
                int e[3] = {0, 0, 0};                 /* tone map each, then average */
                for (int j = 0; j < SS; j++)
                    for (int i = 0; i < SS; i++) {
                        v3 c = fb[(y * SS + j) * RW + x * SS + i];
                        e[0] += lut[(int)(fminf(c.x, 6) / 6 * 4095)];
                        e[1] += lut[(int)(fminf(c.y, 6) / 6 * 4095)];
                        e[2] += lut[(int)(fminf(c.z, 6) / 6 * 4095)];
                    }
                for (int k = 0; k < 3; k++)
                    out[3 * (y * OW + x) + k] = (uint8_t)(e[k] / (SS * SS));
            }
        fwrite(out, 1, sizeof out, stdout);
        fwrite(&n, sizeof n, 1, stdout);
        fflush(stdout);
    }
    return 0;
}
