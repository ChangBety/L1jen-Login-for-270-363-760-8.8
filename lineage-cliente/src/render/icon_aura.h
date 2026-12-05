// Blessing aura for inventory icons, as the original client builds it (S3EP1 FUN_00445ac0 at 0x445ac0).
//
// The original lightens 1/3 toward white (x' = (2x + 255) / 3) each screen pixel under the opaque icon silhouette
// dilated 2 px, and again under the 1 px dilation. The 1 px dilation pixels are lightened this way
// twice, i.e. a white layer with alpha 1 - (2/3)^2 = 5/9; the 2 px ring once (alpha 1/3). The
// aura is that layer precomputed as an image (white, with those alphas), drawn once with Mezcla::SILUETA.
// Dilation = the silhouette shifted (+-d, 0) and (0, +-d), unioned with itself.
#pragma once
#include "recursos/imagen.h"

namespace lin {

constexpr int AURA_PAD = 4;  // the aura image is 2 px larger than the icon on each side

// Builds the aura (w + 4) x (h + 4) for `icon` (the icon stays at (2, 2)).
// `scale` > 1: HD icon (scale texels per logical pixel); the padding and dilation radii scale with it.
void build_bless_aura(const ImagenRGBA& icon, ImagenRGBA& aura, int scale = 1);
// Replaces `img` (w x h) with an image of (2w + 4) x (h + 4): the icon at (0, 0) and its aura at (w, 0).
void agregar_aura(ImagenRGBA& img, int scale = 1);

}  // namespace lin
