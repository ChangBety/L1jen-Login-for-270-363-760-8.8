// Original party / clan / friends list windows (original UI only), opened by the server's S_ShowHTML pages "party",
// "pledge" and "buddy" instead of showing them as HTML (windows 0x497240 / 0x4b92f0 / 0x419040 of S3EP1U.bin, all of
// the same shape; global [0x82468c] for the party one):
//  - translucent background 978 at (8,11), frame 979 (art 980 in the audit is its upper layer), close 969, scrollbar
//    with rail 971, arrows 974 / 972 and button 976 at x = frame width - 31, and 47 (0x47cd80);
//  - up to 17 rows (0x497184: `edi < first + 0x11`) from (25, 49), one per row height (13 px, the font height), each a
//    name; a marked row (the member is online) is tinted with the table-lookup blend 0x498d90 over 145 px, color [0x8f2b3c]
//    (the fork: a translucent blue).
// Page data (S_Party, S_Pledge, S_Buddy; fields separated by SEPARATOR_DATOS): party = name, members; pledge = clan, online,
// all (type 1 sends only the online list in the third field); buddy = list, online list. Names are separated by spaces.
// Unverified: the exact positions of the scrollbar and title, what tint the exe marks with, the row height.
// 原版的组队/血盟/好友列表窗口（仅原版界面），由服务器的 S_ShowHTML 页面 “party”、
// “pledge” 和 “buddy” 打开，而不是作为 HTML 显示（S3EP1U.bin 的窗口 0x497240 / 0x4b92f0 / 0x419040，
// 形状都相同；组队窗口的全局变量 [0x82468c]）：
//  - 半透明背景 978，位于 (8,11)，边框 979（审计中的美术 980 是其上层），关闭 969，滚动条
//    带轨道 971、箭头 974 / 972 和按钮 976，位于 x = 边框宽度 - 31，以及 47（0x47cd80）；
//  - 最多 17 行（0x497184：`edi < first + 0x11`），从 (25, 49) 开始，每行一个行高（13 像素，即字体高度），每行一个
//    名字；被标记的行（成员在线）用查表混合 0x498d90 在 145 像素上染色，颜色 [0x8f2b3c]
//    （该分支：半透明蓝色）。
// 页面数据（S_Party、S_Pledge、S_Buddy；字段以 SEPARATOR_DATOS 分隔）：party = 名称、成员；pledge = 血盟、在线、
// 全部（类型 1 在第三个字段只发送在线列表）；buddy = 列表、在线列表。名字以空格分隔。
// 未验证：滚动条和标题的精确位置、exe 用什么染色标记、行高。
#include <algorithm>
#include <sstream>
#include "app/app.h"

namespace lin {

namespace {

constexpr u32 IMG_BG = 978, IMG_FRAME = 979;
constexpr int ROW_H = 13, VISIBLE = 17, ROW_X = 25, ROW_Y = 49, SCROLL_Y = 47, TITLE_Y = 28;

std::vector<std::string> split(std::string_view s, char sep) {
    std::vector<std::string> out;
    size_t i = 0;
    while (i <= s.size()) {
        const size_t j = std::min(s.find(sep, i), s.size());
        if (j > i) out.emplace_back(s.substr(i, j - i));
        i = j + 1;
    }
    return out;
}

}  // namespace

bool es_pagina_lista(std::string_view p) { return p == "party" || p == "pledge" || p == "buddy"; }

void abrir_lista_orig(App& a, std::string_view pagina, std::string_view datos) {
    auto& l = a.lista;
    const std::vector<std::string> campo = split(datos, SEPARADOR_DATOS);
    auto nombres = [&](size_t i) { return i < campo.size() ? split(campo[i], ' ') : std::vector<std::string>{}; };
    l = {};
    l.abierta = true;
    l.filas.clear();
    if (pagina == "party") {
        l.tipo = 0;
        l.titulo = campo.empty() ? "" : campo[0];
        for (std::string& n : nombres(1)) l.filas.emplace_back(std::move(n), false);
    } else if (pagina == "pledge") {
        l.tipo = 1;
        l.titulo = campo.empty() ? "" : campo[0];
        const std::vector<std::string> en_linea = nombres(1), todos = nombres(2);
        const bool solo_en_linea = en_linea.empty();  // S_Pledge type 1: only the online members, in the third field
        // S_Pledge 类型 1：只有在线成员，在第三个字段。
        for (const std::string& n : todos)
            l.filas.emplace_back(n, solo_en_linea || std::find(en_linea.begin(), en_linea.end(), n) != en_linea.end());
    } else {
        l.tipo = 2;
        const std::vector<std::string> en_linea = nombres(1);
        for (const std::string& n : nombres(0)) l.filas.emplace_back(n, std::find(en_linea.begin(), en_linea.end(), n) != en_linea.end());
    }
}

Rect rect_lista_orig(const App& a) {
    const RegionAtlas f = a.g ? a.g->img(IMG_FRAME) : RegionAtlas{};
    return {(a.gpu.ancho() - f.w) / 2 - 130, 40, f.w, f.h};
}

void dibujar_lista_orig(App& a) {
    if (!a.lista.abierta || a.cfg.ui_simple) return;
    auto& l = a.lista;
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    arrastrar_ventana(a, IdVentana::LISTA);
    const Rect r = rect_ventana(a, IdVentana::LISTA);
    if (draw_original_frame(a, r.x, r.y, IMG_BG, 8, 11, IMG_FRAME, r.w - 26, 6) || e.escape) {
        l.abierta = false;
        e.escape = false;
        return;
    }
    const u64 kt = clave_orden(CAPA_UI_TEXTO, 16), kr = clave_orden(CAPA_UI, 12);
    if (!l.titulo.empty()) g.texto_sombra(l.titulo, static_cast<float>(r.x + ROW_X), static_cast<float>(r.y + TITLE_Y), kt, rgba(255, 230, 120));
    const u32 total = static_cast<u32>(l.filas.size());
    original_scrollbar(a, l.barra, r.x + r.w - 31, r.y + SCROLL_Y, VISIBLE * ROW_H, total, VISIBLE, l.pos, sobre_ventana(a, IdVentana::LISTA), 0, 0);
    for (u32 k = 0; k < VISIBLE && l.pos + k < total; ++k) {
        const auto& [nombre, en_linea] = l.filas[l.pos + k];
        const int y = r.y + ROW_Y + static_cast<int>(k) * ROW_H;
        if (en_linea) g.gpu().rectangulo(r.x + ROW_X, y, 145, ROW_H, kr, rgba(60, 90, 170, 110));
        g.texto_sombra(nombre, static_cast<float>(r.x + ROW_X + 2), static_cast<float>(y + (ROW_H - ALTO_GLIFO) / 2), kt, rgba(255, 255, 254));
    }
}

}  // namespace lin
