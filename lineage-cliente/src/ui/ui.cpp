#include <algorithm>
#include <cmath>
#include "plataforma/archivo_mapeado.h"
#include "recursos/fuente.h"
#include "recursos/imagen.h"
#include "ui/ui.h"

namespace lin::ui {

bool sobre(const EntradaFrame& e, int x, int y, int w, int h) { return e.mx >= x && e.my >= y && e.mx < x + w && e.my < y + h; }

void imagen(Graficos& g, u32 n, int x, int y, Capa capa) { g.gpu().dibujar(g.img(n), x, y, clave_orden(capa, 0)); }

bool boton(Graficos& g, const EntradaFrame& e, u32 n, int x, int y) {
    RegionAtlas r = g.img(n);
    bool encima = r.valida() && sobre(e, x + r.ox, y + r.oy, r.w, r.h);
    if (encima) {
        RegionAtlas r2 = g.img(n + 1);
        if (r2.valida()) r = r2;
    }
    g.gpu().dibujar(r, x, y, clave_orden(CAPA_UI, 1));
    return encima && e.clic;
}

bool caja_texto(Graficos& g, const EntradaFrame& e, std::string& valor, int x, int y, int ancho, bool foco,
                bool es_clave, size_t maximo, float escala) {
    if (foco) {
        // 中文输入法：SDL 送来的是整段 UTF-8，按字符接收而不是只收 ASCII。
        for (int i = 0; i < e.ntexto;) {
            const char c = e.texto[i];
            if (static_cast<u8>(c) < 0x80) {
                if (c >= 0x20 && c < 0x7F && valor.size() < maximo) valor.push_back(c);
                ++i;
                continue;
            }
            u32 cp = 0;
            const size_t largo = largo_utf8(e.texto, e.ntexto, i, cp);
            if (largo == 0) { ++i; continue; }
            if (valor.size() + largo <= maximo) valor.append(e.texto + i, largo);
            i += static_cast<int>(largo);
        }
        // 退格删掉一整个字符（中文是 3 个字节）。
        if (e.retroceso && !valor.empty()) {
            size_t i = valor.size() - 1;
            while (i > 0 && (static_cast<u8>(valor[i]) & 0xC0) == 0x80) --i;
            valor.resize(i);
        }
    }
    char buf[256];
    size_t n = valor.size() < sizeof buf - 1 ? valor.size() : sizeof buf - 1;
    // 不要在 UTF-8 字符中间截断，否则整行会掉到 CP949 显示路径上。
    while (n > 0 && n < valor.size() && (static_cast<u8>(valor[n]) & 0xC0) == 0x80) --n;
    for (size_t i = 0; i < n; ++i) buf[i] = es_clave ? '*' : valor[i];
    std::string_view t(buf, n);
    int w = g.texto_escalado(t, x, y, clave_orden(CAPA_UI_TEXTO, 0), rgba(255, 255, 254), escala);
    // Blinking cursor like in the original.
    // 与原版一致的闪烁光标。
    const int alto_texto = std::lround(ALTO_GLIFO * escala);
    if (foco && (e.ahora_ms / 500) % 2 == 0 && w + 1 < ancho)
        g.gpu().rectangulo(x + w + 1, y, 1, alto_texto, clave_orden(CAPA_UI_TEXTO, 0), rgba(255, 255, 254));
    return foco && e.enter;
}

bool boton_texto(Graficos& g, const EntradaFrame& e, std::string_view t, int x, int y, int w, int h, float escala) {
    bool encima = sobre(e, x, y, w, h);
    u64 k = clave_orden(CAPA_UI, 100);  // above the panels
    // 位于面板之上。
    g.gpu().rectangulo(x, y, w, h, k, encima ? COLOR_HOVER : COLOR_TARJETA);
    g.gpu().rectangulo(x, y, w, 1, k + (1u << 24), COLOR_BORDE);
    g.gpu().rectangulo(x, y + h - 1, w, 1, k + (1u << 24), COLOR_BORDE);
    const int alto_texto = std::lround(ALTO_GLIFO * escala);
    const int tw = std::lround(ancho_texto(t.data(), t.size()) * escala);
    g.texto_escalado(t, x + (w - tw) / 2, y + (h - alto_texto) / 2, clave_orden(CAPA_UI_TEXTO, 100), COLOR_TEXTO, escala);
    return encima && e.clic;
}

bool boton_flecha(Graficos& g, const EntradaFrame& e, bool arriba, int x, int y, int w, int h) {
    const bool clic = boton_texto(g, e, "", x, y, w, h);
    // 4-row triangle (7, 5, 3, 1 px): the font has no arrows and "^" and "v" do not look alike.
    const u64 k = clave_orden(CAPA_UI, 100) + (2u << 24);
    for (int f = 0; f < 4; ++f) {
        const int ancho = 7 - 2 * f, fy = arriba ? y + (h + 4) / 2 - 1 - f : y + (h - 4) / 2 + f;
        g.gpu().rectangulo(x + (w - ancho) / 2, fy, ancho, 1, k, COLOR_TEXTO);
    }
    return clic;
}

void recuadro(Graficos& g, int x, int y, int w, int h, u8 opacidad) {
    const u32 borde = COLOR_BORDE;
    const u64 k = clave_orden(CAPA_UI, 2);
    g.gpu().rectangulo(x, y, w, h, k, rgba(26, 26, 26, opacidad));
    g.gpu().rectangulo(x, y, w, 1, k + (1ull << 24), borde);
    g.gpu().rectangulo(x, y + h - 1, w, 1, k + (1ull << 24), borde);
    g.gpu().rectangulo(x, y, 1, h, k + (1ull << 24), borde);
    g.gpu().rectangulo(x + w - 1, y, 1, h, k + (1ull << 24), borde);
}

bool campo(Graficos& g, const EntradaFrame& e, std::string& valor, int x, int y, int ancho, bool foco, bool es_clave,
           size_t maximo, float escala) {
    const int alto_texto = std::lround(ALTO_GLIFO * escala);
    g.gpu().rectangulo(x - 4, y - 4, ancho + 8, alto_texto + 8, clave_orden(CAPA_UI, 3),
                       foco ? COLOR_HOVER : COLOR_CAMPO);
    g.gpu().rectangulo(x - 4, y + alto_texto + 3, ancho + 8, 1, clave_orden(CAPA_UI, 4), COLOR_BORDE);
    return caja_texto(g, e, valor, x, y, ancho, foco, es_clave, maximo, escala);
}

bool desplegable(Graficos& g, EntradaFrame& e, std::span<const std::string> opciones, size_t& elegido, bool& abierto, int x,
                 int y, int ancho, float escala) {
    const int alto_texto = std::lround(ALTO_GLIFO * escala);
    const int fila = alto_texto + 8;
    const bool sobre_caja = sobre(e, x - 4, y - 4, ancho + 8, fila);
    g.gpu().rectangulo(x - 4, y - 4, ancho + 8, fila, clave_orden(CAPA_UI, 3), abierto || sobre_caja ? COLOR_HOVER : COLOR_CAMPO);
    g.gpu().rectangulo(x - 4, y + alto_texto + 3, ancho + 8, 1, clave_orden(CAPA_UI, 4), COLOR_BORDE);
    if (elegido < opciones.size())
        g.texto_escalado(opciones[elegido], x, y, clave_orden(CAPA_UI_TEXTO, 0), COLOR_TEXTO, escala);
    g.texto_escalado("v", x + ancho - 6, y, clave_orden(CAPA_UI_TEXTO, 0), COLOR_TEXTO_SUAVE, escala);
    bool cambio = false;
    if (abierto) {
        // The list goes in CAPA_ARRASTRE, on top of everything: at one window level, text from the controls below
        // of the same level (the settings window already uses 31) showed through its background.
        const u32 nivel_antes = g.gpu().nivel_ventana();
        g.gpu().nivel_ventana(0);
        const u64 kf = clave_orden(CAPA_ARRASTRE, 200), kt = clave_orden(CAPA_ARRASTRE, 210);
        const int ly = y - 4 + fila, lh = fila * static_cast<int>(opciones.size());
        g.gpu().rectangulo(x - 5, ly - 1, ancho + 10, lh + 2, kf, COLOR_BORDE);
        for (size_t i = 0; i < opciones.size(); ++i) {
            const int fy = ly + fila * static_cast<int>(i);
            const bool encima = sobre(e, x - 4, fy, ancho + 8, fila);
            g.gpu().rectangulo(x - 4, fy, ancho + 8, fila, kf + (1ull << 24),
                               encima ? COLOR_HOVER : i == elegido ? COLOR_TARJETA : COLOR_CAMPO);
            g.texto_escalado(opciones[i], x, fy + 4, kt, COLOR_TEXTO, escala);
            if (encima && e.clic) {
                cambio = i != elegido;
                elegido = i;
            }
        }
        g.gpu().nivel_ventana(nivel_antes);
        if (e.clic || e.escape) abierto = false;  // chose, or tapped outside
        e.clic = e.escape = false;
    } else if (sobre_caja && e.clic) {
        abierto = true;
        e.clic = false;
    }
    return cambio;
}

void texto_centrado(Graficos& g, std::string_view t, int x, int y, int w, u32 color, float escala) {
    const int tw = std::lround(ancho_texto(t.data(), t.size()) * escala);
    g.texto_escalado(t, static_cast<float>(x + (w - tw) / 2), static_cast<float>(y),
            clave_orden(CAPA_UI_TEXTO, 0), color, escala);
}

bool ventana(Graficos& g, const EntradaFrame& e, bool simple, int x, int y, std::string_view titulo, u8 opacidad) {
    const u8 marco = static_cast<u8>(std::min(255, opacidad + 60));
    constexpr u32 IMG_MARCO = 4131;  // TODO: the original's own windows (status, inventory)
    // 待办：原版自带的窗口（状态、物品栏）。
    const int w = VENTANA_ANCHO, h = VENTANA_ALTO;
    if (simple) {
        const u32 borde = COLOR_BORDE;
        g.gpu().rectangulo(x, y, w, h, clave_orden(CAPA_UI, 10), rgba(26, 26, 26, opacidad));
        g.gpu().rectangulo(x + 1, y + 1, w - 2, ALTO_TITULO - 2, clave_orden(CAPA_UI, 10) + (1ull << 24), rgba(33, 33, 33, marco));
        g.gpu().rectangulo(x, y, w, 1, clave_orden(CAPA_UI, 11), borde);
        g.gpu().rectangulo(x, y + h - 1, w, 1, clave_orden(CAPA_UI, 11), borde);
        g.gpu().rectangulo(x, y, 1, h, clave_orden(CAPA_UI, 11), borde);
        g.gpu().rectangulo(x + w - 1, y, 1, h, clave_orden(CAPA_UI, 11), borde);
        g.texto(titulo, x + 8, y + 6, clave_orden(CAPA_UI_TEXTO, 10), COLOR_TITULO);
        g.texto("[x]", x + w - 26, y + 6, clave_orden(CAPA_UI_TEXTO, 10), COLOR_TEXTO);
    } else {
        // The original frame has a transparent interior: it is filled behind.
        g.gpu().rectangulo(x + 6, y + 24, w - 12, h - 30, clave_orden(CAPA_UI, 10), rgba(20, 20, 20, opacidad));
        g.gpu().dibujar(g.img(IMG_MARCO), x, y, clave_orden(CAPA_UI, 11), rgba(255, 255, 255, marco));
        g.texto(titulo, x + 12, y + 8, clave_orden(CAPA_UI_TEXTO, 10), COLOR_TITULO);
    }
    // Close: the frame's X (or the "[x]"), top right.
    // 关闭：边框上的 X（或“[x]”），位于右上角。
    return e.clic && sobre(e, x + w - 28, y + 2, 26, 20);
}

void barra_scroll(Graficos& g, EntradaFrame& e, BarraScroll& st, int x, int y, int ancho, int alto, u32 total,
                  u32 visibles, u32& pos, u64 clave, bool sobre_lista) {
    if (total <= visibles) {
        st = {};
        pos = 0;
        return;
    }
    const u32 max = total - visibles;
    u32 p = std::min(pos, max);
    if (sobre_lista && e.rueda) p = static_cast<u32>(std::clamp<i64>(static_cast<i64>(p) - e.rueda, 0, max));
    const int flecha = ancho, pista_y = y + flecha, pista_h = alto - 2 * flecha;
    const int pulgar_h = std::max(ancho, pista_h * static_cast<int>(visibles) / static_cast<int>(total));
    const int libre = pista_h - pulgar_h;
    auto pulgar_en = [&](u32 q) { return pista_y + static_cast<int>(static_cast<i64>(libre) * q / max); };
    const bool arriba = boton_flecha(g, e, true, x, y, ancho, flecha);
    const bool abajo = boton_flecha(g, e, false, x, y + alto - flecha, ancho, flecha);
    if (!st.arrastrando) {  // releasing the thumb over an arrow is not a click on it
        // 在箭头上松开滑块并不等于点击该箭头。
        if (arriba && p > 0) --p;
        if (abajo && p < max) ++p;
    }
    const int pulgar_y = pulgar_en(p);
    const bool en_pulgar = sobre(e, x, pulgar_y, ancho, pulgar_h);
    if (e.pulsado && sobre(e, x, y, ancho, alto)) {
        st.presionada = true;
        if (en_pulgar) {
            st.arrastrando = true;
            st.movido = false;
            st.agarre = e.my - pulgar_y;
            st.my0 = e.my;
        } else if (sobre(e, x, pista_y, ancho, pista_h)) {  // click on the track: one page
            p = e.my < pulgar_y ? (p > visibles ? p - visibles : 0) : std::min(p + visibles, max);
        }
        e.pulsado = false;
    }
    if (st.arrastrando && e.presionado) {
        if (e.my != st.my0) st.movido = true;
        if (st.movido && libre > 0) {
            // To the nearest: pulgar_en rounds down, otherwise the position would slip a row.
            const i64 t = static_cast<i64>(e.my - st.agarre - pista_y);
            p = static_cast<u32>(std::clamp<i64>((t * max + libre / 2) / libre, 0, max));
        }
    }
    const bool activo = st.arrastrando || en_pulgar;
    if (st.presionada && !e.presionado) {
        st = {};
        e.clic = false;
    }
    g.gpu().rectangulo(x, pista_y, ancho, pista_h, clave, rgba(24, 24, 24, 230));
    g.gpu().rectangulo(x, pulgar_en(p), ancho, pulgar_h, clave + (1ull << 24),
                       activo ? rgba(150, 150, 150, 255) : rgba(95, 95, 95, 255));
    pos = p;
}

BotonesBarra botones_barra(int ancho) {
    constexpr int LADO = 18, M = 4;
#ifdef __APPLE__
    return {M, M + LADO + M, LADO};  // [close][minimize], like macOS
    // [关闭][最小化]，与 macOS 一致。
#else
    // CROSS-PLATFORM: not tested on Linux or Windows.
    // 跨平台：未在 Linux 和 Windows 上测试。
    return {ancho - LADO - M, ancho - 2 * LADO - 2 * M, LADO};
#endif
}

void barra_ventana(Graficos& g, const EntradaFrame& e, std::string_view titulo, int x0, int y0, int ancho) {
    g.gpu().rectangulo(x0, y0, ancho, BARRA_VENTANA_ALTO, clave_orden(CAPA_UI, 0), COLOR_BARRA);
    texto_centrado(g, titulo, x0, y0 + 7, ancho, COLOR_TITULO);
    const BotonesBarra b = botones_barra(ancho);
    // Only drawn (the click result is decided by barra_evento).
    // 仅负责绘制（点击结果由 barra_evento 决定）。
    boton_texto(g, e, "-", x0 + b.minimizar, y0 + 4, b.lado, b.lado);
    boton_texto(g, e, "x", x0 + b.cerrar, y0 + 4, b.lado, b.lado);
}

namespace {

constexpr int BORDE_GRUESO = 6;  // puntos
constexpr int TAM_MIN_W = 320, TAM_MIN_H = 240;

bool en_rango(int v, int inicio, int lado) { return v >= inicio && v < inicio + lado; }

// Bar button under (gx, gy) of the grid: 1 minimize, 2 close, 0 the bar with no button, -1 outside.
int boton_bajo(const Gpu& gpu, int gx, int gy) {
    const int ancho = gpu.grid_ancho();
    if (gy < 0 || gy >= BARRA_VENTANA_ALTO || gx < 0 || gx >= ancho) return -1;
    const BotonesBarra b = botones_barra(ancho);
    if (en_rango(gx, b.cerrar, b.lado)) return 2;
    if (en_rango(gx, b.minimizar, b.lado)) return 1;
    return 0;
}

// Window edges under (x, y) in window points.
// 窗口点坐标 (x, y) 处的窗口边缘。
int bordes_bajo(SDL_Window* v, float x, float y) {
    int ww = 0, wh = 0;
    SDL_GetWindowSize(v, &ww, &wh);
    int b = 0;
    if (x < BORDE_GRUESO) b |= BORDE_IZQ;
    if (x >= ww - BORDE_GRUESO) b |= BORDE_DER;
    if (y < BORDE_GRUESO) b |= BORDE_ARR;
    if (y >= wh - BORDE_GRUESO) b |= BORDE_ABA;
    return b;
}

void empezar_arrastre(SDL_Window* v, Barra& b, int bordes) {
    SDL_GetGlobalMouseState(&b.raton_x, &b.raton_y);
    SDL_GetWindowPosition(v, &b.vx, &b.vy);
    SDL_GetWindowSize(v, &b.vw, &b.vh);
    b.bordes = bordes;
    b.arrastrando = true;
}

}  // namespace

bool barra_evento(Gpu& gpu, SDL_Window* v, Barra& b, const SDL_Event& ev, bool activa) {
    if (!activa) return false;
    switch (ev.type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        if (ev.button.button != SDL_BUTTON_LEFT) return false;
        int gx = 0, gy = 0;
        gpu.a_grilla(ev.button.x, ev.button.y, gx, gy);
        const int boton = boton_bajo(gpu, gx, gy);
        if (boton > 0) {  // buttons take priority (also over the top edge)
            b.pulsada = true;
            b.boton = boton;
            return true;
        }
#if !defined(__APPLE__)
        // Linux/Windows: moving and resizing is done by the window manager via the hit-test
        // (activar_hit_test); a borderless window cannot move on its own in Wayland.
        // Linux/Windows：移动和缩放由窗口管理器通过命中测试（activar_hit_test）完成；
        // 在 Wayland 下，无边框窗口无法自行移动。
        if (boton == 0) return false;
#endif
        const int bordes = b.redimensionable ? bordes_bajo(v, ev.button.x, ev.button.y) : 0;
        if (bordes) {
            b.pulsada = true;
            b.boton = 0;
            empezar_arrastre(v, b, bordes);
            return true;
        }
        if (boton == 0) {  // bar with no button: drags the window
            b.pulsada = true;
            b.boton = 0;
            empezar_arrastre(v, b, 0);
            return true;
        }
        return false;
    }
    case SDL_EVENT_MOUSE_BUTTON_UP: {
        if (ev.button.button != SDL_BUTTON_LEFT || !b.pulsada) return false;
        int gx = 0, gy = 0;
        gpu.a_grilla(ev.button.x, ev.button.y, gx, gy);
        // A button counts if released over the same one pressed (and not dragged).
        if (!b.arrastrando && b.boton > 0 && boton_bajo(gpu, gx, gy) == b.boton)
            b.accion = b.boton == 1 ? AccionBarra::MINIMIZAR : AccionBarra::CERRAR;
        b.pulsada = false;
        b.arrastrando = false;
        b.boton = 0;
        return true;
    }
    case SDL_EVENT_MOUSE_MOTION:
        return b.pulsada;  // what started on the bar does not reach the game
    default:
        return false;
    }
}

