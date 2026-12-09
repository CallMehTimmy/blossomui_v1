#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace figure {

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline Vec3 normalize(Vec3 a) {
    const float length = std::sqrt(dot(a, a));
    return length > 1e-8f ? a * (1.0f / length) : Vec3{0.0f, 1.0f, 0.0f};
}

enum class Paint { Textured, Flat, Gradient, Shaded };

struct View {
    float yaw = 0.0f;
    float roll = 0.0f;
    float zoom = 1.0f;
    Paint paint = Paint::Flat;
    float red = 1.0f;
    float green = 1.0f;
    float blue = 1.0f;
    float opacity = 1.0f;
    float wall = 0.0f;
    float wallOpacity = 0.0f;

    bool operator==(const View&) const = default;
};

struct Bounds {
    float x0 = 0.0f;
    float y0 = 0.0f;
    float x1 = 0.0f;
    float y1 = 0.0f;
    bool valid = false;
};

class Model {
public:
    static constexpr float profileYaw = -1.5707963f;
    static constexpr float defaultYaw = -2.4521876f;

    Model() { build(); }

    Bounds render(const View& view, int width, int height, std::vector<uint32_t>& out) {
        constexpr int ss = 3;
        out.assign(std::size_t(std::max(width, 0) * std::max(height, 0)), 0u);
        Bounds bounds;
        if (width <= 0 || height <= 0)
            return bounds;
        const int sw = width * ss;
        const int sh = height * ss;
        depth_.resize(std::size_t(sw * sh));
        colour_.resize(std::size_t(sw * sh));

        const float cy = std::cos(view.yaw), sy = std::sin(view.yaw);
        const float cr = std::cos(view.roll), sr = std::sin(view.roll);
        const float distance = 3.2f;
        const float focal = float(height) * 0.721f * std::max(view.zoom, 0.05f) * distance;
        const float centreX = float(width) * 0.4965f;
        const float centreY = float(height) * 0.5238f;
        const Vec3 light = normalize({-0.45f, 0.6f, 0.65f});

        projected_.resize(vertices_.size());
        float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
        for (std::size_t i = 0; i < vertices_.size(); ++i) {
            const Vertex& v = vertices_[i];
            const Vec3 p = v.p - pivot_;
            const float x1 = p.x * cy + p.z * sy;
            const float z1 = -p.x * sy + p.z * cy;
            const float x2 = x1 * cr - p.y * sr;
            const float y2 = x1 * sr + p.y * cr;
            const float nx1 = v.n.x * cy + v.n.z * sy;
            const float nz1 = -v.n.x * sy + v.n.z * cy;
            const Vec3 n{nx1 * cr - v.n.y * sr, nx1 * sr + v.n.y * cr, nz1};
            const float depth = distance - z1;
            Projected& q = projected_[i];
            q.x = centreX + x2 * focal / depth;
            q.y = centreY - y2 * focal / depth;
            q.z = depth;
            q.facing = v.solid ? n.z * (distance - z1) - n.x * x2 - n.y * y2 : 1.0f;
            minX = std::min(minX, q.x);
            maxX = std::max(maxX, q.x);
            minY = std::min(minY, q.y);
            maxY = std::max(maxY, q.y);
            const float lit = std::max(dot(n, light), 0.0f);
            const float rim = std::pow(std::max(1.0f - std::fabs(n.z), 0.0f), 3.0f);
            if (view.paint == Paint::Textured) {
                const float* base = palette[v.material];
                const float k = 0.66f + 0.34f * lit;
                q.r = std::min(base[0] * k + rim * 0.06f, 1.0f);
                q.g = std::min(base[1] * k + rim * 0.06f, 1.0f);
                q.b = std::min(base[2] * k + rim * 0.06f, 1.0f);
            } else if (view.paint == Paint::Shaded) {
                const float k = 0.42f + 0.58f * lit;
                q.r = std::min(view.red * k + rim * 0.15f, 1.0f);
                q.g = std::min(view.green * k + rim * 0.15f, 1.0f);
                q.b = std::min(view.blue * k + rim * 0.15f, 1.0f);
            } else {
                q.r = view.red;
                q.g = view.green;
                q.b = view.blue;
            }
        }
        bounds = {minX, minY, maxX, maxY, true};
        const int sx0 = std::clamp(int(std::floor(minX * ss)) - 1, 0, sw - 1);
        const int sx1 = std::clamp(int(std::ceil(maxX * ss)) + 1, 0, sw - 1);
        const int sy0 = std::clamp(int(std::floor(minY * ss)) - 1, 0, sh - 1);
        const int sy1 = std::clamp(int(std::ceil(maxY * ss)) + 1, 0, sh - 1);
        for (int y = sy0; y <= sy1; ++y)
            std::fill(depth_.begin() + std::ptrdiff_t(y * sw + sx0), depth_.begin() + std::ptrdiff_t(y * sw + sx1 + 1), std::numeric_limits<float>::infinity());

        const bool gradient = view.paint == Paint::Gradient;
        const float gradientTop = minY * ss;
        const float gradientSpan = std::max((maxY - minY) * ss, 1.0f);
        for (std::size_t t = 0; t + 2 < indices_.size(); t += 3) {
            const Projected& a = projected_[indices_[t]];
            const Projected& b = projected_[indices_[t + 1]];
            const Projected& c = projected_[indices_[t + 2]];
            if (a.facing < -0.03f && b.facing < -0.03f && c.facing < -0.03f)
                continue;
            const float ax = a.x * ss, ay = a.y * ss, bx = b.x * ss, by = b.y * ss, cx = c.x * ss, cyy = c.y * ss;
            const float area = (bx - ax) * (cyy - ay) - (cx - ax) * (by - ay);
            if (std::fabs(area) < 1e-6f)
                continue;
            const float inv = 1.0f / area;
            const int x0 = std::max(int(std::floor(std::min({ax, bx, cx}))), sx0);
            const int x1 = std::min(int(std::ceil(std::max({ax, bx, cx}))), sx1);
            const int y0 = std::max(int(std::floor(std::min({ay, by, cyy}))), sy0);
            const int y1 = std::min(int(std::ceil(std::max({ay, by, cyy}))), sy1);
            if (x0 > x1 || y0 > y1)
                continue;
            const float e0dx = -(cyy - by) * inv, e0dy = (cx - bx) * inv;
            const float e1dx = -(ay - cyy) * inv, e1dy = (ax - cx) * inv;
            const float px = float(x0) + 0.5f, py = float(y0) + 0.5f;
            float row0 = ((cx - bx) * (py - by) - (cyy - by) * (px - bx)) * inv;
            float row1 = ((ax - cx) * (py - cyy) - (ay - cyy) * (px - cx)) * inv;
            for (int y = y0; y <= y1; ++y) {
                float w0 = row0, w1 = row1;
                float* depthRow = depth_.data() + std::size_t(y) * std::size_t(sw);
                uint32_t* colourRow = colour_.data() + std::size_t(y) * std::size_t(sw);
                for (int x = x0; x <= x1; ++x) {
                    const float w2 = 1.0f - w0 - w1;
                    if (w0 >= 0.0f && w1 >= 0.0f && w2 >= 0.0f) {
                        const float z = w0 * a.z + w1 * b.z + w2 * c.z;
                        if (z < depthRow[x]) {
                            depthRow[x] = z;
                            float r = w0 * a.r + w1 * b.r + w2 * c.r;
                            float g = w0 * a.g + w1 * b.g + w2 * c.g;
                            float bl = w0 * a.b + w1 * b.b + w2 * c.b;
                            if (gradient) {
                                const float u = std::clamp((float(y) + 0.5f - gradientTop) / gradientSpan, 0.0f, 1.0f);
                                const float k = 0.94f - 0.75f * u * u * (3.0f - 2.0f * u);
                                r *= k;
                                g *= k;
                                bl *= k;
                            }
                            colourRow[x] = uint32_t(r * 255.0f + 0.5f) | (uint32_t(g * 255.0f + 0.5f) << 8) | (uint32_t(bl * 255.0f + 0.5f) << 16);
                        }
                    }
                    w0 += e0dx;
                    w1 += e1dx;
                }
                row0 += e0dy;
                row1 += e1dy;
            }
        }

        const float wallY = view.wall > 0.0f ? (maxY - (maxY - minY) * view.wall) * ss : float(sh + 1);
        const float visible = std::clamp(view.opacity, 0.0f, 1.0f);
        const float hidden = view.paint == Paint::Textured ? 0.0f : std::clamp(view.wallOpacity, 0.0f, 1.0f);
        const float total = float(ss * ss);
        for (int y = sy0 / ss; y <= std::min(sy1 / ss, height - 1); ++y)
            for (int x = sx0 / ss; x <= std::min(sx1 / ss, width - 1); ++x) {
                float weight = 0.0f, r = 0.0f, g = 0.0f, b = 0.0f;
                for (int j = 0; j < ss; ++j) {
                    const int sy2 = y * ss + j;
                    if (sy2 < sy0 || sy2 > sy1)
                        continue;
                    const float k = float(sy2) + 0.5f >= wallY ? hidden * visible : visible;
                    if (k <= 0.0f)
                        continue;
                    const std::size_t rowStart = std::size_t(sy2) * std::size_t(sw) + std::size_t(x * ss);
                    for (int i = 0; i < ss; ++i) {
                        const int sx2 = x * ss + i;
                        if (sx2 < sx0 || sx2 > sx1 || depth_[rowStart + std::size_t(i)] == std::numeric_limits<float>::infinity())
                            continue;
                        const uint32_t c = colour_[rowStart + std::size_t(i)];
                        weight += k;
                        r += k * float(c & 255u);
                        g += k * float((c >> 8) & 255u);
                        b += k * float((c >> 16) & 255u);
                    }
                }
                if (weight <= 0.0f)
                    continue;
                const float alpha = std::min(weight / total, 1.0f);
                out[std::size_t(y) * std::size_t(width) + std::size_t(x)] = uint32_t(r / weight + 0.5f) | (uint32_t(g / weight + 0.5f) << 8) | (uint32_t(b / weight + 0.5f) << 16) | (uint32_t(alpha * 255.0f + 0.5f) << 24);
            }
        return bounds;
    }

