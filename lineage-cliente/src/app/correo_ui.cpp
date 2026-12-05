// Mail (C_Mail / S_Mail). "/mail" opens the mailbox (0 normal, 1 clan, 2 saved); a click on a
// letter reads it (and it stays read on the server). From the letter: delete or save it. "Write" writes
// one to a character (50 adena) or to the whole clan (1000 adena per member). The subject and text go
// in UTF-16LE; the client only writes and shows ASCII (the rest stays as '?').
// A new letter arrives as S_Mail 0x50: chat notice (and it is added if its mailbox is open).
// The window uses the original mail graphics (Sprite.pak): the paper (656; 577 brings the printed
// labels and is covered with the fields), the
// read mark (657), close (658), Write (662), Delete (664), Cancel (578) and Send (582), each
// button with its highlighted image at N + 1. The original does not bring a "new mail" icon: the envelope
// at the top left (unread letters; a click opens the mail) is an own drawing.
// With the simple UI the paper is not used: a dark box, light text and text buttons.
// 邮件（C_Mail / S_Mail）。“/mail” 打开邮箱（0 普通，1 血盟，2 已保存）；点击
// 信件即阅读（在服务器上保持已读）。在信件中：删除或保存。“Write” 给
// 一个角色写一封（50 金币）或给整个血盟（每个成员 1000 金币）。主题和正文用
// UTF-16LE；客户端只写入和显示 ASCII（其余保持为 '?'）。
// 新信件以 S_Mail 0x50 到达：聊天提示（如果其邮箱打开则添加）。
// 窗口使用原版邮件图形（Sprite.pak）：纸张（656；577 带印刷
// 标签，被字段覆盖），
// 已读标记（657），关闭（658），Write（662），Delete（664），Cancel（578）和 Send（582），每个
// 按钮在 N + 1 处有高亮图像。原版没有 “新邮件” 图标：左上角的信封
// （未读信件；点击打开邮件）是自绘的。
// 简单 UI 不使用纸张：深色框、浅色文字和文本按钮。
#include <algorithm>
#include <cstdio>
#include <ctime>
#include "app/app.h"

