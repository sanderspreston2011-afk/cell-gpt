#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "ui.hpp"

struct Organelle { std::string name; Vector3 target; float distance; };
struct Vert { Vector3 p; Color c; };
struct Part { int id; unsigned char alpha; std::vector<Vert> v; };

static std::vector<Organelle> organelles;
static std::vector<Part> parts;

static int reg(const char* name, Vector3 target, float distance) {
    organelles.push_back({name, target, distance});
    return (int)organelles.size() - 1;
}

static float rnd(float a, float b) { return a + (b - a) * GetRandomValue(0, 10000) / 10000.0f; }

static Vert lit(Vector3 p, Vector3 n, Color c) {
    float d = fabsf(Vector3DotProduct(Vector3Normalize(n), Vector3Normalize({0.4f, 0.6f, 0.8f})));
    float k = 0.4f + 0.6f * d;
    return {p, {(unsigned char)(c.r * k), (unsigned char)(c.g * k), (unsigned char)(c.b * k), 255}};
}

static void quad(Part& part, Vert a, Vert b, Vert c, Vert d) {
    for (Vert v : {a, b, c, a, c, d}) part.v.push_back(v);
}

static void shell(int id, Vector3 o, Vector3 r, Color c, int alpha = 255, float start = 0, float len = 2 * PI, int seg = 20) {
    Part part{id, (unsigned char)alpha, {}};
    auto at = [&](int i, int j) {
        float phi = start + len * i / seg, th = PI * j / seg;
        Vector3 n{-cosf(phi) * sinf(th), cosf(th), sinf(phi) * sinf(th)};
        return lit(Vector3Add(o, Vector3Multiply(n, r)), n, c);
    };
    for (int i = 0; i < seg; i++)
        for (int j = 0; j < seg; j++) quad(part, at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1));
    parts.push_back(part);
}

static void ball(int id, Vector3 o, float r, Color c, int alpha = 255) {
    shell(id, o, {r, r, r}, c, alpha, 0, 2 * PI, r < 0.2f ? 6 : 14);
}

static void tube(int id, const std::vector<Vector3>& pts, float r, Color c, int alpha = 255) {
    Part part{id, (unsigned char)alpha, {}};
    std::vector<Vector3> path;
    int last = (int)pts.size() - 1;
    for (int i = 0; i < last; i++)
        for (int s = 0; s < 6; s++) {
            float t = s / 6.0f, t2 = t * t, t3 = t2 * t;
            Vector3 a = pts[std::max(i - 1, 0)], b = pts[i], d = pts[i + 1], e = pts[std::min(i + 2, last)];
            auto f = [&](float p0, float p1, float p2, float p3) {
                return 0.5f * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t2 + (3 * p1 - p0 - 3 * p2 + p3) * t3);
            };
            path.push_back({f(a.x, b.x, d.x, e.x), f(a.y, b.y, d.y, e.y), f(a.z, b.z, d.z, e.z)});
        }
    path.push_back(pts[last]);
    int n = (int)path.size();
    auto at = [&](int i, int j) {
        Vector3 dir = Vector3Normalize(Vector3Subtract(path[std::min(i + 1, n - 1)], path[std::max(i - 1, 0)]));
        Vector3 u = Vector3Normalize(Vector3Perpendicular(dir)), w = Vector3CrossProduct(dir, u);
        float a = 2 * PI * j / 8;
        Vector3 nr = Vector3Add(Vector3Scale(u, cosf(a)), Vector3Scale(w, sinf(a)));
        return lit(Vector3Add(path[i], Vector3Scale(nr, r)), nr, c);
    };
    for (int i = 0; i + 1 < n; i++)
        for (int j = 0; j < 8; j++) quad(part, at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1));
    parts.push_back(part);
}