    std::size_t triangles() const { return indices_.size() / 3; }

private:
    enum Material : uint8_t { Skin, Top, Shorts, Hair, Boot, Eye, Sole };

    static constexpr float palette[7][3] = {
        {0.969f, 0.851f, 0.765f},
        {0.149f, 0.141f, 0.157f},
        {0.494f, 0.455f, 0.404f},
        {0.133f, 0.122f, 0.141f},
        {0.118f, 0.110f, 0.118f},
        {0.290f, 0.180f, 0.200f},
        {0.420f, 0.400f, 0.400f},
    };

    struct Vertex {
        Vec3 p;
        Vec3 n;
        uint8_t material = 0;
        bool solid = true;
    };

    struct Projected {
        float x = 0.0f, y = 0.0f, z = 0.0f;
        float r = 0.0f, g = 0.0f, b = 0.0f;
        float facing = 0.0f;
    };

    struct Ring {
        float y;
        float z;
        float rx;
        float rz;
    };

    std::vector<Vertex> vertices_;
    std::vector<uint32_t> indices_;
    std::vector<Projected> projected_;
    std::vector<float> depth_;
    std::vector<uint32_t> colour_;
    Vec3 pivot_;

    static void frame(Vec3 axis, Vec3& ex, Vec3& ey, Vec3& ez) {
        ey = normalize(axis);
        const Vec3 helper = std::fabs(ey.z) < 0.9f ? Vec3{0.0f, 0.0f, 1.0f} : Vec3{1.0f, 0.0f, 0.0f};
        ex = normalize(cross(ey, helper));
        ez = cross(ex, ey);
    }