namespace lin {

int texto_ajustado(Graficos& g, std::string_view t, int x, int y, int ancho, u64 clave, u32 color, int max_lineas);
std::string_view sin_espacios(std::string_view s);

namespace {

constexpr int ANCHO = 238, ALTO = 350, FILA = 26;
constexpr u32 IMG_PAPEL = 656, IMG_LEIDA = 657, IMG_CERRAR = 658, IMG_WRITE = 662,
              IMG_DELETE = 664, IMG_CANCEL = 578, IMG_SEND_OLD = 582;
// Original layout (S3EP1U.bin, ctor of the mail list window 0x417a90, drawing 0x417d50; compose ctor 0x455800): the list
// is paper 656 (238x350), 8 rows of 30 px from y=50, buttons at window coordinates.
// 原版布局（S3EP1U.bin，邮件列表窗口构造函数 0x417a90，绘制 0x417d50；撰写构造函数 0x455800）：列表
// 是纸张 656（238x350），从 y=50 开始 8 行 30 px，按钮在窗口坐标处。
constexpr u32 IMG_READ = 660, IMG_PAGE_UP = 666, IMG_PAGE_DOWN = 668;
// Compose window (ctor 0x453120): paper, tabs (rest; the hover box is +1), mode buttons (+ their chosen box), buttons.
// 撰写窗口（构造函数 0x453120）：纸张、标签（静止；悬停框为 +1）、模式按钮（+ 其选中框）、按钮。
constexpr u32 IMG_PAPER_COMPOSE = 1545, IMG_TAB_INBOX = 1564, IMG_TAB_KEEP = 1561, IMG_TAB_WRITE_SEL = 1573,
              IMG_MODE_PRIVATE = 1549, IMG_MODE_PRIVATE_SEL = 1551, IMG_MODE_CLAN = 1552, IMG_MODE_CLAN_SEL = 1554,
              IMG_SEND = 1580, IMG_CANCEL_COMPOSE = 1546, IMG_CLOSE_COMPOSE = 1583,
              IMG_READ_REPLY = 1574, IMG_READ_DELETE = 1558, IMG_READ_KEEP = 1577, IMG_READ_BACK = 1568;
constexpr int ROWS = 8, ROW_H = 30, ROW_Y = 50;
int selected_row = -1, page = 0;  // list state of the original window (reset on opening a mailbox)
// Text colors: ink on the paper, or the simple UI ones (chosen in each box).
// 文字颜色：纸上的墨水，或简单 UI 的颜色（在每个框中选择）。
u32 TINTA, TINTA_SUAVE, TINTA_VIVA;
constexpr const char* BANDEJAS[3] = {"Inbox", "Clan", "Saved"};

// The original list / letter / compose windows open at the origin of the 640x480 block (0x417d50); the simple interface centers them.
// 原版列表/信件/撰写窗口在 640x480 块的原点打开（0x417d50）；简单界面将它们居中。
int x0(const App& a) { return a.cfg.ui_simple ? (a.gpu.ancho() - ANCHO) / 2 : (a.gpu.ancho() - 640) / 2; }
int y0(const App& a) { return a.cfg.ui_simple ? 50 : 0; }

// Touchable text (on the paper): true with a click.
// 可点击的文字（在纸上）：点击时为 true。
bool vinculo(Graficos& g, const EntradaFrame& e, std::string_view t, int x, int y, u64 clave, bool activo) {
    const int w = ancho_texto(t.data(), t.size());
    const bool encima = ui::sobre(e, x, y - 2, w, ALTO_GLIFO + 4);
    g.texto(t, static_cast<float>(x), static_cast<float>(y), clave, activo || encima ? TINTA_VIVA : TINTA_SUAVE);
    if (activo) g.gpu().rectangulo(x, y + ALTO_GLIFO + 1, w, 1, clave, TINTA_VIVA);
    return encima && e.clic;
}

int sin_leer(const Correo& c) {
    return static_cast<int>(std::count_if(c.cartas.begin(), c.cartas.end(), [](const Carta& x) { return !x.leida && !x.enviada; }));
}

void abrir_bandeja(App& a, u8 b) {
    Correo& c = a.correo;
    c.abierto = true;
    c.bandeja = b;
    c.cartas.clear();  // the server sends nothing if it is empty
    // 为空时服务器不发送任何东西。
    c.leyendo = 0;
    selected_row = -1;
    page = 0;
    enviar(a, cmd::correo(a.op, b));
}

// Copy of s clipped to a width in pixels (without allocating memory: the caller gives the buffer).
// 按像素宽度裁剪的 s 的副本（不分配内存：调用者提供缓冲区）。
std::string_view clip(std::string_view s, int w, char* buf, size_t cap) {
    size_t n = std::min(s.size(), cap - 1);
    while (n > 0 && ancho_texto(s.data(), n) > w) --n;
    std::copy_n(s.data(), n, buf);
    buf[n] = 0;
    return {buf, n};
}

// The original mail window (ui_simple == 0): paper 656 list with 8 rows, paper 671 reading, paper 577 writing.
// 原版邮件窗口（ui_simple == 0）：纸张 656 列表 8 行，纸张 671 阅读，纸张 577 撰写。
void draw_original_mail(App& a) {
    Correo& c = a.correo;
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    const int x = x0(a), y = y0(a);
    const u64 kt = clave_orden(CAPA_UI_TEXTO, 72), kf = clave_orden(CAPA_UI, 0);
    TINTA = rgba(65, 65, 65), TINTA_SUAVE = rgba(105, 98, 88), TINTA_VIVA = rgba(150, 40, 20);  // ink 0x500510 = RGB555 0x2108
    // 墨水 0x500510 = RGB555 0x2108。
    char buf[96];
    char txt[200];
    auto text = [&](std::string_view t, int tx, int ty, u32 col) {
        g.texto(t, static_cast<float>(x + tx), static_cast<float>(y + ty), kt, col);
    };

    if (c.escribiendo) {
        // Compose window (S3EP1U ctor 0x453120, drawing 0x453750, send 0x453c60): paper 1545 (252x370) with the tabs
        // Inbox (55,31) / Write (118,31, chosen) / Saved (174,31), To fields (100,70) 116x16, Subject (100,90) 116x16 and
        // body (50,112) 170x192, private mode buttons (24,340) / clan (53,340), fee text at (50,310), Send (127,308),
        // Cancel (163,308) and close (230,5). The field at (100,55) (From) shows the own character name (RE_ROUND7).
        // 撰写窗口（S3EP1U 构造函数 0x453120，绘制 0x453750，发送 0x453c60）：纸张 1545（252x370）带标签
        // 收件箱（55,31）/ 撰写（118,31，选中）/ 保存（174,31），收件人字段（100,70）116x16，主题（100,90）116x16 和
        // 正文（50,112）170x192，私人模式按钮（24,340）/ 血盟（53,340），费用文字在（50,310），发送（127,308），
        // 取消（163,308）和关闭（230,5）。（100,55）处的字段（发件人）显示自己的角色名（RE_ROUND7）。
        g.gpu().dibujar(g.img(IMG_PAPER_COMPOSE), x, y, kf);
        const std::string_view propio = a.pj_sel >= 0 && a.pj_sel < static_cast<int>(a.pjs.size())
                                            ? std::string_view(a.pjs[static_cast<size_t>(a.pj_sel)].nombre) : std::string_view{};
        const std::string_view clan = a.pj_sel >= 0 && a.pj_sel < static_cast<int>(a.pjs.size())
                                          ? std::string_view(a.pjs[static_cast<size_t>(a.pj_sel)].clan) : std::string_view{};
        auto aviso = [&](size_t idx) { a.chat.agregar(a.mensajes.linea(idx), rgba(255, 255, 255), CHAT_SISTEMA); };
        // Tabs: Inbox / Saved close this window and open that mailbox (0x454060 / 0x454090); Write is the current one.
        // 标签：收件箱/保存关闭此窗口并打开该邮箱（0x454060 / 0x454090）；撰写是当前窗口。
        if (ui::boton(g, e, IMG_TAB_INBOX, x + 55, y + 31)) {
            c.escribiendo = false;
            abrir_bandeja(a, c.al_clan ? 1 : 0);
            return;
        }
        ui::imagen(g, IMG_TAB_WRITE_SEL, x + 118, y + 31, CAPA_UI);
        if (ui::boton(g, e, IMG_TAB_KEEP, x + 174, y + 31)) {
            c.escribiendo = false;
            abrir_bandeja(a, 2);
            return;
        }
        // Mode buttons (0x4540c0 private, 0x454100 clan: needs clan, text 1262; the clan name fills the locked To).
        // 模式按钮（0x4540c0 私人，0x454100 血盟：需要血盟，文本 1262；血盟名填充锁定的收件人）。
        if (ui::boton(g, e, IMG_MODE_PRIVATE, x + 24, y + 340) && c.al_clan) {
            c.al_clan = false;
            c.destino.clear();
        }
        if (ui::boton(g, e, IMG_MODE_CLAN, x + 53, y + 340) && !c.al_clan) {
            if (clan.empty()) aviso(0x4ee);
            else {
                c.al_clan = true;
                c.destino.assign(clan);
            }
        }
        ui::imagen(g, c.al_clan ? IMG_MODE_CLAN_SEL : IMG_MODE_PRIVATE_SEL, x + (c.al_clan ? 53 : 24), y + 340);
        char fee[64];
        std::snprintf(fee, sizeof fee, "%d %.*s", c.al_clan ? 1000 : 50, static_cast<int>(a.desc.linea(4).size()), a.desc.linea(4).data());
        g.texto(fee, static_cast<float>(x + 50), static_cast<float>(y + 310), kt, rgba(0, 0, 0));
        // From field (100,55): the opening handler 0x453a00 sets the own character name on each opening (RE_ROUND7 section 2);
        // in clan mode To has the clan name, locked (flag 2).
        // 发件人字段（100,55）：打开处理程序 0x453a00 在每次打开时设置自己的角色名（RE_ROUND7 第 2 节）；
        // 血盟模式下收件人是血盟名，锁定（标志 2）。
        text(clip(propio, 116, buf, sizeof buf), 100, 55, TINTA);
        if (c.al_clan && !clan.empty()) c.destino.assign(clan);
        // Fields: To (locked while it has the clan name), Subject (20), body (256).
        // 字段：收件人（有血盟名时锁定）、主题（20）、正文（256）。
        std::string* campos[3] = {&c.destino, &c.asunto, &c.cuerpo};
        const size_t maximos[3] = {16, 20, 256};
        const int fy[3] = {70, 90, 112}, fx[3] = {100, 100, 50}, fw[3] = {116, 116, 170}, fh[3] = {16, 16, 192};
        for (int i = 0; i < 3; ++i)
            if (e.clic && ui::sobre(e, x + fx[i], y + fy[i], fw[i], fh[i]) && !(i == 0 && c.al_clan)) c.foco = i;
        if (c.al_clan && c.foco == 0) c.foco = 1;
        if (e.tab) c.foco = (c.foco + 1) % 3;
        if (c.foco < 2 && !(c.foco == 0 && c.al_clan)) {
            std::string& v = *campos[c.foco];
            for (int i = 0; i < e.ntexto; ++i)
                if (e.texto[i] >= 0x20 && e.texto[i] < 0x7F && v.size() < maximos[c.foco]) v.push_back(e.texto[i]);
            if (e.retroceso && !v.empty()) v.pop_back();
        } else if (c.foco == 2) {  // the body is a multiline area: ASCII and Backspace
            // 正文是多行区域：ASCII 和退格。
            for (int i = 0; i < e.ntexto; ++i)
                if (e.texto[i] >= 0x20 && e.texto[i] < 0x7F && c.cuerpo.size() < maximos[2]) c.cuerpo.push_back(e.texto[i]);
            if (e.retroceso && !c.cuerpo.empty()) c.cuerpo.pop_back();
        }
        for (int i = 0; i < 2; ++i) {
            const int w = g.texto(*campos[i], static_cast<float>(x + fx[i]), static_cast<float>(y + fy[i]), kt, TINTA);
            if (c.foco == i && (e.ahora_ms / 500) % 2 == 0)
                g.gpu().rectangulo(x + fx[i] + w + 1, y + fy[i], 1, ALTO_GLIFO, kt, TINTA);
        }
        texto_ajustado(g, c.cuerpo, x + 50, y + 112, 170, kt, TINTA, 15);
        auto cerrar = [&] {
            c.escribiendo = c.abierto = false;
            c.asunto.clear();
            c.cuerpo.clear();
            e.escape = false;
        };
        if (ui::boton(g, e, IMG_SEND, x + 127, y + 308)) {
            // 0x453c60: no name (434), name over 16 (435), empty subject or body (1251), yourself (1252).
            const std::string_view dest = sin_espacios(c.destino);
            if (dest.empty()) aviso(0x1b2);
            else if (dest.size() > 16) aviso(0x1b3);
            else if (c.asunto.empty() || c.cuerpo.empty()) aviso(0x4e3);
            else if (!c.al_clan && dest == propio) aviso(0x4e4);
            else {
                enviar(a, cmd::escribir_correo(a.op, c.al_clan, dest, sin_espacios(c.asunto), sin_espacios(c.cuerpo)));
                cerrar();
            }
        }
        if (ui::boton(g, e, IMG_CANCEL_COMPOSE, x + 163, y + 308) || ui::boton(g, e, IMG_CLOSE_COMPOSE, x + 230, y + 5) || e.escape)
            cerrar();
        e.ntexto = 0;
        e.enter = false;
        return;
    }

    if (c.leyendo) {
        // Reading window (S3EP1U class 0x4541b0, global [0x7026f8], filled by the S_Mail handler at 0x492bb4): the compose paper 1545
        // with four read-only fields, From = the letter's name column (100,55), To = the own name (100,70), Subject (100,90) 116 px
        // and the body (50,112) 170x192; the same tabs and mode buttons as the compose window (they close this window and open the
        // mailbox / compose / saved / private list / clan list), the close X (230,5) and four buttons at y 308: Reply (56) 1574, Delete (96)
        // 1558, Keep (138) 1577 and Back to list (174) 1568 (callbacks 0x4555b0, 0x455610, 0x455660, 0x455680).
        // 阅读窗口（S3EP1U 类 0x4541b0，全局 [0x7026f8]，由 0x492bb4 的 S_Mail 处理程序填充）：撰写纸张 1545
        // 带四个只读字段，发件人 = 信件的名称列（100,55），收件人 = 自己的名字（100,70），主题（100,90）116 px
        // 和正文（50,112）170x192；与撰写窗口相同的标签和模式按钮（它们关闭此窗口并打开
        // 邮箱/撰写/保存/私人列表/血盟列表），关闭 X（230,5）和 y 308 处的四个按钮：回复（56）1574，删除（96）
        // 1558，保存（138）1577 和返回列表（174）1568（回调 0x4555b0、0x455610、0x455660、0x455680）。
        g.gpu().dibujar(g.img(IMG_PAPER_COMPOSE), x, y, kf);
        const std::string_view propio = a.pj_sel >= 0 && a.pj_sel < static_cast<int>(a.pjs.size())
                                            ? std::string_view(a.pjs[static_cast<size_t>(a.pj_sel)].nombre) : std::string_view{};
        const auto it = std::find_if(c.cartas.begin(), c.cartas.end(), [&](const Carta& m) { return m.id == c.leyendo; });
        if (it != c.cartas.end()) {
            text(clip(it->otro, 116, buf, sizeof buf), 100, 55, TINTA);
            text(clip(propio, 116, buf, sizeof buf), 100, 70, TINTA);
            text(clip(it->asunto, 116, buf, sizeof buf), 100, 90, TINTA);
        }
        texto_ajustado(g, c.texto, x + 50, y + 112, 170, kt, TINTA, 15);
        // Tabs and mode buttons: 0x455450 mailbox, 0x455480 compose, 0x4554b0 saved, 0x4554e0 private list, 0x455510 clan list.
        // 标签和模式按钮：0x455450 邮箱，0x455480 撰写，0x4554b0 保存，0x4554e0 私人列表，0x455510 血盟列表。
        if (ui::boton(g, e, IMG_TAB_INBOX, x + 55, y + 31) || ui::boton(g, e, IMG_MODE_PRIVATE, x + 24, y + 340)) {
            abrir_bandeja(a, 0);
            return;
        }
        if (ui::boton(g, e, IMG_TAB_WRITE_SEL - 2, x + 118, y + 31)) {
            c.leyendo = 0;
            c.escribiendo = true;
            c.al_clan = false;
            c.destino.clear();
            c.foco = 0;
            return;
        }
        if (ui::boton(g, e, IMG_TAB_KEEP, x + 174, y + 31)) {
            abrir_bandeja(a, 2);
            return;
        }
        if (ui::boton(g, e, IMG_MODE_CLAN, x + 53, y + 340)) {
            abrir_bandeja(a, 1);
            return;
        }
        // Reply (0x4555b0): the compose window in private mode with To = the letter's name column.
        // 回复（0x4555b0）：私人模式的撰写窗口，收件人 = 信件的名称列。
        if (ui::boton(g, e, IMG_READ_REPLY, x + 56, y + 308) && it != c.cartas.end()) {
            c.escribiendo = true;
            c.al_clan = false;
            c.destino = it->otro;
            c.asunto.clear();
            c.cuerpo.clear();
            c.foco = 1;
            c.leyendo = 0;
            return;
        }
        if (ui::boton(g, e, IMG_READ_DELETE, x + 96, y + 308)) enviar(a, cmd::correo(a.op, static_cast<u8>(0x30 + c.bandeja), c.leyendo));
        if (ui::boton(g, e, IMG_READ_KEEP, x + 138, y + 308)) enviar(a, cmd::correo(a.op, 0x40, c.leyendo));
        if (ui::boton(g, e, IMG_READ_BACK, x + 174, y + 308)) {
            c.leyendo = 0;  // returns to the list, which keeps its page and row (0x455680 reopens it)
            // 返回列表，列表保留其页面和行（0x455680 重新打开它）。
            return;
        }
        if (ui::boton(g, e, IMG_CLOSE_COMPOSE, x + 230, y + 5) || e.escape) {  // 0x455270: only this window closes
            // 0x455270：只关闭此窗口。
            c.leyendo = 0;
            c.abierto = false;
            e.escape = false;
        }
        return;
    }

    g.gpu().dibujar(g.img(IMG_PAPEL), x, y, kf);
    // The original has one mailbox per window: the title (y 15) shows it, a click moves to the next.
    // 原版每个窗口有一个邮箱：标题（y 15）显示它，点击转到下一个。
    const int pages = std::max(1, (static_cast<int>(c.cartas.size()) + ROWS - 1) / ROWS);
    page = std::clamp(page, 0, pages - 1);
    std::snprintf(txt, sizeof txt, "%s  %d/%d", BANDEJAS[c.bandeja], page + 1, pages);
    text(txt, 30, 15, TINTA);
    if (e.clic && ui::sobre(e, x + 30, y + 13, 150, 14)) abrir_bandeja(a, static_cast<u8>((c.bandeja + 1) % 3));
    if (c.cartas.empty()) text("No mail.", 30, ROW_Y, TINTA_SUAVE);
    const int n = static_cast<int>(c.cartas.size());
    for (int r = 0; r < ROWS && page * ROWS + r < n; ++r) {
        const int i = page * ROWS + r, fy = ROW_Y + r * ROW_H;
        const Carta& m = c.cartas[static_cast<size_t>(i)];
        const bool over = ui::sobre(e, x + 16, y + fy - 2, 200, ROW_H - 2);
        if (over && e.clic) selected_row = i;
        const u32 col = m.leida ? TINTA_SUAVE : TINTA;
        if (selected_row == i) g.gpu().dibujar(g.img(IMG_LEIDA), x + 18, y + fy, kf + 2);
        std::snprintf(txt, sizeof txt, "%04d", static_cast<int>(m.id % 10000));  // 0x500308 "%04d"
        // 0x500308 “%04d”。
        text(clip(txt, 24, buf, sizeof buf), 30, fy, col);
        text(clip(m.otro, 72, buf, sizeof buf), 60, fy, col);
        const std::time_t f = static_cast<std::time_t>(m.fecha);
        char fecha[32] = "";
        if (const std::tm* tm = std::localtime(&f)) std::strftime(fecha, sizeof fecha, "%y/%m/%d", tm);
        text(clip(fecha, 48, buf, sizeof buf), 135, fy, TINTA_SUAVE);  // the original keeps an 8-char yy/mm/dd text here
        // 原版在这里保存 8 字符的 yy/mm/dd 文本。
        text(clip(m.asunto, 160, buf, sizeof buf), 30, fy + 12, col);
    }
    if (ui::sobre(e, x, y, ANCHO, ALTO) && e.rueda) page = std::clamp(page - (e.rueda > 0 ? 1 : -1), 0, pages - 1);
    // Buttons (window coordinates, from the constructor): close, Read, Write, Delete, page up / down.
    // 按钮（窗口坐标，来自构造函数）：关闭、阅读、撰写、删除、上/下翻页。
    if (ui::boton(g, e, IMG_CERRAR, x + 209, y + 305) || e.escape) {
        c.abierto = false;
        e.escape = false;
        return;
    }
    const bool has_sel = selected_row >= 0 && selected_row < n;
    if (ui::boton(g, e, IMG_READ, x + 34, y + 332) && has_sel)
        enviar(a, cmd::correo(a.op, static_cast<u8>(0x10 + c.bandeja), c.cartas[static_cast<size_t>(selected_row)].id));
    if (ui::boton(g, e, IMG_WRITE, x + 139, y + 304)) {
        c.escribiendo = true;
        c.al_clan = c.bandeja == 1;  // the clan list opens clan mode (0x480e0b), the others private (0x480e14)
        // 血盟列表打开血盟模式（0x480e0b），其他打开私人模式（0x480e14）。
        c.destino.clear();
        if (c.al_clan && a.pj_sel >= 0 && a.pj_sel < static_cast<int>(a.pjs.size())) c.destino = a.pjs[static_cast<size_t>(a.pj_sel)].clan;
        c.foco = c.al_clan ? 1 : 0;
    }
    if (ui::boton(g, e, IMG_DELETE, x + 171, y + 304) && has_sel)
        enviar(a, cmd::correo(a.op, static_cast<u8>(0x30 + c.bandeja), c.cartas[static_cast<size_t>(selected_row)].id));
    if (ui::boton(g, e, IMG_PAGE_UP, x + 64, y + 311) && page > 0) --page;
    if (ui::boton(g, e, IMG_PAGE_DOWN, x + 99, y + 311) && page + 1 < pages) ++page;
}

}  // namespace

bool comando_correo(App& a, std::string_view orden) {
    if (orden != "mail" && orden != "Mail") return false;
    abrir_bandeja(a, 0);
    return true;
}

void eventos_correo(App& a, const Evento& e) {
    if (e.tipo != Ev::CORREO) return;
    Correo& c = a.correo;
    const int t = e.v[CO_TIPO];
    if (t <= 2) {
        if (!e.v[CO_LISTA]) {
            c.bandeja = static_cast<u8>(t);
            c.cartas.clear();
            return;
        }
        c.cartas.push_back({e.id, static_cast<u32>(e.v[CO_FECHA]), e.v[CO_LEIDA] != 0, e.v[CO_ENVIADA] != 0,
                            std::string(e.s[0]), std::string(e.s[1])});
        if (t == 0) c.nuevas = sin_leer(c);  // the server sends the mailbox on entry: the envelope
        // 服务器在进入时发送邮箱：信封。
    } else if (t >= 0x10 && t <= 0x12) {
        c.leyendo = e.id;
        c.texto.assign(e.s[1]);
        for (Carta& x : c.cartas)
            if (x.id == e.id) x.leida = true;
        if (c.bandeja == 0) c.nuevas = sin_leer(c);
    } else if (t == 0x20 || t == 0x21) {
        a.chat.agregar(e.v[CO_OK] ? "The mail was sent." : "The mail could not be sent (the mailbox is full).",
                       rgba(255, 230, 120), CHAT_SISTEMA);
    } else if ((t >= 0x30 && t <= 0x32) || t == 0x40 || t == 0x41) {
        std::erase_if(c.cartas, [&](const Carta& x) { return x.id == e.id; });  // deleted or moved to saved
        // 已删除或移到已保存。
        if (c.leyendo == e.id) c.leyendo = 0;
    } else if (t == 0x50 && !e.v[CO_ENVIADA]) {
        char aviso[160];
        std::snprintf(aviso, sizeof aviso, "New mail from %.*s: %.*s (/mail)", static_cast<int>(e.s[0].size()), e.s[0].data(),
                      static_cast<int>(e.s[1].size()), e.s[1].data());
        a.chat.agregar(aviso, rgba(255, 230, 120), CHAT_SISTEMA);
        ++c.nuevas;
        if (c.abierto && c.bandeja == 0) c.cartas.push_back({e.id, static_cast<u32>(std::time(nullptr)), false, false,
                                                               std::string(e.s[0]), std::string(e.s[1])});
    }
}

bool sobre_correo(const App& a) {
    const Correo& c = a.correo;
    return (c.abierto && ui::sobre(a.entrada, x0(a), y0(a), c.escribiendo && !a.cfg.ui_simple ? 252 : ANCHO, c.escribiendo && !a.cfg.ui_simple ? 370 : ALTO)) || (c.nuevas > 0 && !c.abierto && ui::sobre(a.entrada, 8, 8, 56, 20));
}

// The new mail notice: an envelope at the top left with the count; a click opens the mail.
// 新邮件提示：左上角带数量的信封；点击打开邮件。
void dibujar_sobre(App& a) {
    Correo& c = a.correo;
    if (c.nuevas <= 0 || c.abierto) return;
    Graficos& g = *a.g;
    const EntradaFrame& e = a.entrada;
    constexpr int X = 10, Y = 10, W = 24, H = 16;
    const u64 k = clave_orden(CAPA_UI, 40), kl = clave_orden(CAPA_UI, 41);
    const bool encima = ui::sobre(e, X - 2, Y - 2, W + 30, H + 4);
    // Make it noticeable: it blinks softly the first times it is seen (every half second).
    // 让它显眼：最初看到时柔和闪烁（每半秒）。
    const bool fuerte = encima || (e.ahora_ms / 500) % 2 == 0;
    g.gpu().rectangulo(X - 1, Y - 1, W + 2, H + 2, k, rgba(70, 45, 20, 255));
    g.gpu().rectangulo(X, Y, W, H, k + 1, fuerte ? rgba(250, 240, 210) : rgba(225, 210, 175));
    for (int i = 0; i <= W / 2; ++i) {  // the flap: a V from the top corner to the center
        // 封口：从顶角到中心的 V。
        const int dy = i * (H - 6) / (W / 2);
        g.gpu().rectangulo(X + i, Y + dy, 1, 1, kl, rgba(120, 85, 50));
        g.gpu().rectangulo(X + W - 1 - i, Y + dy, 1, 1, kl, rgba(120, 85, 50));
    }
    g.gpu().rectangulo(X + W / 2 - 2, Y + H - 7, 4, 4, kl, rgba(180, 40, 30));  // the seal
    // 封蜡。
    char t[16];
    std::snprintf(t, sizeof t, "%d", c.nuevas);
    g.texto_sombra(t, static_cast<float>(X + W + 5), static_cast<float>(Y + 2), clave_orden(CAPA_UI_TEXTO, 41), rgba(255, 230, 120));
    if (encima) g.texto_sombra("New mail", static_cast<float>(X), static_cast<float>(Y + H + 4), clave_orden(CAPA_UI_TEXTO, 41),
                               ui::COLOR_TEXTO);
    if (encima && e.clic) abrir_bandeja(a, 0);
}

void dibujar_correo(App& a) {
    dibujar_sobre(a);
    Correo& c = a.correo;
    if (!c.abierto) return;
    if (!a.cfg.ui_simple && a.g->img(IMG_PAPEL).valida()) return draw_original_mail(a);
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    const int x = x0(a), y = y0(a);
    // The original paper (or a box, with the simple UI or if it is missing).
    // 原版纸张（或一个框，简单 UI 或缺失时）。
    const RegionAtlas& papel = g.img(IMG_PAPEL);
    const bool simple = a.cfg.ui_simple || !papel.valida();
    const u64 kt = clave_orden(CAPA_UI_TEXTO, 72), kf = clave_orden(CAPA_UI, simple ? 3 : 0);  // over the box (2)
    // 在框之上（2）。
    if (simple) {
        ui::recuadro(g, x, y, ANCHO, ALTO, 235);
        TINTA = ui::COLOR_TEXTO, TINTA_SUAVE = rgba(170, 160, 140), TINTA_VIVA = rgba(255, 220, 130);
    } else {
        g.gpu().dibujar(papel, x, y, kf);
        TINTA = rgba(60, 38, 20), TINTA_SUAVE = rgba(120, 95, 65), TINTA_VIVA = rgba(150, 40, 20);
    }
    // The buttons: the original image or a text one.
    // 按钮：原版图像或文本按钮。
    auto boton = [&](u32 img, std::string_view t, int bx, int by) {
        return simple ? ui::boton_texto(g, e, t, bx, by, 64, 20) : ui::boton(g, e, img, bx, by);
    };
    g.texto("Mail", static_cast<float>(x + 20), static_cast<float>(y + 22), kt, TINTA);
    char txt[200];

    if (c.escribiendo) {
        g.texto(c.al_clan ? "To the pledge: 1000 adena each" : "To a character: 50 adena", static_cast<float>(x + 20),
                static_cast<float>(y + 40), kt, TINTA_SUAVE);
        const char* rotulos[3] = {c.al_clan ? "Pledge" : "To", "Subject", "Text"};
        std::string* campos[3] = {&c.destino, &c.asunto, &c.cuerpo};
        const size_t maximos[3] = {16, 40, 400};
        for (int i = 0; i < 3; ++i) {
            const int fy = y + 62 + i * 26;
            g.texto(rotulos[i], static_cast<float>(x + 20), static_cast<float>(fy + 3), kt, TINTA);
            if (e.clic && ui::sobre(e, x + 72, fy, ANCHO - 92, 18)) c.foco = i;
            g.gpu().rectangulo(x + 72, fy, ANCHO - 92, 18, kf + 1, simple ? rgba(40, 32, 25, 255) : rgba(70, 50, 30, 210));
            ui::caja_texto(g, e, *campos[i], x + 75, fy + 2, ANCHO - 98, c.foco == i, false, maximos[i]);
        }
        if (e.tab) c.foco = (c.foco + 1) % 3;
        texto_ajustado(g, c.cuerpo, x + 20, y + 144, ANCHO - 40, kt, TINTA, 9);
        if (vinculo(g, e, c.al_clan ? "To a character instead" : "To the pledge instead", x + 20, y + ALTO - 70, kt, false))
            c.al_clan = !c.al_clan;
        const int by = y + ALTO - 50;
        if (!c.destino.empty() && !c.asunto.empty() && boton(IMG_SEND_OLD, "Send", x + 30, by)) {
            enviar(a, cmd::escribir_correo(a.op, c.al_clan, sin_espacios(c.destino), sin_espacios(c.asunto), sin_espacios(c.cuerpo)));
            c.escribiendo = false;
            c.asunto.clear();
            c.cuerpo.clear();
        }
        if (boton(IMG_CANCEL, "Cancel", x + ANCHO - 94, by) || e.escape) {
            c.escribiendo = false;
            e.escape = false;
        }
        e.ntexto = 0;
        e.enter = false;
        return;
    }

    // Close (or return to the list, reading a letter) and the mailboxes.
    // 关闭（或阅读信件时返回列表）和邮箱。
    if (simple) g.texto("[x]", static_cast<float>(x + ANCHO - 26), static_cast<float>(y + 6), kt, TINTA);
    if ((simple ? e.clic && ui::sobre(e, x + ANCHO - 28, y + 2, 26, 20) : ui::boton(g, e, IMG_CERRAR, x + ANCHO - 34, y + 16)) ||
        e.escape) {
        if (c.leyendo) c.leyendo = 0;
        else c.abierto = false;
        e.escape = false;
        return;
    }
    for (u8 b = 0; b < 3; ++b)
        if (vinculo(g, e, BANDEJAS[b], x + 70 + b * 50, y + 22, kt, c.bandeja == b)) abrir_bandeja(a, b);

    if (c.leyendo) {
        const auto it = std::find_if(c.cartas.begin(), c.cartas.end(), [&](const Carta& m) { return m.id == c.leyendo; });
        if (it != c.cartas.end()) {
            std::snprintf(txt, sizeof txt, "%s %s", it->enviada ? "To" : "From", it->otro.c_str());
            g.texto(txt, static_cast<float>(x + 20), static_cast<float>(y + 48), kt, TINTA_SUAVE);
            texto_ajustado(g, it->asunto, x + 20, y + 64, ANCHO - 40, kt, TINTA, 2);
        }
        texto_ajustado(g, c.texto, x + 20, y + 98, ANCHO - 40, kt, TINTA, 12);
        if (boton(IMG_DELETE, "Delete", x + 22, y + ALTO - 48)) enviar(a, cmd::correo(a.op, static_cast<u8>(0x30 + c.bandeja), c.leyendo));
        if (c.bandeja == 0 && vinculo(g, e, "Keep", x + ANCHO - 70, y + ALTO - 42, kt, false))
            enviar(a, cmd::correo(a.op, 0x40, c.leyendo));
        return;
    }

    if (c.cartas.empty()) g.texto("No mail.", static_cast<float>(x + 20), static_cast<float>(y + 50), kt, TINTA_SUAVE);
    for (size_t i = 0; i < c.cartas.size() && i < 10; ++i) {
        const Carta& m = c.cartas[i];
        const int fy = y + 46 + static_cast<int>(i) * FILA;
        const bool encima = ui::sobre(e, x + 16, fy, ANCHO - 32, FILA - 2);
        if (encima) g.gpu().rectangulo(x + 16, fy, ANCHO - 32, FILA - 2, kf + 1, simple ? rgba(60, 50, 35, 230) : rgba(150, 110, 60, 90));
        if (m.leida && !simple) g.gpu().dibujar(g.img(IMG_LEIDA), x + ANCHO - 30, fy + 2, kf + 2);
        g.texto(m.asunto, static_cast<float>(x + 20), static_cast<float>(fy + 2), kt, m.leida ? TINTA_SUAVE : TINTA);
        const std::time_t f = static_cast<std::time_t>(m.fecha);
        char fecha[32] = "";
        if (const std::tm* tm = std::localtime(&f)) std::strftime(fecha, sizeof fecha, "%m-%d %H:%M", tm);
        std::snprintf(txt, sizeof txt, "%s %s  %s", m.enviada ? "to" : "from", m.otro.c_str(), fecha);
        g.texto(txt, static_cast<float>(x + 20), static_cast<float>(fy + 13), kt, TINTA_SUAVE);
        if (encima && e.clic) enviar(a, cmd::correo(a.op, static_cast<u8>(0x10 + c.bandeja), m.id));
    }
    if (boton(IMG_WRITE, "Write", x + 22, y + ALTO - 46)) {
        c.escribiendo = true;
        c.foco = c.destino.empty() ? 0 : 1;
    }
}

}  // namespace lin
