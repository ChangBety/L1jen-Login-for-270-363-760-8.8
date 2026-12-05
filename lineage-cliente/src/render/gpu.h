// 2D renderer on SDL_GPU.
//
// - All images live in an atlas: a texture array of 2048×2048 RGBA8 pages. When
//   they fill up, the least recently used page is replaced (see atlas.h).
// - Each frame builds a command list (48-byte instances + u64 order key), sorted with a stable
//   radix sort and drawn in ONE instanced call: since all pages are in the same texture array, the
//   batch does not need splitting by texture.
// - Coordinates are logical. Outside the game the logical size is the original's (640×480);
//   in game it is "expandable": window / scale, so a larger window or lower zoom
//   shows more map (minimum 640×480). It draws into a texture of logical size × scale:
//   with "nearest" sampling the art pixels stay crisp, and fractional positions
//   (camera) move in 1/scale logical-pixel steps, smooth even on Retina.
#pragma once
#include "render/vista.h"
#include <SDL3/SDL.h>
#include <string>
#include <string_view>
#include <vector>
#include "recursos/imagen.h"
#include "render/atlas.h"

namespace lin {

struct Instancia {
    float x, y, w, h;
    float u0, v0, u1, v1;
    u32 pagina;
    u32 color;  // multiplicative RGBA8 (0xAABBGGRR)
    u32 mezcla; // Mezcla
    u32 relleno;
};
static_assert(sizeof(Instancia) == 48, "must match the shader struct");

// Normal (covers by alpha) or additive (adds its light to the background: spell effects).
// SILUETA: ignores the texture color, uses the tint color with the texture alpha (bit 1); the additive
// variant adds that flat color to the background.
// PANTALLA: screen blend, dst' = src + dst * (1 - src) per channel (the original client's buff icons);
// drawn in a second call after the normal ones of the same pass.
// GRIS (bit 5): the texture luminance times the tint, for the monochrome icons of the original's bottom strip.
// TEXTO_HD (bit 6): HD text glyph (the atlas region is a field, recursos/fuente_hd.h). It is skipped by the passes before the filter
// and drawn by Gpu::pase_texto after the upscale filter, at output resolution.
enum class Mezcla : u32 { NORMAL = 0, ADITIVA = 1, SILUETA = 2, SILUETA_ADITIVA = 3, PANTALLA = 8, GRIS = 32, MULTIPLICAR = 128, TEXTO_HD = 64 };

// Draw layers (high byte of the order key). CAPA_VENTANAS is not used directly: it is where
// Gpu::nivel_ventana puts what is drawn in CAPA_UI and CAPA_UI_TEXTO while a window is being
// drawn. CAPA_ARRASTRE: what is dragged with the mouse, on top of everything.
enum Capa : u8 {
    CAPA_FONDO = 0, CAPA_SUELO = 1, CAPA_MUNDO = 2, CAPA_EFECTOS = 3, CAPA_UI = 4, CAPA_UI_TEXTO = 5,
    CAPA_VENTANAS = 6, CAPA_ARRASTRE = 7,
};

inline u64 clave_orden(Capa capa, u32 profundidad) { return (static_cast<u64>(capa) << 56) | (static_cast<u64>(profundidad) << 24); }

constexpr u32 BLANCO = 0xFFFFFFFFu;
constexpr u32 rgba(u8 r, u8 g, u8 b, u8 a = 255) { return r | (g << 8) | (b << 16) | (static_cast<u32>(a) << 24); }

constexpr int TAM_PAGINA = 2048;
constexpr int PAGINAS_ATLAS = 8;           // 8 × 16 MB; LIN_ATLAS_PAGINAS and LIN_ATLAS_TAM shrink the atlas to test replacement
// 6 MB of buffer. A large view (5K at ×1 zoom) already needs ~55 000 ground instances alone, plus rain.
constexpr u32 MAX_INSTANCIAS = 1u << 17;
// Per-layer caps, because overflow is discarded and the ground is sent first: the
// background and ground may take up to MAX − 2 × RESERVA, objects, characters and effects up to
// MAX − RESERVA, and the interface the rest. So in a huge view edge ground is lost, not characters
// or the interface.
constexpr u32 RESERVA_CAPAS = 1u << 14;
constexpr u32 TAM_SUBIDA_ATLAS = 32u << 20; // maximum new pixels per frame

// Final presentation filter (settings.ini "escalado"): integer = nearest-neighbor blit, the rest are a full-screen pass.
enum class Escalado : int { ENTERO = 0, XBR = 1, FSR = 2, CRT = 3, ANIME4K = 4 };
inline constexpr int N_ESCALADOS = 5;
inline const char* nombre_escalado(Escalado e) {
    constexpr const char* n[N_ESCALADOS] = {"entero", "xbr", "fsr", "crt", "anime4k"};
    return n[static_cast<int>(e)];
}
inline Escalado escalado_desde(std::string_view s) {
    for (int i = 0; i < N_ESCALADOS; ++i)
        if (s == nombre_escalado(static_cast<Escalado>(i))) return static_cast<Escalado>(i);
    return Escalado::ENTERO;
}

class Gpu {
public:
    // minimum logical width/height (the original's).
    bool iniciar(SDL_Window* ventana, int ancho_logico, int alto_logico);
    // At the start of each frame: sets scale and logical size from the window. `zoom` is the
    // desired scale (real pixels per logical pixel; 0 = the largest that fits, like the original).
    // Without `ampliable`, the logical size is the minimum and the image stays centered.
    // `franja`: logical pixels reserved at the top (the window bar); the content goes below.
    // `solo_mundo`: zoom changes only the world (layers below CAPA_UI); the interface keeps the
    // larger scale. The world still draws in its logical coordinates (see zoom_mundo).
    void ajustar_vista(bool ampliable, int zoom, int franja = 0, bool solo_mundo = false, bool nativo = false);
    // Largest scale at which the minimum size fits in the current window.
    int escala_maxima(int franja = 0) const;
    // Fixed view (default): the logical grid is constant (640 x (480 + franja)) and scales inside the
    // window preserving aspect ratio. Otherwise (wide view) the grid grows with the window.
    void fijar_vista_fija(bool fija) { vista_fija_ = fija; }
    bool vista_fija() const { return vista_fija_; }
    void cerrar();