    void grid(uint32_t start, int rows, int columns) {
        for (int i = 0; i < rows; ++i)
            for (int j = 0; j < columns; ++j) {
                const uint32_t a = start + uint32_t(i * (columns + 1) + j);
                const uint32_t b = a + 1;
                const uint32_t c = a + uint32_t(columns + 1);
                const uint32_t d = c + 1;
                indices_.insert(indices_.end(), {a, c, b, b, c, d});
            }
    }

    void ellipsoid(Vec3 centre, Vec3 radii, uint8_t material, Vec3 axis = {0.0f, 1.0f, 0.0f}, int rings = 10, int segments = 16) {
        Vec3 ex, ey, ez;
        frame(axis, ex, ey, ez);
        const uint32_t start = uint32_t(vertices_.size());
        for (int i = 0; i <= rings; ++i) {
            const float theta = 3.14159265f * float(i) / float(rings);
            for (int j = 0; j <= segments; ++j) {
                const float phi = 6.2831853f * float(j) / float(segments);
                const Vec3 u{std::sin(theta) * std::cos(phi), std::cos(theta), std::sin(theta) * std::sin(phi)};
                const Vec3 local{u.x * radii.x, u.y * radii.y, u.z * radii.z};
                const Vec3 normal{u.x / radii.x, u.y / radii.y, u.z / radii.z};
                vertices_.push_back({centre + ex * local.x + ey * local.y + ez * local.z, normalize(ex * normal.x + ey * normal.y + ez * normal.z), material});
            }
        }
        grid(start, rings, segments);
    }