static void build() {
    int id = reg("Cell membrane", {-7, 3, 0}, 10);
    shell(id, {0, 0, 0}, {10, 10, 10}, {232, 160, 160, 255}, 90, PI, PI, 40);
    std::vector<Vector3> ring;
    for (int i = 0; i <= 40; i++) ring.push_back({10 * cosf(2 * PI * i / 40), 10 * sinf(2 * PI * i / 40), 0});
    tube(id, ring, 0.22f, {240, 180, 180, 255});

    id = reg("Cytoplasm", {0, -6, 0}, 14);
    shell(id, {0, 0, 0}, {9.7f, 9.7f, 9.7f}, {59, 126, 161, 255}, 45, PI, PI, 32);

    Vector3 n{-1.5f, 0.8f, -1.5f};
    id = reg("Nucleus", n, 11);
    shell(id, n, {3, 3, 3}, {122, 79, 192, 255}, 255, PI * 0.75f, PI * 1.5f, 32);
    for (int k = 0; k < 9; k++) {
        std::vector<Vector3> p;
        for (int i = 0; i < 7; i++) p.push_back(Vector3Add(n, {rnd(-1.8f, 1.8f), rnd(-1.8f, 1.8f), rnd(-1.6f, 0.2f)}));
        tube(id, p, 0.06f, {185, 156, 255, 255});
    }
    for (int i = 0; i < 70; i++) {
        float y = 1 - 2 * (i + 0.5f) / 70, r = sqrtf(1 - y * y), a = i * 2.39996f;
        Vector3 d{cosf(a) * r, y, sinf(a) * r};
        if (d.z > 0.45f) continue;
        ball(id, Vector3Add(n, Vector3Scale(d, 3.02f)), 0.14f, {216, 200, 255, 255});
    }
    id = reg("Nucleolus", n, 6);
    ball(id, n, 1, {224, 96, 208, 255});
    for (int i = 0; i < 40; i++)
        ball(id, Vector3Add(n, {rnd(-0.7f, 0.7f), rnd(-0.7f, 0.7f), rnd(0.6f, 1.0f)}), 0.11f, {255, 160, 240, 255});

    id = reg("Rough endoplasmic reticulum", {-1.5f, 0.8f, -1}, 12);
    for (int k = 0; k < 3; k++) {
        std::vector<Vector3> p;
        for (int i = 0; i <= 14; i++) {
            float a = 0.5f + i / 14.0f * 3.6f, r = 3.6f + k * 0.6f + sinf(i * 2.0f) * 0.2f;
            p.push_back({n.x + cosf(a) * r, n.y + sinf(a) * r, n.z + sinf(i * 1.5f) * 0.3f});
        }
        tube(id, p, 0.17f, {79, 127, 224, 255});
        for (Vector3 q : p) ball(id, Vector3Add(q, {0, 0, 0.22f}), 0.1f, {255, 230, 128, 255});
    }

    id = reg("Smooth endoplasmic reticulum", {-5.5f, -2.5f, 0}, 8);
    for (int k = 0; k < 4; k++) {
        std::vector<Vector3> p;
        for (int i = 0; i < 6; i++) p.push_back({-7.2f + i * 0.7f, -1.3f - k * 0.7f + sinf(i * 2.0f + k) * 0.45f, cosf((float)(i + k)) * 0.5f});
        tube(id, p, 0.2f, {64, 192, 192, 255});
    }

    id = reg("Ribosomes", {1, -4.5f, 0}, 7);
    for (int i = 0; i < 70; i++) {
        Vector3 c = i < 40 ? Vector3{1, -4.5f, 0} : Vector3{rnd(-5, 5), rnd(-6, 6), rnd(-3, 0)};
        c = Vector3Add(c, {rnd(-1.2f, 1.2f), rnd(-1, 1), rnd(-0.6f, 0.6f)});
        ball(id, c, 0.11f, {255, 230, 128, 255});
        ball(id, Vector3Add(c, {0.07f, 0.11f, 0}), 0.075f, {255, 176, 80, 255});
    }

    id = reg("Golgi apparatus", {4.3f, 0.5f, 0}, 8);
    for (int k = 0; k < 5; k++) {
        std::vector<Vector3> p;
        for (int i = 0; i <= 8; i++) {
            float a = -1 + i * 0.25f, r = 1.3f + k * 0.45f;
            p.push_back({2.8f + cosf(a) * r, 0.5f + sinf(a) * r, 0});
        }
        tube(id, p, 0.17f, {240, 160, 48, 255});
    }

    for (int i = 0; i < 24; i++) {
        float a = rnd(-1, 1), r = rnd(1.2f, 3.5f);
        ball(id, {2.8f + cosf(a) * r, 0.5f + sinf(a) * r, rnd(0.2f, 0.6f)}, rnd(0.08f, 0.18f), {255, 208, 128, 255});
    }

    id = reg("Mitochondria", {3.5f, 4.5f, 0}, 7);
    float m[4][4] = {{3.5f, 4.5f, 0, 0.4f}, {-5.5f, 4, -1, -0.7f}, {4.5f, -4, -1, 0.9f}, {-2, -6, 0, -0.2f}};
    for (auto& q : m) {
        size_t first = parts.size();
        shell(id, {0, 0, 0}, {1.7f, 0.85f, 0.85f}, {217, 72, 59, 255}, 255, PI, PI);
        std::vector<Vector3> p;
        for (int i = 0; i <= 16; i++) p.push_back({-1.3f + i * 0.163f, (i > 0 && i < 16) ? (i % 2 ? 0.45f : -0.45f) : 0, 0});
        tube(id, p, 0.09f, {255, 176, 128, 255});
        Matrix t = MatrixMultiply(MatrixRotateZ(q[3]), MatrixTranslate(q[0], q[1], q[2]));
        for (size_t i = first; i < parts.size(); i++)
            for (Vert& v : parts[i].v) v.p = Vector3Transform(v.p, t);
    }

    auto cluster = [](const char* name, Color c, float r, std::vector<Vector3> list) {
        int id = reg(name, list[0], 5);
        for (Vector3 o : list) {
            ball(id, o, r, c, 130);
            for (int i = 0; i < 10; i++)
                ball(id, Vector3Add(o, {rnd(-r, r) * 0.5f, rnd(-r, r) * 0.5f, rnd(-r, r) * 0.5f}), r * 0.12f, RAYWHITE);
        }
    };
    cluster("Lysosomes", {128, 200, 80, 255}, 0.55f, {{2.5f, -2.3f, 0.3f}, {6.5f, 3, -1}, {-3.5f, 6, -1}});
    cluster("Peroxisomes", {200, 176, 64, 255}, 0.4f, {{-3.3f, -4, 0.3f}, {1, 7, -1}, {7, -2, -1}});
    cluster("Vesicles", {255, 200, 112, 255}, 0.27f, {{6.4f, 1.2f, 0}, {6.9f, 0.2f, 0.3f}, {6.2f, 2.2f, 0.2f}, {7.9f, 0.9f, 0}});
    cluster("Vacuole", {144, 216, 240, 255}, 0.9f, {{-7, 0.8f, -1}, {5.5f, -6, -2}});

    Vector3 c{2, 2.8f, 0.5f};
    id = reg("Centrosome and centrioles", c, 4.5f);
    for (int j = 0; j < 2; j++)
        for (int i = 0; i < 9; i++) {
            float a = i / 9.0f * 2 * PI, u = cosf(a) * 0.28f, w = sinf(a) * 0.28f;
            Vector3 o = Vector3Add(c, {j * 0.8f, j * -0.2f, 0});
            Vector3 from = j ? Vector3{u, w, -0.4f} : Vector3{u, -0.4f, w};
            Vector3 to = j ? Vector3{u, w, 0.4f} : Vector3{u, 0.4f, w};
            tube(id, {Vector3Add(o, from), Vector3Add(o, to)}, 0.07f, RAYWHITE);
        }

    id = reg("Cytoskeleton", {0, 0, 0}, 18);
    for (int i = 0; i < 22; i++) {
        float a = i / 22.0f * 2 * PI;
        Vector3 end{cosf(a) * 9.3f, sinf(a) * 9.3f, rnd(-2, 0)};
        Vector3 mid = Vector3Add(Vector3Lerp(c, end, 0.5f), {rnd(-1, 1), rnd(-1, 1), -2});
        tube(id, {c, mid, end}, 0.035f, {136, 153, 170, 255}, 150);
    }
}