    // Reserves room in the atlas and enqueues the upload. false if there is no room this frame.
    // `escala_hd` > 1: img holds escala_hd texels per logical pixel (HD pack); the region keeps the logical size.
    bool subir(const ImagenRGBA& img, RegionAtlas& salida, u32 escala_hd = 1);
    // false if the image is larger than an atlas page: it would never fit.
    bool cabe_en_atlas(const ImagenRGBA& img) const { return empaquetado_.cabe(img.ancho, img.alto); }
    // Atlas page emptied by the last subir, or -1: its regions are no longer valid.
    int tomar_pagina_reemplazada() { return empaquetado_.tomar_reemplazada(); }

    void dibujar(const RegionAtlas& r, int x, int y, u64 clave, u32 color = BLANCO);
    // Same as dibujar, at a fractional logical position (world with smooth camera).
    void dibujar_en(const RegionAtlas& r, float x, float y, u64 clave, u32 color = BLANCO, Mezcla mezcla = Mezcla::NORMAL);
    void dibujar_escalado(const RegionAtlas& r, float x, float y, float w, float h, u64 clave, u32 color = BLANCO,
                          Mezcla mezcla = Mezcla::NORMAL);
    void rectangulo(int x, int y, int w, int h, u64 clave, u32 color, Mezcla mezcla = Mezcla::NORMAL);
    // This frame, what falls below CAPA_EFECTOS (world, not interface) is multiplied by
    // `tinte`, by `brillo` (bw × bh cells, each cell × cell logical pixels, 255 = no change) and,
    // if provided, by the color of each view row (`filas`, n_filas RGBA colors covering
    // the view height top to bottom; nullptr = white). For tint only: 1 × 1 brightness and one
    // cell larger than the view. Applies to the current frame.
    // Prepares the brightness texture for bw × bh cells, so it is not allocated during a frame.
    void reservar_brillo(int bw, int bh) { asegurar_luz(bw, bh); }
    void multiplicar_mundo(const u8* brillo, int bw, int bh, int celda, u32 tinte, const u32* filas = nullptr,
                           int n_filas = 0);
    // This frame, the world is rewritten: `fase_ola` >= 0 shifts it by columns (wave underwater;
    // phase 0..99) and `modo_vision` transforms it (1 elf, 2 dark elf; 0 none).
    // `fase_borracho` >= 0 sways the world by rows (drunk, S_Liquor 1; phase 0..99).
    void reemplazar_mundo(int fase_ola, int modo_vision, int fase_borracho = -1);
    // While a window is drawn (level 1..30 bottom to top; 0 = none): what goes
    // in CAPA_UI and CAPA_UI_TEXTO draws in CAPA_VENTANAS, all together at that level. So one
    // window fully covers those below, its text included.
    void nivel_ventana(u32 nivel) { nivel_ventana_ = nivel; }
    u32 nivel_ventana() const { return nivel_ventana_; }