    void sphere(Vec3 centre, float radius, uint8_t material) {
        ellipsoid(centre, {radius, radius, radius}, material, {0.0f, 1.0f, 0.0f}, 8, 12);
    }

    void tube(const std::vector<Vec3>& points, const std::vector<float>& radii, uint8_t material, bool joints = true) {
        constexpr int segments = 12;
        for (std::size_t k = 0; k + 1 < points.size(); ++k) {
            const Vec3 a = points[k], b = points[k + 1];
            const float ra = radii[k], rb = radii[k + 1];
            Vec3 ex, ey, ez;
            frame(b - a, ex, ey, ez);
            const float length = std::sqrt(dot(b - a, b - a));
            const float slope = length > 1e-6f ? (ra - rb) / length : 0.0f;
            const uint32_t start = uint32_t(vertices_.size());
            for (int i = 0; i <= 1; ++i) {
                const Vec3 c = i == 0 ? a : b;
                const float r = i == 0 ? ra : rb;
                for (int j = 0; j <= segments; ++j) {
                    const float phi = 6.2831853f * float(j) / float(segments);
                    const Vec3 radial = ex * std::cos(phi) + ez * std::sin(phi);
                    vertices_.push_back({c + radial * r, normalize(radial + ey * slope), material});
                }
            }
            grid(start, 1, segments);
        }
        if (joints)
            for (std::size_t k = 0; k < points.size(); ++k)
                if (radii[k] > 0.004f)
                    sphere(points[k], radii[k], material);
    }

    void loft(const std::vector<Ring>& rings, uint8_t material, float cx = 0.0f) {
        constexpr int segments = 20;
        const uint32_t start = uint32_t(vertices_.size());
        const int count = int(rings.size());
        std::vector<Vec3> points(std::size_t(count * (segments + 1)));
        for (int i = 0; i < count; ++i)
            for (int j = 0; j <= segments; ++j) {
                const float phi = 6.2831853f * float(j) / float(segments);
                points[std::size_t(i * (segments + 1) + j)] = {cx + std::cos(phi) * rings[std::size_t(i)].rx, rings[std::size_t(i)].y, rings[std::size_t(i)].z + std::sin(phi) * rings[std::size_t(i)].rz};
            }
        for (int i = 0; i < count; ++i)
            for (int j = 0; j <= segments; ++j) {
                const Vec3 p = points[std::size_t(i * (segments + 1) + j)];
                const Vec3 up = points[std::size_t(std::min(i + 1, count - 1) * (segments + 1) + j)] - points[std::size_t(std::max(i - 1, 0) * (segments + 1) + j)];
                const int jn = j == segments ? 1 : j + 1;
                const int jp = j == 0 ? segments - 1 : j - 1;
                const Vec3 around = points[std::size_t(i * (segments + 1) + jn)] - points[std::size_t(i * (segments + 1) + jp)];
                Vec3 n = normalize(cross(around, up));
                const Vec3 out{p.x - cx, 0.0f, p.z - rings[std::size_t(i)].z};
                if (dot(n, out) < 0.0f)
                    n = n * -1.0f;
                vertices_.push_back({p, n, material});
            }
        grid(start, count - 1, segments);
        for (int end = 0; end < 2; ++end) {
            const Ring& r = rings[std::size_t(end == 0 ? 0 : count - 1)];
            const uint32_t centre = uint32_t(vertices_.size());
            vertices_.push_back({{cx, r.y, r.z}, {0.0f, end == 0 ? 1.0f : -1.0f, 0.0f}, material});
            const uint32_t ring = start + uint32_t((end == 0 ? 0 : count - 1) * (segments + 1));
            for (int j = 0; j < segments; ++j)
                indices_.insert(indices_.end(), {centre, ring + uint32_t(j), ring + uint32_t(j + 1)});
        }
    }

    void thin(std::size_t from) {
        for (std::size_t i = from; i < vertices_.size(); ++i)
            vertices_[i].solid = false;
    }

