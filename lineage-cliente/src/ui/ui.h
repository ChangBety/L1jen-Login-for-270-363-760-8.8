// Immediate-mode interface: each frame the control functions are called, they draw
// into the renderer list and return the interaction. Each screen's state is a flat
// struct (focus, texts); there is no widget tree.
// 即时模式界面：每帧调用各控件函数，它们绘制到
// 渲染器列表并返回交互结果。每个界面的状态是一个扁平
// 结构体（焦点、文本）；不存在控件树。
#pragma once
#include <SDL3/SDL.h>
#include <span>
#include <string>
#include "render/graficos.h"

namespace lin {

// Frame input, already in logical coordinates (see Gpu::ajustar_vista).
// 帧输入，已转换为逻辑坐标（见 Gpu::ajustar_vista）。
struct EntradaFrame {
    int mx = -1, my = -1;
    bool clic = false;            // left button released this frame
    // 本帧松开左键。
    bool pulsado = false;         // left button pressed down this frame
    // 本帧按下左键。
    bool presionado = false;      // left button held
    // 左键保持按下。
    bool ctrl = false;            // Ctrl (or Cmd) held
    // Ctrl（或 Cmd）保持按下。
    bool shift = false;           // Shift held
    // Shift 保持按下。
    bool clic_derecho = false;
    bool doble_izquierdo = false; // left double-click within this frame (WM_LBUTTONDBLCLK)
    // 本帧左键双击（WM_LBUTTONDBLCLK）。
    bool doble_derecho = false;   // right double-click within this frame (WM_RBUTTONDBLCLK)
    // 本帧右键双击（WM_RBUTTONDBLCLK）。
    bool derecho_presionado = false;
    bool clic_medio = false;      // middle button (wheel) released this frame
    // 本帧松开中键（滚轮）。
    bool medio_presionado = false;  // middle button held
    // 中键保持按下。
    bool enter = false, tab = false, escape = false, retroceso = false;
    bool suprimir = false;        // Delete within this frame
    // 本帧按下 Delete 键。
    bool arriba = false, abajo = false, izquierda = false, derecha = false;  // held
    // 方向键保持按下。
    bool pagina_arriba = false, pagina_abajo = false;  // Page Up / Page Down this frame
    // 本帧按下 Page Up / Page Down。
    bool alt_c = false;           // Alt+C this frame (status window)
    // 本帧按下 Alt+C（状态窗口）。
    bool alt_i = false;           // Alt+I this frame (inventory)
    // 本帧按下 Alt+I（物品栏）。
    bool alt_s = false;           // Alt+S this frame (spells)
    // 本帧按下 Alt+S（法术）。
    char atajo_ctrl = 0;          // Ctrl+letter this frame (original client hotkeys: I S A Q H C V), else 0
    // 本帧按下 Ctrl+字母（原版快捷键：I S A Q H C V），否则为 0。
    int tecla_f = 0;              // F5..F12 pressed this frame (5..12; 0 = none): spell shortcuts
    // 本帧按下 F5..F12（5..12；0 = 无）：法术快捷键。
    int alt_numero = 0;           // Alt+1..Alt+9, Alt+0 this frame (1..10; 0 = none): shortcut bar
    // 本帧按下 Alt+1..Alt+9、Alt+0（1..10；0 = 无）：快捷栏。
    bool tecla_a = false;         // A without modifiers this frame (held attack, unless typing in chat)
    // 本帧无修饰键按下 A（持续攻击，除非正在聊天输入）。
    int numero = 0;               // 1..9, 0 without modifiers this frame (1..10): bar, unless typing in chat
    // 本帧无修饰键按下 1..9、0（1..10）：快捷栏，除非正在聊天输入。
    u16 numeros_mantenidos = 0;   // bit n-1: number n (1..10, 0 is 10) pressed now, with or without modifiers
    // 位 n-1：当前按下数字 n（1..10，0 即 10），无论是否带修饰键。
    int rueda = 0;                // mouse wheel this frame (+ upward)
    // 本帧鼠标滚轮（+ 向上）。
    int zoom = 0;                 // Ctrl/Cmd + (+1) or - (-1) this frame; 2 = Ctrl/Cmd 0 (automatic)
    // 本帧按下 Ctrl/Cmd + (+1) 或 - (-1)；2 = Ctrl/Cmd 0（自动）。
    char texto[64] = {};          // text typed this frame (UTF-8; only ASCII accepted)
    // 本帧输入的文本（UTF-8；仅接受 ASCII）。
    int ntexto = 0;
    u64 ahora_ms = 0;
    bool solto_fuera = false;     // left button released this frame with the pointer outside the window
    // 本帧在指针移出窗口时松开左键。
    bool salio_con_boton = false; // the pointer left the window with the left button held (until released)
    // 指针按住左键移出窗口（直到松开）。
};

namespace ui {

bool sobre(const EntradaFrame& e, int x, int y, int w, int h);
// Interface image (N.img) at (x, y).
// (x, y) 处的界面图像（N.img）。
void imagen(Graficos& g, u32 n, int x, int y, Capa capa = CAPA_UI);
// Button with image N (normal) and N+1 (highlighted). Returns true on click.
// 带图像 N（正常）和 N+1（高亮）的按钮。点击时返回 true。
bool boton(Graficos& g, const EntradaFrame& e, u32 n, int x, int y);
// Text button with an up or down triangle (scroll bars).
// 带上/下三角的文本按钮（滚动条）。
bool boton_flecha(Graficos& g, const EntradaFrame& e, bool arriba, int x, int y, int w, int h);
// Single-line text box. Returns true if Enter was pressed with focus.
// 单行文本框。获得焦点时按下 Enter 则返回 true。
bool caja_texto(Graficos& g, const EntradaFrame& e, std::string& valor, int x, int y, int ancho, bool foco,
                bool es_clave, size_t maximo, float escala = 1.0f);
// Simple text button (for controls the original has no image for).
// 简单文本按钮（用于原版没有对应图像的控件）。
bool boton_texto(Graficos& g, const EntradaFrame& e, std::string_view t, int x, int y, int w, int h,
                 float escala = 1.0f);

// Vertical scroll bar: up and down arrows, draggable thumb, and a click on the
// track advances a page; with `sobre_lista`, the wheel too. `pos` goes from 0 to total - visible.
// Called BEFORE drawing the rows: a click starting on the bar belongs to it until released (removes
// `pulsado` and `clic` from `e`), so releasing the thumb over a row does not activate it.
// 垂直滚动条：上/下箭头、可拖动的滑块，点击轨道
// 前进一页；设置 `sobre_lista` 时滚轮同样有效。`pos` 范围为 0 到 total - visible。
// 必须在绘制行之前调用：在滚动条上开始的点击在松开前都归它处理（从 `e`
// 移除 `pulsado` 和 `clic`），因此在某行上松开滑块不会激活该行。
struct BarraScroll {
    bool presionada = false;   // the button was pressed on the bar and stays pressed
    // 按钮在滚动条上按下并保持。
    bool arrastrando = false;  // ... over the thumb
    // ……在滑块上。
    bool movido = false;       // the pointer has already moved: pressing without moving does not change the position
    // 指针已移动：只按下不移动不会改变位置。
    int agarre = 0;            // distance of the pointer to the thumb's top edge at start
    // 开始时指针到滑块上边缘的距离。
    int my0 = 0;               // pointer y at start
    // 开始时指针的 y 坐标。
};
void barra_scroll(Graficos& g, EntradaFrame& e, BarraScroll& st, int x, int y, int ancho, int alto, u32 total,
                  u32 visibles, u32& pos, u64 clave, bool sobre_lista);

// Simple UI (login, character select and creation): dark box with border, and
// a text box with background (like caja_texto; true with Enter). Simple UI colors of the game.
// 简易 UI（登录、角色选择与创建）：带边框的深色框，以及
// 带背景的文本框（同 caja_texto；按 Enter 返回 true）。游戏简易 UI 的配色。
// Paleta oscura de gris neutro, al estilo del escritorio de Doubao.
// 中性深灰色板，对齐豆包桌面端深色主题。
constexpr u32 COLOR_FONDO_SIMPLE = rgba(15, 15, 15);
constexpr u32 COLOR_TITULO = rgba(235, 235, 235);
constexpr u32 COLOR_TEXTO = rgba(255, 255, 255);
constexpr u32 COLOR_BARRA = rgba(33, 33, 33);        // barra de ventana propia (#212121)
constexpr u32 COLOR_TARJETA = rgba(26, 26, 26);      // panel / tarjeta (#1A1A1A)
constexpr u32 COLOR_CAMPO = rgba(24, 24, 24);        // caja de texto (#181818)
constexpr u32 COLOR_HOVER = rgba(42, 42, 42);       // resaltado al pasar el cursor (#2A2A2A)
constexpr u32 COLOR_BORDE = rgba(56, 56, 56);         // borde gris neutro
constexpr u32 COLOR_TEXTO_SUAVE = rgba(160, 160, 160);
void recuadro(Graficos& g, int x, int y, int w, int h, u8 opacidad = 235);
bool campo(Graficos& g, const EntradaFrame& e, std::string& valor, int x, int y, int ancho, bool foco, bool es_clave,
           size_t maximo, float escala = 1.0f);
// Drop-down menu (in the `campo` look): the chosen one and "v"; when open, the list below, on top of
// everything. A click opens or closes it; one on an option selects it and returns true. While
// open, click and Escape belong to it: it removes `clic` and `escape` from `e` for controls
// drawn afterwards.
// 下拉菜单（外观同 `campo`）：显示当前选中项和“v”；展开时下方列表位于最上层。
// 点击可打开或关闭；点击某个选项则选中并返回 true。展开期间
// 点击和 Escape 归它处理：为后续绘制的控件从 `e` 移除 `clic` 和 `escape`。
bool desplegable(Graficos& g, EntradaFrame& e, std::span<const std::string> opciones, size_t& elegido, bool& abierto, int x,
                 int y, int ancho, float escala = 1.0f);
// Text horizontally centered in [x, x + w).
// 在 [x, x + w) 内水平居中的文本。
void texto_centrado(Graficos& g, std::string_view t, int x, int y, int w, u32 color = COLOR_TEXTO, float escala = 1.0f);

// Game window (status, inventory): the original frame 4131.img or, with simple UI, a
// text box with title and "[x]". `opacidad`: the background's (the game shows behind); the
// frame and text are a bit more opaque. Returns true if close was clicked.
// 游戏窗口（状态、物品栏）：原版边框 4131.img，或在简易 UI 下
// 带标题和“[x]”的文本框。`opacidad`：背景不透明度（后方可见游戏）；
// 边框和文字不透明度略高。点击关闭时返回 true。
constexpr int VENTANA_ANCHO = 247, VENTANA_ALTO = 304, VENTANA_Y = 36;
constexpr int ALTO_TITULO = 22;  // title bar: the window is dragged from here
// 标题栏：从此处拖动窗口。
bool ventana(Graficos& g, const EntradaFrame& e, bool simple, int x, int y, std::string_view titulo, u8 opacidad = 235);

// Own bar for borderless windows (game and settings): title and two buttons, close and
// minimize. On macOS they are on the left, like the system's.
// CROSS-PLATFORM: on Linux and Windows they are on the right; not tested on those platforms.
// 无边框窗口（游戏和设置）自带的栏：标题和两个按钮——关闭、
// 最小化。在 macOS 上位于左侧，与系统一致。
// 跨平台：在 Linux 和 Windows 上位于右侧；尚未在这些平台测试。
constexpr int BARRA_VENTANA_ALTO = 26;  // logical pixels
// 逻辑像素。
struct BotonesBarra {
    int cerrar, minimizar, lado;  // x of each, in logical pixels
    // 各自的 x 坐标，单位为逻辑像素。
};
BotonesBarra botones_barra(int ancho);
// Borderless window: bar (title, minimize, close) and, if `redimensionable`, the edges. Its
// mouse events are handled by barra_evento, not SDL_SetWindowHitTest: on macOS, with that test, the
// pointer is lost when released over the bar. Dragging follows the pointer's global position.
// 无边框窗口：栏（标题、最小化、关闭），以及在 `redimensionable` 时的边缘。
// 鼠标事件由 barra_evento 处理，而非 SDL_SetWindowHitTest：在 macOS 上使用该测试时，
// 在栏上松开指针会丢失指针。拖动跟随指针的全局位置。
constexpr int BORDE_IZQ = 1, BORDE_DER = 2, BORDE_ARR = 4, BORDE_ABA = 8;
enum class AccionBarra { NINGUNA, MINIMIZAR, CERRAR };
struct Barra {
    bool redimensionable = false;
    bool pulsada = false;      // the press started on the bar or an edge: what follows belongs to it
    // 按压在栏或边缘开始：后续操作归它处理。
    bool arrastrando = false;  // move (bordes == 0) or resize by `bordes`
    // 移动（bordes == 0）或按 `bordes` 缩放。
    int bordes = 0;            // BORDE_IZQ | BORDE_DER | BORDE_ARR | BORDE_ABA
    // 左 | 右 | 上 | 下 边缘。
    int boton = 0;             // bar button under the press: 1 minimize, 2 close, 0 none
    // 按压下的栏按钮：1 最小化，2 关闭，0 无。
    AccionBarra accion = AccionBarra::NINGUNA;  // on release over a button; taken by barra_frame
    // 在按钮上松开时；由 barra_frame 取用。
    float raton_x = 0, raton_y = 0;             // pointer global position at start
    // 开始时指针的全局位置。
    int vx = 0, vy = 0, vw = 0, vh = 0;         // the window at start
    // 开始时的窗口。
};
// A mouse event: true if it belongs to the bar or an edge (the rest of the window does not see it).
// `activa`: the bar is visible (windowed mode).
// 鼠标事件：若归栏或边缘处理则为 true（窗口其余部分不接收）。
// `activa`：栏可见（窗口模式）。
bool barra_evento(Gpu& gpu, SDL_Window* ventana, Barra& b, const SDL_Event& ev, bool activa);
// Each frame: follows the drag (releases it if the button is gone) and returns the requested action.
// 每帧：跟随拖动（按钮松开则结束拖动）并返回请求的动作。
AccionBarra barra_frame(SDL_Window* ventana, Barra& b);
// Lets the window manager move/resize the borderless window (title bar and edges) like a
// normal window; on macOS it only sets the minimum size.
// 让窗口管理器像普通窗口一样移动/缩放无边框窗口（标题栏和边缘）；
// 在 macOS 上仅设置最小尺寸。
void activar_hit_test(SDL_Window* ventana, Gpu& gpu, Barra& b);

// Window icon (and Dock on macOS): datos/iconos/<archivo> next to the executable or in the
// current directory (tools/generar_iconos.py). Without the file, the system one remains.
// 窗口图标（macOS 上还有 Dock 图标）：可执行文件旁或当前目录下的
// datos/iconos/<archivo>（tools/generar_iconos.py）。缺少该文件时保留系统图标。
void poner_icono(SDL_Window* ventana, const char* archivo);
// Draws the bar at the very top, in caller coordinates (`x0`, `y0`: its corner).
// 在最顶部绘制栏，使用调用方坐标（`x0`、`y0`：其角点）。
void barra_ventana(Graficos& g, const EntradaFrame& e, std::string_view titulo, int x0, int y0, int ancho);

}  // namespace ui
}  // namespace lin
