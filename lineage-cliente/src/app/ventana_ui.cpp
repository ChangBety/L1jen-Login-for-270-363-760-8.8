// Game window: in windowed mode, without a system border and with the own bar (title, minimize and
// close); in fullscreen, no bar. The bar goes above everything, like dialogs.
// 游戏窗口：窗口模式下没有系统边框，使用自带的栏（标题、最小化和
// 关闭）；全屏模式下没有栏。该栏位于最上层，与对话框一样。
#include "app/app.h"
#include "render/graficos.h"
#include "ui/ui.h"

namespace lin {

namespace {

// The bar stays above windows, like dialogs.
// 该栏位于窗口之上，与对话框一样。
constexpr u32 NIVEL_BARRA = NIVEL_SOBRE_VENTANAS;

}  // namespace

int alto_barra(const App& a) {
    // No bar while the game is loading or showing a capture, nor in fullscreen (whatever the window says).
    // 游戏加载或显示截图时没有栏，全屏时也没有（以窗口状态为准）。
    if (!a.g || a.render.activo || !a.ventana) return 0;
    return SDL_GetWindowFlags(a.ventana) & SDL_WINDOW_FULLSCREEN ? 0 : ui::BARRA_VENTANA_ALTO;
}

void dibujar_barra_ventana(App& a) {
    // Always: follows an ongoing drag and executes what the buttons requested.
    // 始终执行：跟随进行中的拖动并执行按钮所请求的操作。
    const ui::AccionBarra acc = ui::barra_frame(a.ventana, a.ventana_sin_borde);
    if (acc == ui::AccionBarra::MINIMIZAR) SDL_MinimizeWindow(a.ventana);
    if (acc == ui::AccionBarra::CERRAR) a.salir = true;
    if (alto_barra(a) == 0) return;
    // In content coordinates: the bar falls in the top strip of the grid.
    // 使用内容坐标：该栏落在网格的顶部条带。
    a.gpu.nivel_ventana(NIVEL_BARRA);
    ui::barra_ventana(*a.g, a.entrada, "Lineage", -a.gpu.origen_x(), -a.gpu.origen_y(), a.gpu.grid_ancho());
    a.gpu.nivel_ventana(0);
}

void alternar_pantalla_completa(App& a) {
    a.cfg.pantalla_completa = !a.cfg.pantalla_completa;
    if (a.ventana) SDL_SetWindowFullscreen(a.ventana, a.cfg.pantalla_completa);
}

}  // namespace lin