    void strand(Vec3 root, Vec3 middle, Vec3 tip, float radius) {
        const std::size_t from = vertices_.size();
        tube({root, middle, tip}, {radius, radius * 0.6f, 0.002f}, Hair, false);
        thin(from);
        sphere(root, radius, Hair);
    }

    void finger(Vec3 root, Vec3 tip) {
        const std::size_t from = vertices_.size();
        tube({root, tip}, {0.005f, 0.0035f}, Skin);
        thin(from);
    }

    void build() {
        loft({{0.742f, -0.006f, 0.034f, 0.032f},
              {0.728f, -0.008f, 0.070f, 0.048f},
              {0.706f, -0.008f, 0.092f, 0.056f},
              {0.680f, 0.002f, 0.090f, 0.062f},
              {0.646f, 0.004f, 0.084f, 0.062f},
              {0.610f, 0.000f, 0.076f, 0.060f},
              {0.580f, -0.004f, 0.074f, 0.058f},
              {0.552f, -0.008f, 0.080f, 0.060f}},
             Top);
        ellipsoid({0.036f, 0.666f, 0.044f}, {0.038f, 0.036f, 0.036f}, Top);
        ellipsoid({-0.036f, 0.666f, 0.044f}, {0.038f, 0.036f, 0.036f}, Top);
        loft({{0.566f, -0.008f, 0.076f, 0.058f},
              {0.535f, -0.012f, 0.084f, 0.062f},
              {0.505f, -0.014f, 0.088f, 0.064f},
              {0.478f, -0.010f, 0.086f, 0.060f},
              {0.456f, -0.004f, 0.076f, 0.052f}},
             Shorts);
        ellipsoid({0.0f, 0.512f, -0.050f}, {0.078f, 0.048f, 0.042f}, Shorts);

        tube({{0.0f, 0.735f, -0.004f}, {0.0f, 0.795f, 0.030f}}, {0.024f, 0.022f}, Skin);
        ellipsoid({0.0f, 0.848f, 0.051f}, {0.062f, 0.070f, 0.064f}, Skin, normalize({0.0f, 1.0f, 0.18f}));
        ellipsoid({0.0f, 0.806f, 0.077f}, {0.032f, 0.027f, 0.032f}, Skin);
        ellipsoid({0.024f, 0.852f, 0.107f}, {0.012f, 0.015f, 0.004f}, Eye);
        ellipsoid({-0.024f, 0.852f, 0.107f}, {0.012f, 0.015f, 0.004f}, Eye);

        ellipsoid({0.0f, 0.884f, 0.020f}, {0.094f, 0.092f, 0.085f}, Hair);
        ellipsoid({0.0f, 0.905f, 0.059f}, {0.084f, 0.068f, 0.072f}, Hair);
        ellipsoid({0.0f, 0.838f, -0.021f}, {0.086f, 0.074f, 0.064f}, Hair);
        ellipsoid({0.064f, 0.832f, 0.025f}, {0.036f, 0.066f, 0.060f}, Hair);
        ellipsoid({-0.064f, 0.832f, 0.025f}, {0.036f, 0.066f, 0.060f}, Hair);
        strand({0.000f, 0.965f, 0.060f}, {0.000f, 0.993f, 0.100f}, {0.000f, 0.968f, 0.152f}, 0.018f);
        strand({0.050f, 0.950f, 0.025f}, {0.072f, 0.966f, 0.029f}, {0.086f, 0.970f, 0.045f}, 0.020f);
        strand({-0.050f, 0.950f, 0.025f}, {-0.070f, 0.964f, 0.031f}, {-0.084f, 0.968f, 0.047f}, 0.020f);
        strand({0.000f, 0.870f, -0.060f}, {0.000f, 0.850f, -0.100f}, {0.010f, 0.860f, -0.135f}, 0.024f);
        strand({0.040f, 0.845f, -0.060f}, {0.044f, 0.830f, -0.100f}, {0.050f, 0.835f, -0.130f}, 0.022f);
        strand({-0.040f, 0.845f, -0.060f}, {-0.046f, 0.828f, -0.100f}, {-0.040f, 0.830f, -0.135f}, 0.022f);
        strand({0.000f, 0.800f, -0.055f}, {0.006f, 0.785f, -0.090f}, {0.020f, 0.795f, -0.115f}, 0.020f);
        strand({0.074f, 0.820f, 0.005f}, {0.088f, 0.786f, -0.005f}, {0.094f, 0.762f, -0.030f}, 0.020f);
        strand({-0.074f, 0.820f, 0.005f}, {-0.088f, 0.786f, -0.005f}, {-0.096f, 0.760f, -0.028f}, 0.020f);
        strand({0.034f, 0.912f, 0.109f}, {0.038f, 0.886f, 0.125f}, {0.034f, 0.858f, 0.129f}, 0.016f);
        strand({-0.004f, 0.918f, 0.115f}, {-0.004f, 0.890f, 0.131f}, {0.000f, 0.860f, 0.135f}, 0.016f);
        strand({-0.042f, 0.912f, 0.105f}, {-0.046f, 0.884f, 0.121f}, {-0.044f, 0.856f, 0.125f}, 0.016f);

        tube({{-0.080f, 0.708f, -0.010f}, {-0.104f, 0.610f, 0.055f}, {-0.044f, 0.724f, 0.108f}}, {0.030f, 0.025f, 0.020f}, Top);
        ellipsoid({-0.032f, 0.754f, 0.114f}, {0.018f, 0.028f, 0.010f}, Skin, normalize({0.25f, 1.0f, 0.1f}));
        finger({-0.038f, 0.768f, 0.118f}, {-0.042f, 0.796f, 0.120f});
        finger({-0.028f, 0.773f, 0.120f}, {-0.028f, 0.804f, 0.122f});
        finger({-0.018f, 0.771f, 0.118f}, {-0.014f, 0.799f, 0.120f});
        tube({{0.080f, 0.708f, -0.010f}, {0.150f, 0.612f, -0.035f}, {0.085f, 0.535f, -0.068f}}, {0.030f, 0.025f, 0.020f}, Top);
        ellipsoid({0.062f, 0.515f, -0.074f}, {0.020f, 0.026f, 0.011f}, Skin, normalize({-0.6f, -1.0f, 0.0f}));

        tube({{-0.044f, 0.488f, -0.006f}, {-0.047f, 0.405f, -0.002f}}, {0.050f, 0.048f}, Shorts);
        tube({{-0.044f, 0.488f, -0.006f}, {-0.046f, 0.252f, 0.004f}, {-0.047f, 0.160f, -0.012f}, {-0.048f, 0.070f, -0.024f}}, {0.042f, 0.031f, 0.029f, 0.021f}, Skin);
        tube({{-0.048f, 0.108f, -0.022f}, {-0.048f, 0.030f, -0.024f}}, {0.030f, 0.032f}, Boot);
        ellipsoid({-0.048f, 0.028f, 0.006f}, {0.030f, 0.026f, 0.062f}, Boot);
        ellipsoid({-0.048f, 0.009f, 0.004f}, {0.032f, 0.010f, 0.064f}, Sole);

        tube({{0.046f, 0.488f, -0.015f}, {0.050f, 0.410f, -0.025f}}, {0.046f, 0.044f}, Shorts);
        tube({{0.046f, 0.488f, -0.015f}, {0.056f, 0.310f, -0.055f}, {0.062f, 0.326f, -0.130f}, {0.066f, 0.336f, -0.205f}}, {0.042f, 0.031f, 0.029f, 0.021f}, Skin);
        tube({{0.065f, 0.334f, -0.190f}, {0.067f, 0.338f, -0.250f}}, {0.031f, 0.032f}, Boot);
        ellipsoid({0.068f, 0.290f, -0.250f}, {0.030f, 0.056f, 0.028f}, Boot, normalize({0.0f, 1.0f, 0.15f}));
        ellipsoid({0.068f, 0.286f, -0.274f}, {0.031f, 0.056f, 0.009f}, Sole, normalize({0.0f, 1.0f, 0.15f}));

        constexpr float narrow = 0.82f;
        for (Vertex& v : vertices_) {
            v.p.x *= narrow;
            v.n = normalize({v.n.x / narrow, v.n.y, v.n.z});
        }
        Vec3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
        for (const Vertex& v : vertices_) {
            lo = {std::min(lo.x, v.p.x), std::min(lo.y, v.p.y), std::min(lo.z, v.p.z)};
            hi = {std::max(hi.x, v.p.x), std::max(hi.y, v.p.y), std::max(hi.z, v.p.z)};
        }
        pivot_ = (lo + hi) * 0.5f;
    }
};

}
