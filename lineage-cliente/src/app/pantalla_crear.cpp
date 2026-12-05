// Deliverable 2: character creation. Images and positions from l1j-client's drawmode/draw_new_char.cpp;
// rules from C_CreateChar.java (L1J-JP): each stat between the class base and
// class base + bonus, and the sum of the six must be 75. With the simple UI (F2), the same in
// text boxes.
// 交付物 2：创建角色。图像与位置来自 l1j-client 的 drawmode/draw_new_char.cpp；
// 规则来自 C_CreateChar.java（L1J-JP）：每个属性介于职业基础值与
// 职业基础值 + 加成之间，且六个属性之和必须为 75。使用简单 UI（F2）时，在
// 文本框中实现相同内容。
#include "app/app.h"
#include "i18n/textos.h"

namespace lin
{

    namespace
    {

        // Stat order in the packet: str, dex, con, wis, cha, int.
        // 包中的属性顺序：力量、敏捷、体质、智慧、魅力、智力。
        constexpr u8 BASE[7][6] = {
            {13, 10, 10, 11, 13, 10}, // prince
            // 王子
            {16, 12, 14, 9, 12, 8}, // knight
            // 骑士
            {11, 12, 12, 12, 9, 12}, // elf
            // 精灵
            {8, 7, 12, 12, 8, 12}, // mage
            // 法师
            {12, 15, 8, 10, 9, 11}, // dark elf
            // 黑暗精灵
            {13, 11, 14, 12, 8, 11}, // dragon knight
            // 龙骑士
            {11, 10, 12, 12, 8, 12}, // illusionist
            // 幻术师
        };
        constexpr int BONUS[7] = {8, 4, 7, 16, 10, 6, 10};
        constexpr int TOTAL_STATS = 75;
        // Absolute max per stat and class (server's maxFixedStats; game standard, equal across
        // versions). Order Str, Dex, Con, Wis, Cha, Int, like BASE.
        // 每个属性和职业的绝对上限（服务器的 maxFixedStats；游戏标准，各
        // 版本相同）。顺序为力量、敏捷、体质、智慧、魅力、智力，与 BASE 相同。
        constexpr u8 MAX[7][6] = {
            {20, 18, 18, 18, 18, 18}, // prince
            // 王子
            {20, 16, 18, 13, 16, 12}, // knight
            // 骑士
            {18, 18, 18, 18, 16, 18}, // elf
            // 精灵
            {20, 18, 18, 18, 18, 18}, // mage
            // 法师
            {18, 18, 18, 18, 18, 18}, // dark elf
            // 黑暗精灵
            {19, 16, 18, 17, 14, 17}, // dragon knight
            // 龙骑士
            {19, 16, 18, 18, 18, 18}, // illusionist
            // 幻术师
        };
        // Points that can be added to a stat: the class's floating points, without passing the absolute max.
        // 可加到某属性的点数：职业的浮动点数，不超过绝对上限。
        inline int tope_extra(int clase, int i) { return std::min<int>(BONUS[clase], MAX[clase][i] - BASE[clase][i]); }

        constexpr u32 IMG_CLASE[7] = {1753, 1755, 1757, 1759, 1761, 1749, 1751};
        constexpr int POS_CLASE[7][2] = {{332, 11}, {542, 11}, {332, 67}, {542, 67}, {332, 118}, {542, 118}, {332, 166}};
        // Preview animation per class × 2 + sex (the same as in selection).
        // 每个职业 × 2 + 性别的预览动画（与选择界面相同）。
        constexpr u16 PREVIA[14][2] = {{714, 86}, {629, 82}, {378, 71}, {315, 60}, {245, 67}, {166, 76}, {531, 95}, {452, 76}, {90, 73}, {25, 62}, {841, 65}, {908, 58}, {969, 68}, {1039, 87}};
        constexpr int POS_STAT[6][2] = {{406, 317}, {406, 332}, {406, 347}, {525, 317}, {525, 332}, {525, 347}};
        constexpr int POS_BAJAR[6][2] = {{424, 317}, {424, 332}, {424, 347}, {498, 317}, {498, 332}, {498, 347}};

