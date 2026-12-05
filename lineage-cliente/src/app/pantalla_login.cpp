// Login screen on a native 1080p logical grid: the throne-hall background (814.png) fills the
// whole window contain-centered (never cropped/stretched), and the original gold-frame panel
// (59.img) with its bitmap Login/Change/New/Exit buttons are upscaled to the grid. The account is
// remembered per server; the password is not.
// 登录屏：跑在 1080p 原生逻辑网格上。王座大厅背景（814.png）整幅 contain 居中铺满窗口
// （绝不裁切/拉伸）；原版金框面板（59.img）与 Login/Change/New/Exit 位图按钮在网格上等比
// 放大。账号按服务器记住；密码不记住。
#include <algorithm>
#include "app/app.h"
#include "i18n/textos.h"

namespace lin {

namespace {

const char* motivo_login(int codigo) {
    switch (codigo) {
    case 7: return tr(Tx::LOGIN_ERR_CUENTA_EXISTE);
    case 8: return tr(Tx::LOGIN_ERR_CLAVE);
    case 22: return tr(Tx::LOGIN_ERR_EN_USO);
    default: return tr(Tx::LOGIN_ERR_RECHAZO);
    }
}

}  // namespace

void iniciar_login(App& a) {
    if (a.usuario.empty() || a.clave.empty() || a.esperando) return;
    const Servidor& sv = servidor_elegido(a.cfg);
    if (!tabla_opcodes(sv.protocolo, a.op)) {
        a.aviso = std::string(tr(Tx::LOGIN_ERR_PROTOCOLO)) + sv.protocolo;
        return;
    }
    a.aviso.clear();
    a.esperando = true;
    if (!sv.lanzador.empty()) {  // first the server launcher, which prints the port of its local proxy
        // 先运行服务器启动器，它打印本地代理的端口。
        a.lanzador.iniciar(sv.lanzador);
        return;
    }
    a.red.iniciar(sv.host, sv.puerto, a.op);  // on connect the version and login are sent
    // 连接时发送版本和登录信息。
    a.estado_red_previo = EstadoRed::CONECTANDO;
}

void atender_lanzador(App& a) {
    u16 puerto = 0;
    if (!a.lanzador.terminado(puerto)) return;
    if (puerto == 0) {
        a.aviso = tr(Tx::LOGIN_ERR_LANZADOR);
        a.esperando = false;
        return;
    }
    a.red.iniciar(servidor_elegido(a.cfg).host, puerto, a.op);
    a.estado_red_previo = EstadoRed::CONECTANDO;
}

namespace {

}  // namespace

void eventos_login(App& a, const Evento& e) {
    switch (e.tipo) {
    case Ev::RESULTADO_LOGIN:
        if (e.v[0] == 0) {  // login ok: remember the account, then request the character list.
            // 登录成功：记住账号，随后请求角色列表（服务端在 C_CommonClick 后回 S_CharAmount + S_CharPacks）。
            if (servidor_elegido(a.cfg).usuario != a.usuario) {
                servidor_elegido(a.cfg).usuario = a.usuario;
                guardar_config(a.cfg);
            }
            enviar(a, cmd::lista_personajes(a.op));
        } else {
            a.aviso = motivo_login(e.v[0]);
            a.esperando = false;
            a.red.cerrar();
            a.estado_red_previo = EstadoRed::CERRADA;
        }
        break;
    case Ev::NOTICIAS:
        // Welcome announcement disabled: the login screen never shows the news box.
        // 欢迎公告已关闭：登录屏不再弹出公告框。
        break;
    default: break;
    }
}

void frame_login(App& a) {
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    const int PW = g.gpu().ancho(), PH = g.gpu().alto();

    // Background: keep the full image aspect ratio (contain, centered), never crop or stretch it.
    // 背景：按原图比例等比 contain 居中，绝不裁切或拉伸；空白处铺深色底。
    const RegionAtlas& bg = g.png(814);
    g.gpu().rectangulo(0, 0, PW, PH, clave_orden(CAPA_FONDO, 0), rgba(10, 9, 8, 255));
    if (bg.valida()) {
        const float sc = std::min(static_cast<float>(PW) / bg.w, static_cast<float>(PH) / bg.h);
        const float dw = bg.w * sc;
        const float dh = bg.h * sc;
        const float dx = (PW - dw) / 2;
        const float dy = (PH - dh) / 2;
        g.gpu().dibujar_escalado(bg, dx, dy, dw, dh, clave_orden(CAPA_FONDO, 1));
    }

    // The background art already carries the painted gold frame and button labels.
    // 背景图本身已画好金框与按钮；这里只把输入槽文字与按钮点击热区对齐到图中位置，
    // 不再叠加客户端原版金框/按钮素材。
    const int tx = std::lround(0.85205f * PW);
    const int y_usuario = std::lround(0.67025f * PH);
    const int y_clave = std::lround(0.71366f * PH);
    const int caja_ancho = std::lround(0.08789f * PW);
    const int alto_campo = std::lround(0.02431f * PH);
    // Painted gold frame bounds (for the connecting/error caption above it).
    // 背景图中金框的范围（用于其上方的连接/错误提示文字定位）。
    const int bx_panel = std::lround(0.72754f * PW);
    const int box_w_panel = std::lround(0.24179f * PW);
    const int by_panel = std::lround(0.65104f * PH);
    // Login fields use a larger glyph cell than the default 14px UI text.
    // 登录输入框使用比默认 14px 界面文字更大的字形单元。
    constexpr float ESCALA_TEXTO = 1.85f;

    // Only the connecting state locks the form; the welcome news panel stays non-blocking so the
    // account/password fields remain usable.
    // 仅连接中锁定表单；欢迎公告面板不阻塞，账号密码仍可输入。
    bool bloqueado = a.esperando;

    if (e.clic && ui::sobre(e, tx - 4, y_usuario - 4, caja_ancho + 8, alto_campo)) a.foco = 0;
    if (e.clic && ui::sobre(e, tx - 4, y_clave - 4, caja_ancho + 8, alto_campo)) a.foco = 1;
    if (e.tab) a.foco ^= 1;
    EntradaFrame sin_texto = e;
    sin_texto.ntexto = 0;
    sin_texto.retroceso = false;
    const EntradaFrame& ec = bloqueado ? sin_texto : e;

    if (ui::caja_texto(g, ec, a.usuario, tx, y_usuario, caja_ancho, a.foco == 0, false, 20, ESCALA_TEXTO)) a.foco = 1;
    bool enter_clave = ui::caja_texto(g, ec, a.clave, tx, y_clave, caja_ancho, a.foco == 1, true, 20, ESCALA_TEXTO);

    // Transparent hit zones aligned to the painted buttons in the background.
    // 透明点击热区，对齐背景图里画好的按钮。
    const int btx = std::lround(0.89167f * PW);
    const int btn_w = std::lround(0.05521f * PW);
    const int btn_h = std::lround(0.02963f * PH);
    const int by_login = std::lround(0.77222f * PH);
    const int by_exit = std::lround(0.88704f * PH);
    bool login = enter_clave;
    if (ui::sobre(e, btx, by_login, btn_w, btn_h) && e.clic) login = true;   // Login
    // Change / New: no-op.
    if (ui::sobre(e, btx, by_exit, btn_w, btn_h) && e.clic) a.salir = true;  // Exit

    if (e.escape) a.salir = true;
    if (login && !bloqueado) iniciar_login(a);

    if (a.esperando)
        ui::texto_centrado(g, tr(Tx::LOGIN_CONECTANDO), bx_panel, by_panel - 36, box_w_panel, rgba(255, 230, 150));
    if (!a.aviso.empty())
        ui::texto_centrado(g, a.aviso, bx_panel, by_panel - 36, box_w_panel, rgba(255, 120, 100));
}

}  // namespace lin
