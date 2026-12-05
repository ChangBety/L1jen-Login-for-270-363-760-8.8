// A signboard's card (original client window class 0x4a6c90, opened from 0x408300): a click on a world object of type 4 (a
// signboard) at 2 cells in x and 1 in y whose second pack text (title) is a desc-e id `$` shows frame 1197, the translucent background 1198 at
// (8,11), the `0x83 + heading` icon from the icon table at (25,45), the wrapped desc-e text below, and the close button
// 969 at (182,19). l1j-en sends signboards as S_SignboardPack (an S_CharPack with the name `$`) and does nothing on a click,
// so the card is client-only.
// 告示牌的卡片（原版客户端窗口类 0x4a6c90，从 0x408300 打开）：点击类型为 4（告示牌）、
// 位于 x 方向 2 格、y 方向 1 格，且第二个包文本（标题）为 desc-e id `$` 的世界对象时，显示边框 1197、位于
// (8,11) 的半透明背景 1198、位于 (25,45) 的图标表中 `0x83 + 朝向` 图标、下方自动换行的 desc-e 文本，以及位于
// (182,19) 的关闭按钮 969。l1j-en 以 S_SignboardPack（名称为 `$` 的 S_CharPack）发送告示牌，点击时不做任何处理，
// 因此该卡片仅由客户端实现。
#include <algorithm>
#include <charconv>
#include "app/app.h"
#include "recursos/fuente.h"

namespace lin {

namespace {

constexpr u32 IMG_FRAME = 1197, IMG_BACK = 1198, IMG_CLOSE = 969;
constexpr int CARD_W = 207, CARD_H = 289, ICON_BASE = 0x83;
constexpr int TEXT_X = 29, TEXT_Y = 78, TEXT_W = 150;

const u64 KEY_BACK = clave_orden(CAPA_UI, 10), KEY_FRAME = clave_orden(CAPA_UI, 11), KEY_CTRL = clave_orden(CAPA_UI, 16),
          KEY_TEXT = clave_orden(CAPA_UI_TEXTO, 16);

}  // namespace

Rect rect_cartel(const App& a) { return {(a.gpu.ancho() - CARD_W) / 2, a.gpu.alto() / 6, CARD_W, CARD_H}; }

void abrir_cartel(App& a, Slot s) {
    // l1j-en sends the `$` id in the pack's second text (the title); the first one is empty.
    // l1j-en 在包的第二个文本（标题）中发送 `$` id；第一个文本为空。
    const std::string_view nombre = texto(a.mundo, a.mundo.objetos.col<O_TITULO>()[s]);
    u32 id = 0;
    if (nombre.size() < 2 || nombre[0] != '$') return;
    const auto r = std::from_chars(nombre.data() + 1, nombre.data() + nombre.size(), id);
    if (r.ec != std::errc{} || r.ptr != nombre.data() + nombre.size()) return;
    a.cartel = {true, a.mundo.objetos.col<O_DIR>()[s], id};
}

void dibujar_cartel(App& a) {
    if (!a.cartel.abierto) return;
    arrastrar_ventana(a, IdVentana::CARTEL);
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    const Rect r = rect_ventana(a, IdVentana::CARTEL);
    g.gpu().dibujar(g.img(IMG_BACK), r.x + 8, r.y + 11, KEY_BACK, rgba(255, 255, 255, opacidad_ventanas(a)));
    g.gpu().dibujar(g.img(IMG_FRAME), r.x, r.y, KEY_FRAME);
    g.gpu().dibujar(g.icono(ICON_BASE + a.cartel.rumbo), r.x + 25, r.y + 45, KEY_CTRL);
    const bool sobre_cierre = ui::sobre(e, r.x + 182, r.y + 19, 14, 14);
    g.gpu().dibujar(g.img(IMG_CLOSE), r.x + 182, r.y + 19, KEY_CTRL, sobre_cierre ? rgba(255, 255, 255) : rgba(200, 200, 200));
    if (sobre_cierre && e.clic) a.cartel.abierto = false;
    // Line wrapping of the desc-e text (breaks at spaces; '\n' forces a newline).
    // desc-e 文本的换行（在空格处断开；'\n' 强制换行）。
    const std::string_view t = a.desc.linea(a.cartel.desc);
    int y = r.y + TEXT_Y;
    size_t i = 0;
    while (i < t.size() && y < r.y + CARD_H - 20) {
        size_t fin = i, ultimo_blanco = std::string_view::npos;
        while (fin < t.size() && t[fin] != '\n') {
            if (t[fin] == ' ') ultimo_blanco = fin;
            if (ancho_texto(t.data() + i, fin + 1 - i) > TEXT_W) {
                if (ultimo_blanco != std::string_view::npos) fin = ultimo_blanco;
                break;
            }
            ++fin;
        }
        g.texto_sombra(t.substr(i, fin - i), static_cast<float>(r.x + TEXT_X), static_cast<float>(y), KEY_TEXT, rgba(255, 255, 254));
        y += ALTO_GLIFO + 2;
        i = fin < t.size() && (t[fin] == ' ' || t[fin] == '\n') ? fin + 1 : fin;
    }
}

}  // namespace lin
