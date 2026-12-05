// Deliverable 10: weather. S_Weather gives the snow and rain intensity separately (see
// Ev::CLIMA in mundo.cpp). L1J's WeatherTimeController chooses randomly each hour; the GM changes it with
// ".weather" (syntax depends on the server). If both arrive, rain is drawn.
// Particles have no state: each one's position is a function of time and its
// index (a hash), so there is nothing to create or delete. Only on outdoor maps.
// 交付物 10：天气。S_Weather 分别给出雪和雨的强度（见
// mundo.cpp 中的 Ev::CLIMA）。L1J 的 WeatherTimeController 每小时随机选择；GM 用
// “.weather”更改（语法取决于服务器）。若两者同时到达，则绘制雨。
// 粒子没有状态：每个粒子的位置都是时间和其
// 编号（一个哈希）的函数，因此无需创建或删除任何内容。仅在户外地图生效。
#include <cmath>
#include "app/app.h"
#include "mundo/luz.h"

namespace lin {

namespace {

u32 hash(u32 x) {
    x ^= x >> 16;
    x *= 0x7feb352d;
    x ^= x >> 15;
    x *= 0x846ca68b;
    return x ^ (x >> 16);
}

// The original draws no weather on dark maps (4666a6). Underwater it makes no sense either,
// though there are underwater maps outside that list.
// 原版在黑暗地图上不绘制天气（4666a6）。水下同样没有意义，
// 尽管该列表之外也存在水下地图。
bool hay_clima(const Mundo& m) { return !mapa_oscuro(m.mapa) && !m.submarino; }

}  // namespace

void dibujar_clima(App& a, int w, int h, u64 ahora) {
    const bool lluvia = a.mundo.lluvia > 0;
    const int intensidad = lluvia ? a.mundo.lluvia : a.mundo.nieve;
    if (intensidad == 0 || !hay_clima(a.mundo)) return;
    Gpu& gpu = a.g->gpu();
    // Above the whole world, but inside it: the original darkens it with night, names do not.
    // 位于整个世界之上，但仍在世界之内：原版会随夜晚将其变暗，而名称不会。
    const u64 k = clave_orden(CAPA_MUNDO, 0xFFFFFFFFu);
    if (lluvia) gpu.rectangulo(0, 0, w, h, k, rgba(10, 16, 30, static_cast<u8>(35 + 20 * intensidad)));  // overcast sky
    // 阴天。
    const int n = (w * h / 4000) * intensidad;
    for (int i = 0; i < n; ++i) {
        const u32 r = hash(static_cast<u32>(i) * 2654435761u + 17);
        const double fase = (r & 0xFFFF) / 65536.0;
        if (lluvia) {
            // 14 px drops falling diagonally at ~700 px/s.
            // 14 像素的雨滴，以约 700 像素/秒斜向落下。
            const double vel = 600 + (r >> 24) % 200;
            const double recorrido = h + 40;
            const double t = std::fmod(ahora * vel / 1000.0 + fase * recorrido, recorrido);
            const int x = static_cast<int>((r >> 8) % static_cast<u32>(w + 60)) - static_cast<int>(t * 0.25);
            const int y = static_cast<int>(t) - 20;
            gpu.rectangulo(x, y, 1, 7, k, rgba(190, 210, 240, 170));
            gpu.rectangulo(x - 1, y + 7, 1, 7, k, rgba(190, 210, 240, 140));
        } else {
            // 2 px flakes descending slowly and swaying sideways.
            // 2 像素的雪花，缓慢下落并左右摇摆。
            const double vel = 30 + (r >> 24) % 40;
            const double recorrido = h + 10;
            const double t = std::fmod(ahora * vel / 1000.0 + fase * recorrido, recorrido);
            const double vaiven = std::sin(ahora / 900.0 + fase * 6.283) * 12;
            const int x = static_cast<int>((r >> 8) % static_cast<u32>(w)) + static_cast<int>(vaiven);
            const int lado = 2 + static_cast<int>((r >> 4) & 1), y = static_cast<int>(t) - 5;
            gpu.rectangulo(x, y, lado, lado, k, rgba(250, 252, 255, 235));
            gpu.rectangulo(x - 1, y + 1, lado + 2, lado - 2, k, rgba(250, 252, 255, 110));  // soft edge
            // 柔和边缘。
        }
    }
}

}  // namespace lin