AccionBarra barra_frame(SDL_Window* v, Barra& b) {
    if (b.arrastrando) {
        float x = 0, y = 0;
        if (!(SDL_GetGlobalMouseState(&x, &y) & SDL_BUTTON_LMASK)) {
            b.arrastrando = false;  // released outside the window: the up event closes the rest
            // 在窗口外松开：抬起事件会结束其余流程。
        } else {
            const int dx = static_cast<int>(x - b.raton_x), dy = static_cast<int>(y - b.raton_y);
            if (b.bordes == 0) {
                SDL_SetWindowPosition(v, b.vx + dx, b.vy + dy);
            } else {
                int x0 = b.vx, y0 = b.vy, w = b.vw, h = b.vh;
                if (b.bordes & BORDE_IZQ) {
                    w = std::max(TAM_MIN_W, b.vw - dx);
                    x0 = b.vx + b.vw - w;
                }
                if (b.bordes & BORDE_DER) w = std::max(TAM_MIN_W, b.vw + dx);
                if (b.bordes & BORDE_ARR) {
                    h = std::max(TAM_MIN_H, b.vh - dy);
                    y0 = b.vy + b.vh - h;
                }
                if (b.bordes & BORDE_ABA) h = std::max(TAM_MIN_H, b.vh + dy);
                SDL_SetWindowPosition(v, x0, y0);
                SDL_SetWindowSize(v, w, h);
            }
        }
    }
    const AccionBarra acc = b.accion;
    b.accion = AccionBarra::NINGUNA;
    return acc;
}

