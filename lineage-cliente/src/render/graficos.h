// Graphics cache: game resource -> atlas region. Decodes the first time it is
// requested and also remembers failures (invalid region) so they are not retried every frame.
//
// Tiles and sprite frames wait for their .til or .spr to be in memory (Precarga): until
// then they return an empty region, without remembering it, and are drawn one or two frames later.
// Interface images, icons and glyphs are read on the spot (there are few of them and they belong to the
// fixed screens).
#pragma once
#include <deque>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>
#include "core/mapa_hash.h"
#include "recursos/fuente.h"
#include "recursos/hd_pack.h"
#include "recursos/pak.h"
#include "recursos/precarga.h"
#include "recursos/sprites.h"
#include "recursos/tabla_sprites.h"
#include "recursos/tiles.h"
#include "render/gpu.h"

namespace lin {

class Graficos {
public:
    Graficos(Gpu& gpu, const Recursos& rec, const FuenteBitmap& fuente) : gpu_(gpu), rec_(rec), fuente_(fuente) {}

    // Interface image N: "Ne.img", "N.img" (with its own transparent color).
    const RegionAtlas& img(u32 n);
    // World map image n (original decode, no HD) cropped at (px, py) to the first `mw` × `mh` pixels
    // and multiplied by `alfa` (mw*mh bytes, the "0.alp" mask: soft edges). One cached region: it is
    // rebuilt (reusing the buffers) only when n or the crop position changes.
    const RegionAtlas& img_base(u32 n);  // img(n) only from the base Sprite.pak (resting buttons of the bottom strip)
    const RegionAtlas& img_mascara(u32 n, int px, int py, const u8* alfa, int mw, int mh);
    // Image N.png (screens, character selection animations).
    const RegionAtlas& png(u32 n);
    // PNG outside the game (own logo), with its alpha. Empty region if it could not be read.
    const RegionAtlas& png_archivo(const std::string& ruta);
    // Half ground tile: .s32 value (game << 8 | tile) and which half.
    const RegionAtlas& medio_tile(u32 valor, bool derecha);
    // Translucent tile (shadow; see tiles.h). `pendiente`: its .til is not in memory yet.
    bool tile_translucido(u32 valor, bool& pendiente);
    ModoMezcla tile_modo(u32 valor, bool& pendiente);
    // Already-composed sprite frame: file "<gfx>-<sub>.spr", frame.
    const RegionAtlas& frame_sprite(GfxId gfx_archivos, u16 sub, u16 frame);
    // The loaded .spr (cached); nullptr if missing or still loading (`pendiente`). Its parts give the draw order.
    const ArchivoSpr* archivo_spr(GfxId gfx, u16 sub, bool& pendiente);
    // The region returned because the data is not here yet (loading, or the atlas had no
    // room this frame): it is not a failure, it is requested again next frame. Compare the address:
    // pass it the returned reference, not a copy.
    bool pendiente(const RegionAtlas& r) const { return &r == &pendiente_; }
    const RegionAtlas& glifo(u32 g);
    // Inventory icon N.tbt (N = item inventory gfx).
    const RegionAtlas& icono(u32 n);
    // Clan emblem (S_Emblem: 16 × 12 pixels RGB555); empty region if it has not arrived yet.
    const RegionAtlas& emblema(u32 clan);
    void poner_emblema(u32 clan, Bytes datos, u32 ahora_ms);
    // Emblem cache file like the original's Emblem.dat (0x424640 / 0x424870): u32 0x200 (capacity), u32 count,
    // count × {u32 clan, u32 data offset, u32 time} sorted by clan, count × 384 bytes RGB555. At most 512 clans;
    // when the cache is full the oldest is replaced. Written only when something changed.
    void emblemas_cargar(const std::string& ruta);
    bool emblemas_guardar(const std::string& ruta);
    // checkbmp preview: a 16 × 12 RGB555 image shown with emblema(CLAN_VISTA); never cached or saved to disk.
    static constexpr u32 CLAN_VISTA = 0xFFFFFFFFu;
    void poner_emblema_vista(Bytes datos);
    bool emblemas_sucios() const { return emblemas_sucios_; }
    void emblemas_vaciar();

    // CP949 text with the original font; returns the width in pixels.
    // HD text: glyph as a field (recursos/fuente_hd.h), cached apart from the pixel glyph. Invalid region if blank.
    const RegionAtlas& glifo_hd(u32 g);
    // True when text drawn with this order key goes through the HD pass (CAPA_EFECTOS and above, HD active and available).
    bool texto_hd_para(u64 clave_orden) const;
    // HD field for a glyph given as a 1-bit mask (`filas` rows of `ancho` bits, bit 0 = leftmost, one byte per row);
    // `id` must be unique per glyph. Used by the HUD digit font, which is not in the font files.
    const RegionAtlas& glifo_hd_mascara(u32 id, int ancho, int filas, const u8* bits);
    int texto(std::string_view t, float x, float y, u64 clave, u32 color = BLANCO);
    // Text scaled by `escala` from the glyph cell (used by the login fields, whose slots are larger
    // than the default 14px UI cell). Returns the scaled width in pixels.
    // 按 `escala` 放大字形单元绘制文字（登录输入框槽位比默认 14px 单元大）。返回缩放后的像素宽。
    int texto_escalado(std::string_view t, float x, float y, u64 clave, u32 color, float escala);
    // Text of the original interface HTML pages: proportional face, no shadow or outline.
    int texto_html(std::string_view t, float x, float y, u64 clave, u32 color = BLANCO, bool negrita = false);
    // Text with a 1 px black shadow (like names over characters).
    int texto_sombra(std::string_view t, float x, float y, u64 clave, u32 color = BLANCO);
    // The same with integer or mixed coordinates (the interface works in integer pixels): they are converted
    // to float here rather than with a static_cast on every call. Templates, not int overloads, so that
    // a call with a float and an int is not ambiguous.
    template <class X, class Y>
        requires std::is_arithmetic_v<X> && std::is_arithmetic_v<Y>
    int texto(std::string_view t, X x, Y y, u64 clave, u32 color = BLANCO) {
        return texto(t, static_cast<float>(x), static_cast<float>(y), clave, color);
    }
    template <class X, class Y>
        requires std::is_arithmetic_v<X> && std::is_arithmetic_v<Y>
    int texto_sombra(std::string_view t, X x, Y y, u64 clave, u32 color = BLANCO) {
        return texto_sombra(t, static_cast<float>(x), static_cast<float>(y), clave, color);
    }