static void draw(int active) {
    for (int pass = 0; pass < 2; pass++) {
        rlDrawRenderBatchActive();
        if (pass) rlDisableDepthMask();
        rlBegin(RL_TRIANGLES);
        for (const Part& part : parts) {
            bool on = active < 0 || part.id == active;
            int alpha = on ? part.alpha : std::min<int>(part.alpha, part.id < 2 ? 12 : 22);
            if ((alpha < 255) != (pass == 1)) continue;
            for (size_t i = 0; i < part.v.size(); i++) {
                if (i % 3 == 0) rlCheckRenderBatchLimit(3);
                const Vert& v = part.v[i];
                rlColor4ub(v.c.r, v.c.g, v.c.b, (unsigned char)alpha);
                rlVertex3f(v.p.x, v.p.y, v.p.z);
            }
        }
        rlEnd();
        rlDrawRenderBatchActive();
        rlEnableDepthMask();
    }
}

int main() {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
    InitWindow(1280, 800, "Cell GPT");
    SetRandomSeed(7);
    ui::load();
    build();
    for (const Organelle& o : organelles) chat::names.push_back(o.name);
    chat::init(GetApplicationDirectory());
    int active = -1;
    float yaw = 0, pitch = 0, dist = 28, goalDist = 28;
    Vector3 target{0, 0, 0}, goal{0, 0, 0};
    Camera3D cam{{0, 0, 28}, {0, 0, 0}, {0, 1, 0}, 45, CAMERA_PERSPECTIVE};

    auto focus = [&](int id) {
        active = id;
        goal = id < 0 ? Vector3{0, 0, 0} : organelles[id].target;
        goalDist = id < 0 ? 28 : organelles[id].distance;
        yaw = pitch = 0;
    };

    while (!WindowShouldClose()) {
        int wanted = chat::view.exchange(-2);
        if (wanted > -2) focus(wanted);
        Vector2 mouse = GetMousePosition();
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !ui::blocked(mouse)) {
            Vector2 d = GetMouseDelta();
            yaw -= d.x * 0.006f;
            pitch = Clamp(pitch + d.y * 0.006f, -1.4f, 1.4f);
        }
        if (!ui::blocked(mouse)) goalDist = Clamp(goalDist - GetMouseWheelMove() * 1.5f, 3, 60);
        float k = 1 - expf(-4 * GetFrameTime());
        target = Vector3Lerp(target, goal, k);
        dist = Lerp(dist, goalDist, k);
        cam.target = target;
        cam.position = Vector3Add(target, {dist * cosf(pitch) * sinf(yaw), dist * sinf(pitch), dist * cosf(pitch) * cosf(yaw)});

        BeginDrawing();
        ClearBackground(BLACK);
        BeginMode3D(cam);
        rlDisableBackfaceCulling();
        draw(active);
        EndMode3D();

        Vector2 anchor = GetWorldToScreen(active < 0 ? Vector3{0, 0, 0} : organelles[active].target, cam);
        ui::draw(anchor, active < 0 ? std::string("Animal cell") : organelles[active].name);
        EndDrawing();
    }
    chat::shutdown();
    CloseWindow();
}