void poner_icono(SDL_Window* ventana, const char* archivo) {
    const char* base = SDL_GetBasePath();
    std::vector<u8> b;
    if (!leer_archivo(std::string(base ? base : "") + "datos/iconos/" + archivo, b) &&
        !leer_archivo(std::string("datos/iconos/") + archivo, b))
        return;
    ImagenRGBA img;
    if (!decodificar_png(b, img, false)) return;
    // RGBA32 = R, G, B, A bytes, like ImagenRGBA.
    // RGBA32 = R、G、B、A 字节，与 ImagenRGBA 相同。
    if (SDL_Surface* s = SDL_CreateSurfaceFrom(img.ancho, img.alto, SDL_PIXELFORMAT_RGBA32, img.px.data(), img.ancho * 4)) {
        SDL_SetWindowIcon(ventana, s);
        SDL_DestroySurface(s);
    }
}


#if !defined(__APPLE__)
namespace {
struct HitTestData {
    Gpu* gpu;
    Barra* barra;
};
HitTestData hit_test_data;

// Window-manager hit-test trial: edges resize, the title bar (except its buttons) moves the window, like a
// normal decorated window. Not used on macOS (see the note about barra_evento in ui.h).
SDL_HitTestResult hit_test(SDL_Window* v, const SDL_Point* p, void* data) {
    const auto* d = static_cast<const HitTestData*>(data);
    if (SDL_GetWindowFlags(v) & SDL_WINDOW_FULLSCREEN) return SDL_HITTEST_NORMAL;
    const float x = static_cast<float>(p->x), y = static_cast<float>(p->y);
    int gx = 0, gy = 0;
    d->gpu->a_grilla(x, y, gx, gy);
    const int boton = boton_bajo(*d->gpu, gx, gy);
    if (boton > 0) return SDL_HITTEST_NORMAL;  // minimize / close handled by barra_evento
    // 最小化/关闭由 barra_evento 处理。
    switch (d->barra->redimensionable ? bordes_bajo(v, x, y) : 0) {
    case BORDE_IZQ | BORDE_ARR: return SDL_HITTEST_RESIZE_TOPLEFT;
    case BORDE_DER | BORDE_ARR: return SDL_HITTEST_RESIZE_TOPRIGHT;
    case BORDE_IZQ | BORDE_ABA: return SDL_HITTEST_RESIZE_BOTTOMLEFT;
    case BORDE_DER | BORDE_ABA: return SDL_HITTEST_RESIZE_BOTTOMRIGHT;
    case BORDE_ARR: return SDL_HITTEST_RESIZE_TOP;
    case BORDE_ABA: return SDL_HITTEST_RESIZE_BOTTOM;
    case BORDE_IZQ: return SDL_HITTEST_RESIZE_LEFT;
    case BORDE_DER: return SDL_HITTEST_RESIZE_RIGHT;
    default: break;
    }
    return boton == 0 ? SDL_HITTEST_DRAGGABLE : SDL_HITTEST_NORMAL;
}
}  // namespace
#endif

void activar_hit_test(SDL_Window* v, Gpu& gpu, Barra& b) {
    SDL_SetWindowMinimumSize(v, TAM_MIN_W, TAM_MIN_H);
#if !defined(__APPLE__)
    hit_test_data = {&gpu, &b};
    SDL_SetWindowHitTest(v, hit_test, &hit_test_data);
#else
    (void)gpu;
    (void)b;
#endif
}

}  // namespace lin::ui