        int puntos_libres(const App &a)
        {
            int usados = 0;
            for (int i = 0; i < 6; ++i)
                usados += a.extra[i];
            int base = 0;
            for (int i = 0; i < 6; ++i)
                base += BASE[a.clase_nueva][i];
            return TOTAL_STATS - base - usados;
        }

        const char *motivo_crear(int c)
        {
            switch (c)
            {
            case 6:
                return tr(Tx::CREAR_ERR_NOMBRE_EXISTE);
            case 9:
                return tr(Tx::CREAR_ERR_NOMBRE_INVALIDO);
            case 21:
                return tr(Tx::CREAR_ERR_REPARTO);
            default:
                return tr(Tx::CREAR_ERR_GENERICO);
            }
        }

        // Image radio: N normal, N+1 marked (sdl_check_button).
        // 图像单选按钮：N 为普通，N+1 为选中（sdl_check_button）。
        bool radio(Graficos &g, const EntradaFrame &e, u32 n, int x, int y, bool marcado)
        {
            RegionAtlas r = g.img(marcado ? n + 1 : n);
            if (!r.valida())
                r = g.img(n);
            g.gpu().dibujar(r, x, y, clave_orden(CAPA_UI, 1));
            return r.valida() && e.clic && ui::sobre(e, x + r.ox, y + r.oy, r.w, r.h);
        }

        void elegir_clase(App &a, int c)
        {
            a.clase_nueva = c;
            std::memset(a.extra, 0, sizeof a.extra);
            a.t_anim = a.entrada.ahora_ms;
        }

        void elegir_sexo(App &a, int s)
        {
            a.sexo_nuevo = s;
            a.t_anim = a.entrada.ahora_ms;
        }

        void bajar_stat(App &a, int i)
        {
            if (a.extra[i] > 0)
                --a.extra[i];
        }

        void subir_stat(App &a, int i)
        {
            if (puntos_libres(a) > 0 && a.extra[i] < tope_extra(a.clase_nueva, i))
                ++a.extra[i];
        }

        // Original screen (draw_new_char.cpp). Same as crear_simple.
        // 原版界面（draw_new_char.cpp）。与 crear_simple 相同。
        bool crear_original(App &a, bool &volver)
        {
            Graficos &g = *a.g;
            Gpu &gpu = g.gpu();
            const EntradaFrame &e = a.entrada;
            gpu.dibujar(g.img(824), 0, 0, clave_orden(CAPA_FONDO, 0));
            for (int c = 0; c < 7; ++c)
            {
                if (radio(g, e, IMG_CLASE[c], POS_CLASE[c][0], POS_CLASE[c][1], a.clase_nueva == c))
                    elegir_clase(a, c);
            }
            if (radio(g, e, 306, 348, 248, a.sexo_nuevo == 0))
                elegir_sexo(a, 0);
            if (radio(g, e, 304, 533, 248, a.sexo_nuevo == 1))
                elegir_sexo(a, 1);

            const u16 *prev = PREVIA[a.clase_nueva * 2 + a.sexo_nuevo];
            gpu.dibujar(g.png(prev[0] + static_cast<u32>(((e.ahora_ms - a.t_anim) / 67) % prev[1])), 410, 0, clave_orden(CAPA_UI, 0));

            // Stats with down (556) and up (554) buttons.
            // 带下降（556）和上升（554）按钮的属性。
            char t[16];
            for (int i = 0; i < 6; ++i)
            {
                int base = BASE[a.clase_nueva][i];
                if (ui::boton(g, e, 556, POS_BAJAR[i][0], POS_BAJAR[i][1]))
                    bajar_stat(a, i);
                if (ui::boton(g, e, 554, POS_BAJAR[i][0] + 11, POS_BAJAR[i][1]))
                    subir_stat(a, i);
                std::snprintf(t, sizeof t, "%2d", base + a.extra[i]);
                g.texto(t, POS_STAT[i][0], POS_STAT[i][1], clave_orden(CAPA_UI_TEXTO, 0), rgba(255, 255, 254));
            }
            std::snprintf(t, sizeof t, "%2d", puntos_libres(a));
            g.texto(t, 468, 334, clave_orden(CAPA_UI_TEXTO, 0), rgba(255, 255, 254));

            ui::caja_texto(g, e, a.nombre_nuevo, 440, 381, 120, true, false, 16);
            if (!a.aviso.empty())
                g.texto_sombra(a.aviso, 332, 460, clave_orden(CAPA_UI_TEXTO, 0), rgba(255, 120, 100));

            volver = ui::boton(g, e, 827, 476, 430);
            return ui::boton(g, e, 825, 476, 403);
        }

