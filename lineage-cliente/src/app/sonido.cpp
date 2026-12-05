// Deliverable 10: per-zone music, ambient sounds and animation sounds.
//  - Music: the login one (music.def "Login") outside the game; inside, the one of the zone where the
//    character is (recomputed every half second), and "Death" while dead.
//  - Ambient: the zone's MAIN_SOUND on loop and, from each ONE_SOUND group, one random sound
//    every so often (between half and one and a half times the group interval). Day or
//    night according to game time (S_GameTime; night outside 6:00–17:59, like L1GameTime).
//  - Animations: sprite-table frames with a sound ("[n" or "<n") play when they start
//    being drawn; quieter the farther from the character (nothing at 20 cells).
// 交付物 10：分区音乐、环境音和动画音效。
//  - 音乐：游戏外为登录音乐（music.def “Login”）；游戏内为角色所在
//    区域的音乐（每半秒重算），死亡期间为 “Death”。
//  - 环境：循环播放该区域的 MAIN_SOUND，并且每个 ONE_SOUND 组每隔一段时间
//    随机播放一个声音（在组间隔的一半到一倍半之间）。根据游戏时间区分白天或
//    夜晚（S_GameTime；6:00–17:59 之外为夜晚，与 L1GameTime 一致）。
//  - 动画：精灵表中带声音的帧（“[n”或“<n”）在开始
//    绘制时播放；离角色越远音量越低（20 格处无声）。
#include <cstdlib>
#include "app/app.h"