    // eng.fnt text with the 1 px outline in 4 directions, 0x4334f0 (color `color`, outline `contorno`, black 0x5004f0 by default).
    int texto_contorno(std::string_view t, float x, float y, u64 clave, u32 color = BLANCO, u32 contorno = 0xFF000000u);

    // Name label in the original client's world: 1 px black outline; with `nivel` != 0 first a black halo of about 8×14 and
    // then `nivel` as a 1 px color outline (monster level range, 0x433a90 + 0x4334f0); the fill keeps `color`.
    int texto_nombre(std::string_view t, float x, float y, u64 clave, u32 color, u32 nivel = 0);

    // Enables the HD interface pack in `dir` (img()/icono() prefer its images). false (HD stays off) if it cannot be read.
    bool abrir_hd(const std::string& dir) { return hd_abierto_ = hd_.abrir(dir); }
    bool hd_activo() const { return hd_abierto_; }

    Gpu& gpu() { return gpu_; }
    // At the start of each frame: whatever the precache finished fetching, and forget the atlas page
    // that was emptied at the end of the previous frame (EmpaquetadoAtlas::fin_de_frame).
    void nuevo_frame() {
        precarga_.actualizar();
        if (int p = gpu_.tomar_pagina_reemplazada(); p >= 0) olvidar_pagina(static_cast<u16>(p));
    }
    u32 precargas_en_curso() const { return precarga_.en_curso(); }
    // Measurement: decode time and new graphics since the last call.
    double tomar_ms_decodificacion() { double v = ms_decodificacion_; ms_decodificacion_ = 0; return v; }
    u32 tomar_decodificados() { u32 v = decodificados_; decodificados_ = 0; return v; }

private:
    enum Tipo : u64 { T_IMG = 1, T_PNG, T_TILE, T_SPR, T_GLIFO, T_ICONO, T_EMBLEMA, T_ARCHIVO, T_MAPA };
    static u64 clave(Tipo t, u64 v) { return (static_cast<u64>(t) << 56) | v; }
    enum class Carga { OK, FALLO, PENDIENTE };
    // Look up k; if absent, decode into tmp_ with `decodificar` (returns Carga) and upload it to the atlas.
    template <class F>
    const RegionAtlas& cargar(u64 k, F&& decodificar);
    const RegionAtlas& guardar(u64 k, bool ok);
    void olvidar(u32 casillero);
    void olvidar_pagina(u16 pagina);
    const RegionAtlas* buscar(u64 k) const;
    // nullptr if it does not exist or is not in memory yet (`pendiente`).
    const JuegoTiles* juego_tiles(u32 n, bool& pendiente);

    Gpu& gpu_;
    const Recursos& rec_;
    const FuenteBitmap& fuente_;
    MapaHash indice_{4096};
    // deque: growing does not move the regions, so references already returned stay valid
    // (text drawn after requesting an icon may add glyphs in the same frame).
    std::deque<RegionAtlas> regiones_;
    RegionAtlas pendiente_;  // empty region returned while something is pending (not stored)
    std::vector<u64> claves_;   // key of each region (to forget them)
    std::vector<u32> libres_;   // forgotten regions, reused
    MapaHash indice_tiles_, indice_spr_;
    MapaHash datos_emblema_{64};  // clan -> offset in emblemas_
    std::vector<u8> emblemas_;    // the RGB555 S_Emblem bytes of each clan
    std::vector<u32> emblema_clan_, emblema_t_;  // per slot (offset / 384): clan and entry time
    bool emblemas_sucios_ = false;
    u8 emblema_vista_[384] = {};
    std::vector<JuegoTiles> juegos_;
    std::vector<ArchivoSpr> sprs_;
    Precarga precarga_;
    ImagenRGBA tmp_;
    ImagenRGBA mapa_src_;  // img_mascara: the decoded image, kept while the same one is requested
    u32 mapa_src_n_ = 0;
    u64 mapa_clave_ = 0;   // key of the cached mask crop (0 = none)
    HdPack hd_;
    bool hd_abierto_ = false;
    u32 escala_tmp_ = 1;  // texels per logical pixel of what tmp_ holds (HD_SCALE for HD pack images)
    u16 aura_w_ = 0;  // icon width while tmp_ holds icon + aura (see RegionAtlas::aura_dx)
    std::vector<GlifoTexto> glifos_tmp_;
    double ms_decodificacion_ = 0;

    u32 decodificados_ = 0;
};

}  // namespace lin