        // Simple UI: class and sex on the left; attributes, name and the animation on the right.
        // Returns true if creation was requested, and in `volver` if canceled.
        // 简单 UI：左侧为职业和性别；右侧为属性、名称和动画。
        // 若请求创建则返回 true，若取消则在 `volver` 中体现。
        bool crear_simple(App &a, bool &volver)
        {
            Graficos &g = *a.g;
            const EntradaFrame &e = a.entrada;
            const u64 kt = clave_orden(CAPA_UI_TEXTO, 0);
            const u32 tenue = rgba(170, 160, 140);
            char t[32];
            g.gpu().rectangulo(0, 0, g.gpu().ancho(), g.gpu().alto(), clave_orden(CAPA_FONDO, 0), ui::COLOR_FONDO_SIMPLE);
            g.texto(tr(Tx::CREAR_TITULO), 20, 18, kt, ui::COLOR_TITULO);

            ui::recuadro(g, 20, 38, 180, 384);
            g.texto(tr(Tx::CREAR_CLASE), 32, 48, kt, ui::COLOR_TITULO);
            for (int c = 0; c < 7; ++c)
            {
                const int y = 66 + c * 26;
                const bool encima = ui::sobre(e, 26, y, 168, 22);
                if (c == a.clase_nueva || encima)
                    g.gpu().rectangulo(26, y, 168, 22, clave_orden(CAPA_UI, 3), c == a.clase_nueva ? rgba(90, 70, 40, 230) : rgba(50, 40, 28, 230));
                g.texto(nombre_clase(c), 36, y + 5, kt, c == a.clase_nueva ? ui::COLOR_TEXTO : tenue);
                if (encima && e.clic)
                    elegir_clase(a, c);
            }
            g.texto(tr(Tx::CREAR_SEXO), 32, 262, kt, ui::COLOR_TITULO);
            const char *sexos[2] = {tr(Tx::CREAR_HOMBRE), tr(Tx::CREAR_MUJER)};
            for (int s = 0; s < 2; ++s)
            {
                const int y = 280 + s * 26;
                const bool encima = ui::sobre(e, 26, y, 168, 22);
                if (s == a.sexo_nuevo || encima)
                    g.gpu().rectangulo(26, y, 168, 22, clave_orden(CAPA_UI, 3), s == a.sexo_nuevo ? rgba(90, 70, 40, 230) : rgba(50, 40, 28, 230));
                g.texto(sexos[s], 36, y + 5, kt, s == a.sexo_nuevo ? ui::COLOR_TEXTO : tenue);
                if (encima && e.clic)
                    elegir_sexo(a, s);
            }

            ui::recuadro(g, 214, 38, 406, 384);
            const u16 *prev = PREVIA[a.clase_nueva * 2 + a.sexo_nuevo];
            g.gpu().dibujar(g.png(prev[0] + static_cast<u32>(((e.ahora_ms - a.t_anim) / 67) % prev[1])), 450, 30, clave_orden(CAPA_UI, 4));

            // Attributes in packet order: str, dex, con, wis, cha, int.
            // 按包顺序的属性：力量、敏捷、体质、智慧、魅力、智力。
            const char *nombres[6] = {"STR", "DEX", "CON", "WIS", "CHA", "INT"};
            g.texto(tr(Tx::CREAR_ATRIBUTOS), 228, 48, kt, ui::COLOR_TITULO);
            for (int i = 0; i < 6; ++i)
            {
                const int y = 70 + i * 28;
                g.texto(nombres[i], 232, y + 4, kt, tenue);
                if (ui::boton_texto(g, e, "-", 280, y, 22, 20))
                    bajar_stat(a, i);
                std::snprintf(t, sizeof t, "%2d", BASE[a.clase_nueva][i] + a.extra[i]);
                g.texto(t, 312, y + 4, kt, a.extra[i] ? rgba(255, 230, 150) : ui::COLOR_TEXTO);
                if (ui::boton_texto(g, e, "+", 336, y, 22, 20))
                    subir_stat(a, i);
            }
            std::snprintf(t, sizeof t, tr(Tx::CREAR_PUNTOS_LIBRES), puntos_libres(a));
            g.texto(t, 232, 244, kt, puntos_libres(a) ? rgba(255, 230, 150) : tenue);

            g.texto(tr(Tx::CREAR_NOMBRE), 232, 300, kt, ui::COLOR_TITULO);
            ui::campo(g, e, a.nombre_nuevo, 280, 300, 150, true, false, 16);
            if (!a.aviso.empty())
                g.texto(a.aviso, 232, 334, kt, rgba(255, 120, 100));
            g.texto(tr(Tx::UI_F2_ORIGINAL), 20, 449, kt, rgba(120, 110, 90));

            volver = ui::boton_texto(g, e, tr(Tx::UI_VOLVER), 528, 444, 92, 22);
            return ui::boton_texto(g, e, tr(Tx::CREAR_CREAR), 428, 444, 92, 22);
        }

    } // namespace