    // Sorts the frame list (presentar does it if not called earlier; separated to measure it
    // apart from the vsync wait).
    void preparar_frame();
    // Sorts if needed, uploads and presents the frame. If a capture was requested, saves the logical image.
    void presentar();
    void pedir_captura(const std::string& ruta_bmp) { ruta_captura_ = ruta_bmp; }
    // Saves the final image (after the upscale filter, at the window grid resolution) as BMP.
    void pedir_captura_final(const std::string& ruta_bmp) { ruta_final_ = ruta_bmp; }
    void fijar_escalado(Escalado e) { escalado_ = e; }
    // HD text (settings.ini "texto_hd"): glyphs drawn after the upscale filter at output resolution. Works with SPIR-V and MSL
    // (fs_texto in both) and turns off while a logical capture is pending, so
    // `captura` still shows the text.
    void fijar_texto_hd(bool si) { texto_hd_ = si; }
    bool texto_hd() const { return texto_hd_ && pipe_texto_ && pipe_comp_[0] && ruta_captura_.empty(); }

    // Window (pixels) -> logical coordinates.
    void a_logico(float wx, float wy, int& lx, int& ly) const;
    // Window (pixels) -> grid, without subtracting the content origin.
    void a_grilla(float wx, float wy, int& gx, int& gy) const;
    // The grid covers the window. The content (ancho() × alto()) is shifted by the origin;
    // what falls outside the content (the bar) draws in negative content coordinates.
    int grid_ancho() const { return grid_w_; }
    int grid_alto() const { return grid_h_; }
    int origen_x() const { return origen_x_; }
    int origen_y() const { return origen_y_; }

    int ancho() const { return ancho_; }
    // Real pixels per logical pixel (the last frame's). To round the camera to 1/scale.
    int escala() const { return escala_; }
    // Scene pixels (destino_) per logical pixel: the scale, or 1 with an upscale filter (the filter does the scaling).
    int escala_escena() const { return escalado_ != Escalado::ENTERO ? 1 : escala_; }
    // Real pixels per world logical pixel, and the world relative to the interface (escala_mundo /
    // escala, <= 1): a world point (x, y) appears at (x, y) × zoom_mundo in the interface, so the
    // visible world measures ancho() / zoom_mundo() × alto() / zoom_mundo().
    int escala_mundo() const { return escala_mundo_; }
    float zoom_mundo() const { return static_cast<float>(escala_mundo_) / static_cast<float>(escala_); }
    // While active, what draws in the world layers already comes in interface coordinates
    // (texts over characters): the world zoom is not applied to it.
    void sin_zoom_mundo(bool v) { sin_zoom_mundo_ = v; }
    bool sin_zoom_mundo() const { return sin_zoom_mundo_; }
    int alto() const { return alto_; }
    u32 llamadas_ultimo_frame() const { return llamadas_; }
    u32 instancias_ultimo_frame() const { return instancias_previas_; }
    // GPU time per frame (command submitted -> finished), for `perf on`. While active, the frame
    // waits for the GPU: it measures, but does not let CPU and GPU work in parallel.
    void medir_gpu(bool si) { medir_gpu_ = si; }
    double tomar_ms_gpu() { const double v = cuadros_gpu_ ? ms_gpu_ / cuadros_gpu_ : 0; ms_gpu_ = 0; cuadros_gpu_ = 0; return v; }
    u32 paginas_usadas() const { return empaquetado_.paginas_usadas(); }
    u32 reemplazos_atlas() const { return empaquetado_.reemplazos(); }

private:
    struct SubidaPendiente {
        RegionAtlas r;
        u32 offset;  // in the upload buffer
    };
    bool crear_pipeline();
    bool crear_destino();
    void blit_vista(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* src, SDL_GPUTexture* dst);
    // Anime4K CNN x2 (S): 6 passes, the intermediates are created lazily on first use and when the grid changes.
    bool crear_anime4k();
    SDL_GPUTexture* pase_anime4k(SDL_GPUCommandBuffer* cmd);  // destino_ -> salida_; nullptr if impossible
    // Clears the frame's draw list and effects (whether or not it was presented).
    void terminar_frame(u32 instancias_dibujadas);
    bool asegurar_luz(int bw, int bh);
    void ordenar();
    // Downloads `tex` (destination_ size) and saves it as BMP; `logica` leaves one pixel per logical pixel.
    SDL_GPUCommandBuffer* guardar_captura(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* tex, int w, int h, std::string& ruta, bool logica);

