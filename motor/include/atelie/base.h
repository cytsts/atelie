// SPDX-License-Identifier: MIT
// Peças pequenas que todos usam: vetores, quatérnios, transformações rígidas e um grupo de trabalhadores.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <functional>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace atelie {

struct Vec2 { float x = 0, y = 0; };

struct Vec3 {
    float x = 0, y = 0, z = 0;
    float& operator[](int i) { return (&x)[i]; }
    float operator[](int i) const { return (&x)[i]; }
    Vec3 operator+(Vec3 b) const { return {x + b.x, y + b.y, z + b.z}; }
    Vec3 operator-(Vec3 b) const { return {x - b.x, y - b.y, z - b.z}; }
    Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3& operator+=(Vec3 b) { x += b.x; y += b.y; z += b.z; return *this; }
    Vec3& operator-=(Vec3 b) { x -= b.x; y -= b.y; z -= b.z; return *this; }
};
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(Vec3 a) { return std::sqrt(dot(a, a)); }
inline Vec3 normalize(Vec3 a) { float l = length(a); return l > 1e-20f ? a * (1 / l) : Vec3{0, 0, 1}; }
inline Vec3 lerp(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }

struct Vec4 {
    float x = 0, y = 0, z = 0, w = 0;
    Vec4 operator+(Vec4 b) const { return {x + b.x, y + b.y, z + b.z, w + b.w}; }
    Vec4 operator*(float s) const { return {x * s, y * s, z * s, w * s}; }
};

struct Quat {
    float x = 0, y = 0, z = 0, w = 1;
    Quat operator*(Quat b) const {
        return {w * b.x + x * b.w + y * b.z - z * b.y, w * b.y - x * b.z + y * b.w + z * b.x, w * b.z + x * b.y - y * b.x + z * b.w,
                w * b.w - x * b.x - y * b.y - z * b.z};
    }
    Vec3 rotate(Vec3 v) const {
        Vec3 u{x, y, z}, t = cross(u, v) * 2;
        return v + t * w + cross(u, t);
    }
};
inline Quat conjugate(Quat q) { return {-q.x, -q.y, -q.z, q.w}; }
inline Quat normalize(Quat q) {
    float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return l > 1e-12f ? Quat{q.x / l, q.y / l, q.z / l, q.w / l} : Quat{};
}
inline Quat axis_angle(Vec3 axis, float radians) {
    axis = normalize(axis);
    float s = std::sin(radians / 2);
    return {axis.x * s, axis.y * s, axis.z * s, std::cos(radians / 2)};
}
inline Quat between(Vec3 a, Vec3 b) {                       // o giro mais curto que leva `a` até `b`
    a = normalize(a), b = normalize(b);
    float d = dot(a, b);
    if (d < -.99999f) return axis_angle(std::fabs(a.x) < .9f ? cross(a, {1, 0, 0}) : cross(a, {0, 1, 0}), 3.14159265f);
    Vec3 c = cross(a, b);
    return normalize(Quat{c.x, c.y, c.z, 1 + d});
}
inline Quat from_axes(Vec3 x, Vec3 y) {                     // o giro que leva os eixos x e y a estes dois, já de tamanho um e em esquadro
    const Quat first = between({1, 0, 0}, x);
    const Vec3 was = first.rotate({0, 1, 0});
    return normalize(axis_angle(x, std::atan2(dot(cross(was, y), x), dot(was, y))) * first);
}
inline Quat slerp(Quat a, Quat b, float t) {
    float d = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    if (d < 0) b = {-b.x, -b.y, -b.z, -b.w}, d = -d;
    float p = 1 - t, q = t;
    if (d < .9995f) {
        float o = std::acos(d), s = std::sin(o);
        p = std::sin((1 - t) * o) / s, q = std::sin(t * o) / s;
    }
    return normalize(Quat{a.x * p + b.x * q, a.y * p + b.y * q, a.z * p + b.z * q, a.w * p + b.w * q});
}

struct Rigid {                                              // primeiro gira, depois anda
    Quat r;
    Vec3 t;
    Vec3 apply(Vec3 v) const { return r.rotate(v) + t; }
    Rigid operator*(const Rigid& b) const { return {r * b.r, apply(b.t)}; }
};
inline Rigid inverse(const Rigid& a) { Quat q = conjugate(a.r); return {q, -q.rotate(a.t)}; }

struct Affine {                                             // giro, escala e lugar juntos: os eixos da peça e a origem dela
    Vec3 x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1}, at;
    Vec3 turn(Vec3 v) const { return x * v.x + y * v.y + z * v.z; }
    Vec3 apply(Vec3 v) const { return turn(v) + at; }
    Affine operator*(const Affine& b) const { return {turn(b.x), turn(b.y), turn(b.z), apply(b.at)}; }
};

// Roda f(primeiro, último) sobre [0, n) num grupo fixo de trabalhadores; quem chama trabalha junto.
class Pool {
public:
    static Pool& get() { static Pool p; return p; }
    template <class F> void run(size_t n, F&& f, size_t least = 2048) {
        size_t parts = std::min<size_t>(workers_.size() + 1, std::max<size_t>(1, n / least));
        if (parts <= 1 || busy_.exchange(true)) { if (n) f(size_t(0), n); return; }
        std::function<void(size_t)> job = [&](size_t k) { f(n * k / parts, n * (k + 1) / parts); };
        {
            std::lock_guard l(m_);
            job_ = &job, next_ = 1, total_ = parts, left_ = parts - 1, ++turn_;
        }
        wake_.notify_all();
        job(0);
        std::unique_lock l(m_);
        done_.wait(l, [&] { return left_ == 0; });
        job_ = nullptr, busy_ = false;
    }
private:
    Pool() {
        unsigned n = std::clamp(std::thread::hardware_concurrency() / 2, 2u, 8u) - 1;
        for (unsigned i = 0; i < n; i++) workers_.emplace_back([this] { loop(); });
    }
    ~Pool() {
        { std::lock_guard l(m_); quit_ = true; }
        wake_.notify_all();
        for (auto& t : workers_) t.join();
    }
    void loop() {
        std::unique_lock l(m_);
        for (;;) {
            wake_.wait(l, [&] { return quit_ || (job_ && next_ < total_); });
            if (quit_) return;
            size_t k = next_++;
            auto* job = job_;
            l.unlock();
            (*job)(k);
            l.lock();
            if (--left_ == 0) done_.notify_one();
        }
    }
    std::vector<std::thread> workers_;
    std::mutex m_;
    std::condition_variable wake_, done_;
    std::function<void(size_t)>* job_ = nullptr;
    size_t next_ = 0, total_ = 0, left_ = 0, turn_ = 0;
    bool quit_ = false;
    std::atomic<bool> busy_{false};
};
template <class F> void parallel(size_t n, F&& f, size_t least = 2048) { Pool::get().run(n, std::forward<F>(f), least); }

}  // namespace atelie