namespace lin {

namespace {

constexpr i32 SONIDO_AGUA = 330;  // the underwater ambient (0x14a in the original client)
// 水下环境音（原版客户端中的 0x14a）。

constexpr u64 MS_ZONA = 500;
constexpr double CELDAS_SILENCIO = 20;
// The hidden valley of this version (2005) is a copy of map 69, which is the one named by
// music.def and envsound.def.
// 该版本（2005）的隐藏山谷是地图 69 的副本，而 music.def 和
// envsound.def 命名的正是后者。
MapId mapa_de_sonido(MapId m) { return m == 2005 ? 69 : m; }

u64 al_azar(u64 intervalo_ms) { return intervalo_ms / 2 + static_cast<u64>(std::rand()) % (intervalo_ms + 1); }

}  // namespace

void cargar_sonidos(App& a) {
    a.rec.texto("music.def", a.texto_music_def);
    a.rec.texto("envsound.def", a.texto_envsound_def);
    a.sonidos.cargar({reinterpret_cast<const char*>(a.texto_music_def.data()), a.texto_music_def.size()},
                     {reinterpret_cast<const char*>(a.texto_envsound_def.data()), a.texto_envsound_def.size()});
    if (a.sonidos.musica.empty()) LIN_LOG("Aviso: no se encontró music.def (música por zona)");
    if (!a.audio.abrir(a.cfg.carpeta_juego, a.cfg.carpetas_extra)) LIN_LOG("Aviso: sin audio");
    aplicar_volumenes(a);
}

void aplicar_volumenes(App& a) {
    if (a.mudo) a.audio.volumenes(0, 0);
    else a.audio.volumenes(a.cfg.volumen_musica, a.cfg.volumen_efectos);
}

namespace {
constexpr u64 MS_COMBATE = 15000;  // 0x3a98: combat music lasts this long after the last fight event
// 0x3a98：战斗音乐在最后一次战斗事件后持续这么久。

bool combate_activado(const App& a) { return !(a.cfg.opciones_orig & (1 << OPC_COMBATMUSIC)); }  // bit set = off (0x7030f0)
// 置位 = 关闭（0x7030f0）。
bool suena_pista_combate(const App& a) {
    const i32 n = a.audio.musica_actual();
    return n >= 0 && (n == a.sonidos.musica_caza || n == a.sonidos.musica_pk);
}
}  // namespace

// 0x4c53a0: each fight event (the player attacks or casts at `target`, or something attacks the player)
// renews the combat timer. Against a character the PK track plays ("PlayrtKilling"), otherwise the
// hunting one; if one is already playing nothing is restarted.
// 0x4c53a0：每个战斗事件（玩家攻击或对 `target` 施法，或有东西攻击玩家）
// 都会重置战斗计时。对角色播放 PK 曲目（“PlayrtKilling”），否则播放
// 狩猎曲目；若已有曲目在播放，则不重启任何内容。
void combate_musica(App& a, Slot objetivo, u64 ahora) {
    a.t_combate = ahora;
    if (!combate_activado(a) || a.pantalla != Pantalla::JUEGO || suena_pista_combate(a)) return;
    const bool pj = objetivo != SIN_SLOT && tipo_objeto(a, objetivo) == TIPO_PERSONAJE;
    const i32 pista = pj ? a.sonidos.musica_pk : a.sonidos.musica_caza;
    if (pista < 0) return;
    a.pista_combate = pista;
    a.audio.musica(pista, 0, ahora);
}

void actualizar_sonido(App& a, u64 ahora) {
    if (a.pantalla == Pantalla::LOGIN || a.pantalla == Pantalla::PERSONAJES || a.pantalla == Pantalla::CREAR) {
        a.audio.musica(a.sonidos.musica_login, 0, ahora);
        a.audio.ambiente(-1);
        a.ambiente = nullptr;
        a.ambiente_agua = false;  // otherwise, on returning underwater the change would not be noticed and it would not play
        // 否则，回到水下时不会察觉变化，也就不会播放。
    } else if (a.pantalla == Pantalla::JUEGO && ahora >= a.t_zona_sonido + MS_ZONA) {
        a.t_zona_sonido = ahora;
        const TablaObjetos& o = a.mundo.objetos;
        Slot yo = o.buscar(a.mundo.jugador.id);
        if (yo != SIN_SLOT) {
            const MapId mapa = mapa_de_sonido(a.mundo.mapa);
            const i32 x = o.col<O_X>()[yo], y = o.col<O_Y>()[yo];
            if (o.col<O_ESTADO>()[yo] == ESTADO_MUERTO && a.sonidos.musica_muerte >= 0) {
                a.audio.musica(a.sonidos.musica_muerte, 0, ahora);
            } else if (a.t_combate && ahora < a.t_combate + MS_COMBATE && combate_activado(a) && suena_pista_combate(a)) {
                // Fighting: the combat track continues until 15 s after the last event (or until the option is turned off).
                // 战斗中：战斗曲目持续到最后一次事件后 15 秒（或直到该选项被关闭）。
            } else if (const ZonaMusica* z = a.sonidos.musica_en(mapa, x, y)) {
                // Back to the zone music: a combat track first fades out (0x479ed0).
                // 回到区域音乐：战斗曲目先淡出（0x479ed0）。
                if (suena_pista_combate(a)) a.audio.musica_fundido(z->musica, z->intervalo_s, ahora);
                else a.audio.musica(z->musica, z->intervalo_s, ahora);
            } else if (suena_pista_combate(a)) {
                a.audio.musica_fundido(-1, 0, ahora);
            } else {
                a.audio.musica(-1, 0, ahora);
            }
            // Underwater the water loops (sound 330, from sub_4891e0) instead of the zone ambient.
            // 水下循环播放水声（声音 330，来自 sub_4891e0），而非区域环境音。
            const u32 hora = static_cast<u32>(hora_de_juego(a)) % 86400 / 3600;
            const bool agua = a.mundo.submarino;
            const AmbienteZona* amb = agua ? nullptr : a.sonidos.ambiente_en(mapa, x, y, hora < 6 || hora >= 18);
            if (amb != a.ambiente || agua != a.ambiente_agua) {
                a.ambiente = amb;
                a.ambiente_agua = agua;
                a.audio.ambiente(agua ? SONIDO_AGUA : amb ? amb->principal : -1);
                for (u32 i = 0; amb && i < amb->n_grupos && i < 8; ++i) {
                    const GrupoSonido& g = a.sonidos.grupos[a.sonidos.grupos_ambiente[amb->primer_grupo + i]];
                    a.proximo_ambiente[i] = ahora + al_azar(g.intervalo_s * 1000ull);
                }
            }
        }
    }
    // Loose ambient sounds.
    // 零散的环境音。
    if (a.pantalla == Pantalla::JUEGO && a.ambiente) {
        for (u32 i = 0; i < a.ambiente->n_grupos && i < 8; ++i) {
            if (ahora < a.proximo_ambiente[i]) continue;
            const GrupoSonido& g = a.sonidos.grupos[a.sonidos.grupos_ambiente[a.ambiente->primer_grupo + i]];
            if (g.cantidad) a.audio.efecto(a.sonidos.ids_grupos[g.primero + static_cast<u32>(std::rand()) % g.cantidad], 0.6f, ahora);
            a.proximo_ambiente[i] = ahora + al_azar(std::max<u64>(g.intervalo_s, 5) * 1000ull);
        }
    }
    a.audio.actualizar(ahora);
}

void sonido_de_frame(App& a, u32& ultimo, const FrameAccion& f, double x, double y, u64 ahora, bool sonar_primero, u8 dir) {
    const u32 indice = static_cast<u32>(&f - &a.sprites.frame(0)) + 1;
    if (indice == ultimo) return;
    const bool primero = ultimo == 0 && !sonar_primero;
    ultimo = indice;
    if (primero) return;
    // Suffix "]N" (the mole raises earth as it advances): graphic N is born in the object's cell. The
    // effects themselves (sonar_primero) do not chain others.
    // 后缀 “]N”（鼹鼠前进时扬起泥土）：图形 N 生成于对象所在格。效果
    // 本身（sonar_primero）不会再链接其他效果。
    if (f.efecto && !sonar_primero) {
        EfectoVisual ef;
        ef.gfx = f.efecto;
        ef.dir = dir;
        ef.x0 = ef.x1 = x;
        ef.y0 = ef.y1 = y;
        ef.inicio = ahora;
        agregar_efecto(a.mundo, ef);
    }
    if (f.n_sonidos == 0) return;
    // Up to 3 ids per frame: one is chosen at random each time the frame is shown.
    // 每帧最多 3 个 id：每次显示该帧时随机选择一个。
    const u32 k = f.n_sonidos > 1 ? static_cast<u32>(std::rand()) % f.n_sonidos : 0;
    const i32 id = k == 0 ? f.sonido : f.sonido_mas[k - 1];
    if (id < 0) return;
    const u8 modo = f.modo_sonido[k];
    double d = 0;
    const TablaObjetos& o = a.mundo.objetos;
    if (Slot yo = o.buscar(a.mundo.jugador.id); yo != SIN_SLOT)
        d = std::max(std::abs(x - o.col<O_X>()[yo]), std::abs(y - o.col<O_Y>()[yo]));
    const float ganancia = static_cast<float>(1.0 - d / CELDAS_SILENCIO);
    a.audio.efecto(static_cast<u32>(id), ganancia, ahora, modo == SONIDO_SOLAPA, modo == SONIDO_UNICO);
}

}  // namespace lin