    SDL_Window* ventana_ = nullptr;
    SDL_GPUDevice* dev_ = nullptr;
    bool medir_gpu_ = false;
    double ms_gpu_ = 0;
    u32 cuadros_gpu_ = 0;
    bool mailbox_ = false;          // MAILBOX presentation mode: paced by pace_frame()
    Uint64 next_frame_ns_ = 0;
    void pace_frame();
    bool usar_dxil_ = false;   // Windows (D3D12): DXIL compiled from shaders/*.hlsl (cmake/shaders.cmake)
    bool usar_spirv_ = false;  // Vulkan (Linux): SPIR-V shaders from render/shaders
    SDL_GPUGraphicsPipeline* pipeline_ = nullptr;
    SDL_GPUGraphicsPipeline* pipeline_pantalla_ = nullptr;  // same shaders, screen blend factors
    SDL_GPUGraphicsPipeline* pipeline_mult_ = nullptr;      // multiply blend (dst * src), see sprite shaders
    u32 n_mult_ = 0;                                        // multiply instances enqueued this frame
    u32 n_pantalla_ = 0;                                    // screen-blend instances enqueued this frame
    SDL_GPUGraphicsPipeline* pipeline_brillo_ = nullptr;
    // HD text pass: the sorted instances from the first text one draw into `capa_texto_` (color + coverage) with
    // pipe_texto_ (text sums, the other non-additive instances attenuate by alpha), then pipe_comp_ puts
    // the layer over the destination: [0] for R8G8B8A8 textures, [1] for the swapchain format.
    SDL_GPUGraphicsPipeline* pipe_texto_ = nullptr;
    SDL_GPUGraphicsPipeline* pipe_comp_[2] = {};
    SDL_GPUTexture* capa_texto_ = nullptr;  // RGBA8: premultiplied text colour
    SDL_GPUTexture* capa_cob_ = nullptr;    // R8: text coverage
    int capa_w_ = 0, capa_h_ = 0;
    bool texto_hd_ = false;
    u32 primer_texto_ = 0;  // index of the first TEXTO_HD instance in the sorted list (== n if none)
    void crear_pipelines_texto(SDL_GPUGraphicsPipelineCreateInfo pi, SDL_GPUShader* fs_texto);
    // Draws HD text over `destino` (`w` x `h`); `rect`: where the logical grid lands (nullptr = whole).
    void pase_texto(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* destino, int w, int h, int formato, const RectVista* rect);
    SDL_GPUGraphicsPipeline* pipeline_esc_[N_ESCALADOS] = {};  // [0] unused (nearest blit)
    Escalado escalado_ = Escalado::ENTERO;
    // Anime4K: conv1..conv4, depth-to-space, resample. a4k_a_/a4k_b_ alternate at logical grid size
    // (RGBA16F); a4k_x2_ is the 2x image (only when integer scale is not 2).
    static constexpr int A4K_PASES = 6;
    SDL_GPUGraphicsPipeline* a4k_pipe_[A4K_PASES] = {};
    SDL_GPUTexture* a4k_a_ = nullptr;
    SDL_GPUTexture* a4k_b_ = nullptr;
    SDL_GPUTexture* a4k_x2_ = nullptr;
    SDL_GPUSampler* a4k_lineal_ = nullptr;
    int a4k_w_ = 0, a4k_h_ = 0;
    std::string ruta_final_;
    SDL_GPUGraphicsPipeline* pipeline_mundo_ = nullptr;   // world replacement (wave, vision)
    SDL_GPUTexture* copia_ = nullptr;                      // copy of destino_ to read when replacing
    // With an upscale filter the scene (destino_, copia_) goes to the logical grid and the filter writes here, at grid × scale.
    SDL_GPUTexture* salida_ = nullptr;
    int salida_tw_ = 0, salida_th_ = 0;   // size salida_ was created with
    SDL_GPUTexture* filas_tex_ = nullptr;                  // color per row (1 × LUZ_TAM RGBA)
    SDL_GPUTransferBuffer* subida_filas_ = nullptr;
    std::vector<u32> brillo_filas_;
    bool reemplazo_activo_ = false;
    int reemplazo_fase_ = -1, reemplazo_modo_ = 0, reemplazo_fase_b_ = -1;
    SDL_GPUTexture* luz_ = nullptr;             // world brightness (R8); grows with the view
    SDL_GPUTransferBuffer* subida_luz_ = nullptr;
    std::vector<u8> brillo_buf_;                // frame copy, allocated at init
    bool brillo_activo_ = false;
    int luz_w_ = 0, luz_h_ = 0;                 // luz_ size
    int brillo_w_ = 0, brillo_h_ = 0, brillo_celda_ = 1;
    u32 brillo_tinte_ = 0xFFFFFFFFu;
    u32 n_mundo_ = 0;                           // CAPA_FONDO..CAPA_MUNDO instances (list prefix)
    SDL_GPUTexture* atlas_ = nullptr;
    SDL_GPUTexture* destino_ = nullptr;  // logical resolution
    SDL_GPUSampler* muestreo_lineal_ = nullptr;
    SDL_GPUSampler* muestreo_ = nullptr;
    SDL_GPUBuffer* instancias_gpu_ = nullptr;
    SDL_GPUTransferBuffer* subida_inst_ = nullptr;
    SDL_GPUTransferBuffer* subida_atlas_ = nullptr;
    int ancho_ = 0, alto_ = 0;            // current frame logical size
    int grid_w_ = 0, grid_h_ = 0;         // window grid (logical pixels, >= content)
    int origen_x_ = 0, origen_y_ = 0;     // where the content starts inside the grid
    int ancho_min_ = 0, alto_min_ = 0;
    int escala_ = 1;
    bool vista_fija_ = true;
    bool llenar_ = false;  // pantallas fuera del juego: el bloque de 640×480 se estira a toda la ventana
    RectVista rect_{0, 0, 1, 1};          // fixed view: where the grid lands in the window (pixels)
    int ventana_pw_ = 1, ventana_ph_ = 1;
    int escala_mundo_ = 1;
    bool sin_zoom_mundo_ = false;
    int destino_w_ = 0, destino_h_ = 0;   // actual destino_ size (the scene)
    int salida_w_ = 0, salida_h_ = 0;     // final image size: grid × scale

    EmpaquetadoAtlas empaquetado_{TAM_PAGINA, PAGINAS_ATLAS};
    u64 frame_ = 1;
    std::vector<SubidaPendiente> pendientes_;
    std::vector<u8> staging_atlas_;
    bool atlas_lleno_avisado_ = false;
    u64 proximo_aviso_instancias_ = 0;  // frame from which the full-list warning repeats

    // Frame draw list.
    std::vector<Instancia> inst_;
    std::vector<u64> claves_;
    u32 nivel_ventana_ = 0;
    std::vector<u32> orden_, orden_tmp_;
    std::vector<Instancia> inst_ordenadas_;
    u32 llamadas_ = 0, instancias_previas_ = 0;
    RegionAtlas blanco_;

    std::string ruta_captura_;
    bool preparado_ = false;
};

}  // namespace lin