    void frame_crear(App &a)
    {
        const EntradaFrame &e = a.entrada;
        bool volver = false;
        bool aceptar = a.cfg.ui_simple ? crear_simple(a, volver) : crear_original(a, volver);
        aceptar |= e.enter;
        volver |= e.escape;

        if (aceptar)
        {
            if (puntos_libres(a) != 0)
            {
                a.aviso = tr(Tx::CREAR_FALTA_PUNTOS);
            }
            else if (a.nombre_nuevo.empty())
            {
                a.aviso = tr(Tx::CREAR_FALTA_NOMBRE);
            }
            else
            {
                u8 stats[6];
                for (int i = 0; i < 6; ++i)
                    stats[i] = static_cast<u8>(BASE[a.clase_nueva][i] + a.extra[i]);
                enviar(a, cmd::crear_personaje(a.op, a.nombre_nuevo, static_cast<u8>(a.clase_nueva),
                                               static_cast<u8>(a.sexo_nuevo), stats));
                a.aviso.clear();
            }
        }
        if (volver)
        {
            a.aviso.clear();
            cambiar_pantalla(a, Pantalla::PERSONAJES);
        }

        // Creation result (S_CharCreateStatus); success arrives as PERSONAJE_NUEVO.
        // 创建结果（S_CharCreateStatus）；成功以 PERSONAJE_NUEVO 到达。
        for (const Evento &ev : a.eventos)
            if (ev.tipo == Ev::RESULTADO_CREAR && ev.v[0] != 2)
                a.aviso = motivo_crear(ev.v[0]);
    }

    // Create without going through the screen (live control): the class, the free points allocated in order
    // and the request to the server. The result arrives as on the screen (PERSONAJE_NUEVO or RESULTADO_CREAR).
    // 不经过界面创建（实时控制）：职业、按顺序分配的自由点数
    // 以及向服务器的请求。结果与界面上一样到达（PERSONAJE_NUEVO 或 RESULTADO_CREAR）。
    void crear_personaje_rapido(App &a, std::string_view nombre, int clase)
    {
        a.nombre_nuevo = nombre;
        a.clase_nueva = std::clamp(clase, 0, 6);
        for (int i = 0; i < 6; ++i)
            a.extra[i] = 0;
        for (int i = 0; i < 6 && puntos_libres(a) > 0; ++i)
            while (puntos_libres(a) > 0 && a.extra[i] < tope_extra(a.clase_nueva, i))
                ++a.extra[i];
        u8 stats[6];
        for (int i = 0; i < 6; ++i)
            stats[i] = static_cast<u8>(BASE[a.clase_nueva][i] + a.extra[i]);
        enviar(a, cmd::crear_personaje(a.op, a.nombre_nuevo, static_cast<u8>(a.clase_nueva), static_cast<u8>(a.sexo_nuevo), stats));
    }

    const u8 *stats_base_clase(int clase) { return BASE[std::clamp(clase, 0, 6)]; }
    int bonus_clase(int clase) { return BONUS[std::clamp(clase, 0, 6)]; }

} // namespace lin
