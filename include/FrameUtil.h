/*
 * Split, SplitIntoRgbPlanes and MapAdafruitIndex were derived from DMDExt:
 * https://github.com/freezy/dmd-extensions/blob/master/LibDmd/Common/FrameUtil.cs
 * Their author, freezy, allows the use of the code he wrote in dmd-extensions in
 * GPL-licensed projects: https://github.com/freezy/dmd-extensions/issues/580
 *
 * Some were extracted from libzedmd:
 * https://github.com/PPUC/libzedmd
 */

#pragma once

#define FRAMEUTIL_VERSION_MAJOR 0  // X Digits
#define FRAMEUTIL_VERSION_MINOR 3  // Max 2 Digits
#define FRAMEUTIL_VERSION_PATCH 0  // Max 2 Digits

#define _FRAMEUTIL_STR(x) #x
#define FRAMEUTIL_STR(x) _FRAMEUTIL_STR(x)

#define FRAMEUTIL_VERSION                \
  FRAMEUTIL_STR(FRAMEUTIL_VERSION_MAJOR) \
  "." FRAMEUTIL_STR(FRAMEUTIL_VERSION_MINOR) "." FRAMEUTIL_STR(FRAMEUTIL_VERSION_PATCH)
#define FRAMEUTIL_MINOR_VERSION FRAMEUTIL_STR(FRAMEUTIL_VERSION_MAJOR) "." FRAMEUTIL_STR(FRAMEUTIL_VERSION_MINOR)

#include <cstdint>
#include <cstring>
#include <type_traits>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace FrameUtil
{


enum class ColorMatrix
{
  Rgb,
  Rbg
};

/**
 * Algorithm used to scale a frame up by an integer factor.
 *
 * This is the shared contract between the libraries in the PPUC stack. libserum
 * persists the selected value in the cROMc header and exposes it through
 * Serum_GetScalingAlgorithm(); libdmdutil reads it from there, so that in-frame
 * scaling (during colorization) and display scaling (fitting the finished frame
 * to the panel) always agree.
 *
 * Scale2x is value 0 on purpose: it is the default everything falls back to
 * when nothing has been selected, which matches the look the stack has always
 * produced for upscaled frames. Line doubling is an explicit opt-out for
 * authors who want the raw blocky look.
 *
 * The numeric values are part of the persisted cROMc format and of the libserum
 * C API (SERUM_SCALING_*). Never renumber them; new algorithms append.
 *
 * CONSTRAINT ON NEW ALGORITHMS: every algorithm here must be *selection-based*,
 * i.e. each destination pixel must be one of the source pixels, so that
 * SelectUpscaled2xSourceIndex() below can express it. libserum relies on that
 * to carry per-pixel colour-rotation state through the upscale. An
 * interpolating scaler (hq2x, xBR, bilinear) blends colours and produces pixels
 * no rotation entry covers; adding one would break carried rotations and force
 * libserum to re-composite on every rotation tick. If such an algorithm is ever
 * wanted, add it deliberately and fix the consumers first.
 */
enum class ScalingAlgorithm : uint8_t
{
  // Scale2x / AdvMAME2x edge-preserving pixel-art upscaling. The default.
  Scale2x = 0,
  // Replicate every source pixel into an NxN block.
  LineDoubling = 1,
  // Scale2x that never drops a pixel the source lit.
  //
  // Reference Scale2x rounds a convex corner by replacing the centre with a
  // neighbour; where that neighbour is empty the source pixel is simply lost.
  // DMD text is often five pixels tall, where a glyph is almost nothing but
  // corners, and that erosion eats letters -- S, R and C worst, to the point of
  // being unreadable. This variant keeps the centre in exactly that case, so
  // the result is the union of Scale2x and line doubling: the additive
  // smoothing of diagonals is unchanged, nothing is ever removed.
  //
  // Measured over two full colorizations it changes 0.4-0.6% of pixels on
  // artwork, where it is invisible, and is the difference between legible and
  // unreadable on small text. It costs 12-33% more than plain Scale2x.
  Scale2xPreserve = 2,
};

class Helper
{
 public:
  static int MapAdafruitIndex(int x, int y, int width, int height, int numLogicalRows);
  static void ConvertToRgb24(uint8_t* pFrameRgb24, uint8_t* pFrame, int size, uint8_t* pPalette);
  static void Split(uint8_t* pPlanes, uint16_t width, uint16_t height, uint8_t bitlen, uint8_t* pFrame);
  static void SplitIntoRgbPlanes(const uint16_t* rgb565, int rgb565Size, int width, int numLogicalRows, uint8_t* dest,
                                 ColorMatrix colorMatrix = ColorMatrix::Rgb);
  static float CalcBrightness(float x);
  static void ScaleDownIndexed(uint8_t* pDestFrame, const uint16_t destWidth, const uint8_t destHeight,
                               const uint8_t* pSrcFrame, const uint16_t srcWidth, const uint8_t srcHeight);
  static void ScaleDownPUP(uint8_t* pDestFrame, const uint16_t destWidth, const uint8_t destHeight,
                           const uint8_t* pSrcFrame, const uint16_t srcWidth, const uint8_t srcHeight);
  static void ScaleDown(uint8_t* pDestFrame, const uint16_t destWidth, const uint8_t destHeight,
                        const uint8_t* pSrcFrame, const uint16_t srcWidth, const uint8_t srcHeight, uint8_t bits);
  static void ScaleUpIndexed(uint8_t* pDestFrame, const uint8_t* pSrcFrame, const uint16_t srcWidth,
                             const uint8_t srcHeight);
  static void ScaleUp(uint8_t* pDestFrame, const uint8_t* pSrcFrame, const uint16_t srcWidth, const uint8_t srcHeight,
                      uint8_t bits);
  static void CenterIndexed(uint8_t* pDestFrame, const uint16_t destWidth, const uint8_t destHeight,
                            const uint8_t* pSrcFrame, const uint16_t srcWidth, const uint8_t srcHeight);
  static void Scale2XIndexed(uint8_t* pDestFrame, const uint8_t* pSrcFrame, uint16_t srcWidth, uint16_t srcHeight);
  static void ScaleDoubleIndexed(uint8_t* pDestFrame, const uint8_t* pSrcFrame, uint16_t srcWidth, uint16_t srcHeight);
  static void ScaleDouble(uint8_t* pDestFrame, const uint8_t* pSrcFrame, uint16_t srcWidth, uint16_t srcHeight,
                          uint8_t bits);

  // Whole-frame 2x upscale dispatched on the shared algorithm selector. These
  // are the canonical entry points: pick one of these rather than calling a
  // specific algorithm directly, so a new algorithm only has to be added here.
  static void ScaleUpBy(ScalingAlgorithm algorithm, uint8_t* pDestFrame, const uint8_t* pSrcFrame, uint16_t srcWidth,
                        uint16_t srcHeight, uint8_t bits);
  static void ScaleUpIndexedBy(ScalingAlgorithm algorithm, uint8_t* pDestFrame, const uint8_t* pSrcFrame,
                               uint16_t srcWidth, uint16_t srcHeight);

  /**
   * Returned by SelectUpscaled2xSourceIndex() when the selected source lies
   * outside the frame. Such a destination pixel is black; there is no index to
   * read parallel planes from.
   */
  static constexpr uint32_t kUpscaleSourceOutside = 0xFFFFFFFFu;

  /**
   * Per-pixel form of the 2x upscalers, expressed as a source *selection*.
   *
   * Returns the index into pSrcFrame that the whole-frame upscalers would take
   * the value at (destX,destY) from. Scale2x never invents a pixel: every
   * destination pixel is one of the center pixel or its four direct neighbors,
   * so the operation can be expressed as picking a source coordinate.
   *
   * That matters for callers that keep several parallel planes describing the
   * same pixels. Upscaling each plane by value independently would be wrong as
   * soon as the algorithm picks a neighbor; upscaling the *selection* once and
   * copying every plane from the chosen index keeps them consistent.
   *
   * libserum relies on this to carry, alongside each colour it composites, that
   * pixel's colour-rotation entry and its "modified during rotation" flag. That
   * is what lets it rotate the finished high-resolution frame directly instead
   * of re-upscaling on every rotation tick, and it is only sound because the
   * comparison key is the *pre-rotation* colour: the selected source index is
   * therefore invariant under rotation, so rotate-then-upscale and
   * upscale-then-rotate agree. See the constraint on ScalingAlgorithm above.
   *
   * Outside the frame is BLACK, not a copy of the edge pixel. This matters:
   * clamping an out-of-bounds neighbor to the center makes content touching an
   * edge see its own colour "beyond" it -- a false edge that trips the rounding
   * branch and shaves pixels off. Scores drawn on row 0 of a DMD lost the tops
   * of 8, S, 0, 9 and 3 for exactly this reason, and only there, because the
   * same glyphs were intact lower down the frame. Treating outside as black
   * makes the two out-of-frame neighbors compare equal, so the guard fires and
   * the center is kept.
   *
   * Because outside is a real value, the selection can land on it. That is
   * returned as kUpscaleSourceOutside rather than an index: the destination
   * pixel is genuinely outside the frame and its value is black. Callers that
   * index parallel planes with the result MUST test for it. ScaleUp() and
   * Scale2XIndexed() apply the same rule, and all three still agree exactly.
   *
   * Note this form is inherently 2x only. Scale4x is Scale2x applied twice and
   * needs the intermediate frame, so a 4x addition belongs on the whole-frame
   * API above, not here.
   */
  template <typename T>
  static inline uint32_t SelectUpscaled2xSourceIndex(const T* pSrcFrame, uint32_t srcWidth, uint32_t srcHeight,
                                                     uint32_t destX, uint32_t destY, ScalingAlgorithm algorithm)
  {
    const uint32_t sx = destX >> 1;
    const uint32_t sy = destY >> 1;
    const uint32_t center = sy * srcWidth + sx;
    if (algorithm == ScalingAlgorithm::LineDoubling) return center;
    const bool nonEroding = (algorithm == ScalingAlgorithm::Scale2xPreserve);

    const bool hasAbove = sy > 0;
    const bool hasBelow = sy + 1 < srcHeight;
    const bool hasLeft = sx > 0;
    const bool hasRight = sx + 1 < srcWidth;

    const T outside = T();
    const T b = hasAbove ? pSrcFrame[center - srcWidth] : outside;
    const T h = hasBelow ? pSrcFrame[center + srcWidth] : outside;
    const T d = hasLeft ? pSrcFrame[center - 1] : outside;
    const T f = hasRight ? pSrcFrame[center + 1] : outside;
    if (b == h || d == f) return center;

    const uint32_t left = hasLeft ? center - 1 : kUpscaleSourceOutside;
    const uint32_t right = hasRight ? center + 1 : kUpscaleSourceOutside;

    uint32_t chosen;
    if (destY & 1)
      chosen = (destX & 1) ? ((h == f) ? right : center) : ((d == h) ? left : center);
    else
      chosen = (destX & 1) ? ((b == f) ? right : center) : ((d == b) ? left : center);

    // Scale2xPreserve: never round a lit centre away into emptiness.
    if (nonEroding && chosen != center && !(pSrcFrame[center] == outside))
    {
      const bool chosenEmpty =
          (chosen == kUpscaleSourceOutside) || (pSrcFrame[chosen] == outside);
      if (chosenEmpty) return center;
    }
    return chosen;
  }

  /**
   * Whole-frame form of SelectUpscaled2xSourceIndex().
   *
   * Fills pDestIndices, one entry per destination pixel of a 2x upscale, with
   * the source index that the per-pixel form would return -- including
   * kUpscaleSourceOutside where it lands outside the frame. Results are
   * identical; only the cost differs.
   *
   * Callers that need the source index rather than just the colour (to consult
   * a coverage mask, or to carry a parallel plane such as a dyna-layer map or
   * rotation entries through the upscale) would otherwise call the per-pixel
   * form once per destination pixel. That is 16384 calls for a 128x32 frame,
   * each re-deriving the same neighbourhood and re-checking the same bounds:
   * 23.9 us against 1.4 us for the whole-frame colour scaler on a Cortex-A53.
   * Hoisting the row pointers and splitting the border off lets the interior
   * run flat, which is most of that back.
   */
  template <typename T>
  static void SelectUpscaled2xSourceIndices(uint32_t* __restrict pDestIndices, const T* __restrict pSrcFrame,
                                            uint32_t srcWidth, uint32_t srcHeight, ScalingAlgorithm algorithm)
  {
    const uint32_t destWidth = srcWidth * 2;
    if (algorithm == ScalingAlgorithm::LineDoubling)
    {
      for (uint32_t sy = 0; sy < srcHeight; ++sy)
      {
        uint32_t* o0 = pDestIndices + (size_t)(sy * 2) * destWidth;
        uint32_t* o1 = o0 + destWidth;
        for (uint32_t sx = 0; sx < srcWidth; ++sx)
        {
          const uint32_t center = sy * srcWidth + sx;
          o0[sx * 2] = o0[sx * 2 + 1] = o1[sx * 2] = o1[sx * 2 + 1] = center;
        }
      }
      return;
    }
    const bool nonEroding = (algorithm == ScalingAlgorithm::Scale2xPreserve);
    const T outside = T();

    auto at = [&](int32_t x, int32_t y) -> T {
      if (x < 0 || y < 0 || x >= (int32_t)srcWidth || y >= (int32_t)srcHeight) return outside;
      return pSrcFrame[(size_t)y * srcWidth + x];
    };
    // One source pixel: writes the four destination entries it owns.
    auto emit = [&](uint32_t sx, uint32_t sy, const T& e, const T& b, const T& h, const T& d, const T& f,
                    bool hasLeft, bool hasRight) {
      const uint32_t center = sy * srcWidth + sx;
      uint32_t* o0 = pDestIndices + (size_t)(sy * 2) * destWidth + sx * 2;
      uint32_t* o1 = o0 + destWidth;
      if (b == h || d == f)
      {
        o0[0] = o0[1] = o1[0] = o1[1] = center;
        return;
      }
      const uint32_t left = hasLeft ? center - 1 : kUpscaleSourceOutside;
      const uint32_t right = hasRight ? center + 1 : kUpscaleSourceOutside;
      uint32_t c0 = (d == b) ? left : center;
      uint32_t c1 = (b == f) ? right : center;
      uint32_t c2 = (d == h) ? left : center;
      uint32_t c3 = (h == f) ? right : center;
      if (nonEroding && !(e == outside))
      {
        // Same rule as the per-pixel form: never round a lit centre away into
        // emptiness.
        auto keep = [&](uint32_t chosen) -> uint32_t {
          if (chosen == center) return chosen;
          const bool chosenEmpty = (chosen == kUpscaleSourceOutside) || (pSrcFrame[chosen] == outside);
          return chosenEmpty ? center : chosen;
        };
        c0 = keep(c0);
        c1 = keep(c1);
        c2 = keep(c2);
        c3 = keep(c3);
      }
      o0[0] = c0;
      o0[1] = c1;
      o1[0] = c2;
      o1[1] = c3;
    };
    auto generic = [&](uint32_t x, uint32_t y) {
      emit(x, y, at(x, y), at(x, (int32_t)y - 1), at(x, (int32_t)y + 1), at((int32_t)x - 1, y),
           at((int32_t)x + 1, y), x > 0, x + 1 < srcWidth);
    };

    if (srcWidth < 3 || srcHeight < 3)
    {
      for (uint32_t y = 0; y < srcHeight; ++y)
        for (uint32_t x = 0; x < srcWidth; ++x) generic(x, y);
      return;
    }
    for (uint32_t x = 0; x < srcWidth; ++x)
    {
      generic(x, 0);
      generic(x, srcHeight - 1);
    }
    for (uint32_t y = 1; y < srcHeight - 1; ++y)
    {
      generic(0, y);
      generic(srcWidth - 1, y);
    }
    // interior: no bounds checks
    for (uint32_t y = 1; y < srcHeight - 1; ++y)
    {
      const T* cur = pSrcFrame + (size_t)y * srcWidth;
      const T* up = cur - srcWidth;
      const T* dn = cur + srcWidth;
      for (uint32_t x = 1; x < srcWidth - 1; ++x)
        emit(x, y, cur[x], up[x], dn[x], cur[x - 1], cur[x + 1], true, true);
    }
  }

  /**
   * Per-pixel form of the 2x upscalers.
   *
   * Returns the value the whole-frame upscalers would write at (destX,destY),
   * without materializing the scaled frame. Use this when only some
   * destination pixels are needed, when the source frame changes between
   * nested render passes, or when the pixel type is not uint8_t (libserum
   * samples both 8-bit shade indices and 16-bit RGB565 with this).
   */
  template <typename T>
  static inline T SampleUpscaled2x(const T* pSrcFrame, uint32_t srcWidth, uint32_t srcHeight, uint32_t destX,
                                   uint32_t destY, ScalingAlgorithm algorithm)
  {
    const uint32_t source = SelectUpscaled2xSourceIndex(pSrcFrame, srcWidth, srcHeight, destX, destY, algorithm);
    return (source == kUpscaleSourceOutside) ? T() : pSrcFrame[source];
  }

  static void Center(uint8_t* pDestFrame, const uint16_t destWidth, const uint8_t destHeight, const uint8_t* pSrcFrame,
                     const uint16_t srcWidth, const uint8_t srcHeight, uint8_t bits);
};

inline int Helper::MapAdafruitIndex(int x, int y, int width, int height, int numLogicalRows)
{
  int logicalRowLengthPerMatrix = 32 * 32 / 2 / numLogicalRows;
  int logicalRow = y % numLogicalRows;
  int dotPairsPerLogicalRow = width * height / numLogicalRows / 2;
  int widthInMatrices = width / 32;
  int matrixX = x / 32;
  int matrixY = y / 32;
  int totalMatrices = width * height / 1024;
  int matrixNumber = totalMatrices - ((matrixY + 1) * widthInMatrices) + matrixX;
  int indexWithinMatrixRow = x % logicalRowLengthPerMatrix;
  int index = logicalRow * dotPairsPerLogicalRow + matrixNumber * logicalRowLengthPerMatrix + indexWithinMatrixRow;
  return index;
}

inline void Helper::Split(uint8_t* pPlanes, uint16_t width, uint16_t height, uint8_t bitlen, uint8_t* pFrame)
{
  int planeSize = width * height / 8;
  int pos = 0;
  uint8_t* bd = (uint8_t*)malloc(bitlen);

  for (int y = 0; y < height; y++)
  {
    for (int x = 0; x < width; x += 8)
    {
      memset(bd, 0, bitlen * sizeof(uint8_t));

      for (int v = 7; v >= 0; v--)
      {
        uint8_t pixel = pFrame[(y * width) + (x + v)];
        for (int i = 0; i < bitlen; i++)
        {
          bd[i] <<= 1;
          if ((pixel & (1 << i)) != 0)
          {
            bd[i] |= 1;
          }
        }
      }

      for (int i = 0; i < bitlen; i++)
      {
        pPlanes[i * planeSize + pos] = bd[i];
      }

      pos++;
    }
  }

  free(bd);
}

inline void Helper::ConvertToRgb24(uint8_t* pFrameRgb24, uint8_t* pFrame, int size, uint8_t* pPalette)
{
  for (int i = 0; i < size; i++)
  {
    memcpy(&pFrameRgb24[i * 3], &pPalette[pFrame[i] * 3], 3);
  }
}

inline void Helper::SplitIntoRgbPlanes(const uint16_t* rgb565, int rgb565Size, int width, int numLogicalRows,
                                       uint8_t* dest, ColorMatrix colorMatrix)
{
  constexpr int pairOffset = 16;
  int height = rgb565Size / width;
  int subframeSize = rgb565Size / 2;

  for (int x = 0; x < width; ++x)
  {
    for (int y = 0; y < height; ++y)
    {
      if (y % (pairOffset * 2) >= pairOffset) continue;

      int inputIndex0 = y * width + x;
      int inputIndex1 = inputIndex0 + pairOffset * width;

      uint16_t color0 = rgb565[inputIndex0];
      uint16_t color1 = rgb565[inputIndex1];

      int r0 = 0, r1 = 0, g0 = 0, g1 = 0, b0 = 0, b1 = 0;
      switch (colorMatrix)
      {
        case ColorMatrix::Rgb:
          r0 = (color0 >> 13) /*& 0x7*/;
          g0 = (color0 >> 8) /*& 0x7*/;
          b0 = (color0 >> 2) /*& 0x7*/;
          r1 = (color1 >> 13) /*& 0x7*/;
          g1 = (color1 >> 8) /*& 0x7*/;
          b1 = (color1 >> 2) /*& 0x7*/;
          break;

        case ColorMatrix::Rbg:
          r0 = (color0 >> 13) /*& 0x7*/;
          b0 = (color0 >> 8) /*& 0x7*/;
          g0 = (color0 >> 2) /*& 0x7*/;
          r1 = (color1 >> 13) /*& 0x7*/;
          b1 = (color1 >> 8) /*& 0x7*/;
          g1 = (color1 >> 2) /*& 0x7*/;
          break;
      }

      for (int subframe = 0; subframe < 3; ++subframe)
      {
        uint8_t dotPair = (r0 & 1) << 5 | (g0 & 1) << 4 | (b0 & 1) << 3 | (r1 & 1) << 2 | (g1 & 1) << 1 | (b1 & 1);
        int indexWithinSubframe = MapAdafruitIndex(x, y, width, height, numLogicalRows);
        int indexWithinOutput = subframe * subframeSize + indexWithinSubframe;
        dest[indexWithinOutput] = dotPair;
        r0 >>= 1;
        g0 >>= 1;
        b0 >>= 1;
        r1 >>= 1;
        g1 >>= 1;
        b1 >>= 1;
      }
    }
  }
}

inline float Helper::CalcBrightness(float x)
{
  // better spacing between palette entries
  return x * (1.5f - (0.5f * x * x));
}


namespace detail
{
/*
 * A pixel of a compile-time known size.
 *
 * This exists so the scalers can be written once and instantiated per pixel
 * size. Passing the size as a runtime argument, as ScaleUp() used to, turns
 * every comparison and every store into an opaque memcmp/memcpy call -- eight
 * per pixel. With the size a constant the compiler inlines them into plain
 * loads and stores and can vectorize the loop; on a 128x32 frame that alone was
 * worth more than an order of magnitude.
 *
 * The bytes are kept as a plain array rather than a uint16_t/uint32_t so no
 * alignment or aliasing assumption is made about the caller's buffers, which
 * are uint8_t*. Constant-size memcmp is inlined by every compiler we target.
 */
template <size_t N>
struct Pixel
{
  uint8_t b[N];
  // Constant-size memcmp, which every compiler we target expands inline into
  // the best sequence for N bytes. It is only ever instantiated for pixel sizes
  // with no native integer type, where the loop cannot vectorize anyway, so the
  // fact that a vectorizer sees a call here costs nothing.
  bool operator==(const Pixel& o) const { return memcmp(b, o.b, N) == 0; }
  bool operator!=(const Pixel& o) const { return memcmp(b, o.b, N) != 0; }
};

/*
 * Whether the four outputs are computed with masked selects instead of a
 * branch, for a pixel type the vectorizer can actually handle.
 *
 * GCC vectorizes the branchless form and is 2.4x faster with it on RGB565.
 * Clang vectorizes neither form, so it is better off with the branch, which
 * skips all four comparisons in the uniform areas that dominate DMD content --
 * 1.4x, measured on both aarch64 and x86_64. MSVC is grouped with clang: its
 * auto-vectorizer is the weaker one, so the branch is the safer default.
 *
 * Pixel types with no native integer equivalent never vectorize under any
 * compiler, and there the branchless form wins everywhere, so they ignore this.
 */
#if defined(__GNUC__) && !defined(__clang__)
#define FU_VECTORIZES_MASKED_SELECTS 1
#else
#define FU_VECTORIZES_MASKED_SELECTS 0
#endif

/*
 * How a neighbouring pixel is bound in the inner loops, and it decides whether
 * they vectorize.
 *
 * A native pixel type is taken by value: the loads become plain vector lanes
 * and GCC turns the row into NEON. A type with no machine equivalent (RGB24)
 * will not vectorize whatever we do, and there copying every neighbour up front
 * costs more than the comparisons it feeds -- so it is bound by reference and
 * compared in place. Measured both ways on both compilers: each choice is
 * roughly 2x wrong for the other kind of pixel.
 */
template <typename T>
using Bound = typename std::conditional<std::is_arithmetic<T>::value, const T, const T&>::type;

/*
 * scale2x, http://www.scale2x.it/algorithm
 *
 * The frame border is peeled off into its own passes so the interior loop --
 * which is all but one row and one column of the work -- carries no bounds
 * check at all. What is left is five loads and four selects per pixel over
 * strictly sequential rows, which GCC autovectorizes on ARM NEON (and SSE);
 * a 128x32 source row is 256 bytes and stays in L1 throughout.
 */
template <typename T, bool NonEroding>
inline void Scale2xTyped(T* __restrict pDest, const T* __restrict pSrc, uint32_t srcWidth, uint32_t srcHeight)
{
  const uint32_t destWidth = srcWidth * 2;
  const T outside = T();  // outside the frame is black, see SelectUpscaled2xSourceIndex()

  auto at = [&](int32_t x, int32_t y) -> T {
    if (x < 0 || y < 0 || x >= (int32_t)srcWidth || y >= (int32_t)srcHeight) return outside;
    return pSrc[(size_t)y * srcWidth + x];
  };
  auto emit = [&](uint32_t x, uint32_t y, const T& e, const T& b, const T& h, const T& d, const T& f) {
    T e0 = e, e1 = e, e2 = e, e3 = e;
    if (b != h && d != f)
    {
      if (d == b) e0 = d;
      if (b == f) e1 = f;
      if (d == h) e2 = d;
      if (h == f) e3 = f;
      if (NonEroding && !(e == outside))
      {
        if (e0 == outside) e0 = e;
        if (e1 == outside) e1 = e;
        if (e2 == outside) e2 = e;
        if (e3 == outside) e3 = e;
      }
    }
    T* o0 = pDest + (size_t)(y * 2) * destWidth + x * 2;
    o0[0] = e0;
    o0[1] = e1;
    o0[destWidth] = e2;
    o0[destWidth + 1] = e3;
  };
  auto generic = [&](uint32_t x, uint32_t y) {
    emit(x, y, at(x, y), at(x, (int32_t)y - 1), at(x, (int32_t)y + 1), at((int32_t)x - 1, y), at((int32_t)x + 1, y));
  };

  if (srcWidth < 3 || srcHeight < 3)
  {
    for (uint32_t y = 0; y < srcHeight; ++y)
      for (uint32_t x = 0; x < srcWidth; ++x) generic(x, y);
    return;
  }

  // border ring: top and bottom rows, then the first and last column
  for (uint32_t x = 0; x < srcWidth; ++x)
  {
    generic(x, 0);
    generic(x, srcHeight - 1);
  }
  for (uint32_t y = 1; y < srcHeight - 1; ++y)
  {
    generic(0, y);
    generic(srcWidth - 1, y);
  }

  // interior: no bounds checks, sequential rows
  constexpr bool kBranchless = !std::is_arithmetic<T>::value || FU_VECTORIZES_MASKED_SELECTS;
  for (uint32_t y = 1; y < srcHeight - 1; ++y)
  {
    const T* cur = pSrc + (size_t)y * srcWidth;
    const T* up = cur - srcWidth;
    const T* dn = cur + srcWidth;
    T* o0 = pDest + (size_t)(y * 2) * destWidth;
    T* o1 = o0 + destWidth;
    for (uint32_t x = 1; x < srcWidth - 1; ++x)
    {
      Bound<T> e = cur[x];
      Bound<T> b = up[x];
      Bound<T> h = dn[x];
      Bound<T> d = cur[x - 1];
      Bound<T> f = cur[x + 1];
      // See FU_VECTORIZES_MASKED_SELECTS: the two forms are equivalent, and
      // which one is faster depends on whether this loop vectorizes.
      if (kBranchless)
      {
        const bool edge = (b != h) && (d != f);
        // NonEroding is a compile-time constant, so the plain Scale2x
        // instantiation carries none of this.
        const T kEmpty = T();
        const bool keep = NonEroding && !(e == kEmpty);
        const T pd = (keep && d == kEmpty) ? e : d;
        const T pf = (keep && f == kEmpty) ? e : f;
        const T ph = (keep && h == kEmpty) ? e : h;
        o0[x * 2] = (edge && d == b) ? pd : e;
        o0[x * 2 + 1] = (edge && b == f) ? pf : e;
        o1[x * 2] = (edge && d == h) ? pd : e;
        o1[x * 2 + 1] = (edge && h == f) ? pf : e;
        (void)ph;
      }
      else
      {
        T e0 = e, e1 = e, e2 = e, e3 = e;
        if (b != h && d != f)
        {
          if (d == b) e0 = d;
          if (b == f) e1 = f;
          if (d == h) e2 = d;
          if (h == f) e3 = f;
          if (NonEroding)
          {
            const T kEmpty = T();
            if (!(e == kEmpty))
            {
              if (e0 == kEmpty) e0 = e;
              if (e1 == kEmpty) e1 = e;
              if (e2 == kEmpty) e2 = e;
              if (e3 == kEmpty) e3 = e;
            }
          }
        }
        o0[x * 2] = e0;
        o0[x * 2 + 1] = e1;
        o1[x * 2] = e2;
        o1[x * 2 + 1] = e3;
      }
    }
  }
}

template <typename T>
inline void ScaleDoubleTyped(T* __restrict pDest, const T* __restrict pSrc, uint32_t srcWidth, uint32_t srcHeight)
{
  const uint32_t destWidth = srcWidth * 2;
  for (uint32_t y = 0; y < srcHeight; ++y)
  {
    const T* cur = pSrc + (size_t)y * srcWidth;
    T* o0 = pDest + (size_t)(y * 2) * destWidth;
    for (uint32_t x = 0; x < srcWidth; ++x)
    {
      const T v = cur[x];
      o0[x * 2] = v;
      o0[x * 2 + 1] = v;
    }
    // the second row is identical; one bulk copy beats writing it pixel by pixel
    memcpy(o0 + destWidth, o0, (size_t)destWidth * sizeof(T));
  }
}

template <typename T>
inline bool SuitablyAligned(const void* a, const void* b)
{
  return ((reinterpret_cast<uintptr_t>(a) | reinterpret_cast<uintptr_t>(b)) & (sizeof(T) - 1)) == 0;
}

/*
 * Dispatch a size-generic scaler on the byte width of a pixel.
 *
 * Widths that have a native integer type use it, so the comparison is a plain
 * machine compare that the vectorizer can reason about. Measured with GCC 16
 * -mcpu=cortex-a53, which is what the Raspberry Pi targets build with, this is
 * worth ~85x for monochrome and ~55x for RGB565 against the original: GCC
 * vectorizes the native loops to NEON and leaves the byte-array ones scalar.
 *
 * Note clang ranks the two the other way round, mildly. The Pi is the
 * constrained target and the difference there is an order of magnitude larger,
 * so the tuning follows GCC; a desktop clang build gives up a microsecond.
 *
 * The byte-array form remains for RGB24, which has no native type, and for the
 * case where a caller hands us an unaligned buffer: the public API takes
 * uint8_t*, so alignment cannot be assumed, only checked.
 *
 * This is a macro rather than a function template taking a template-template
 * parameter because that indirection stopped GCC inlining the core into the
 * switch, which cost ~25% on RGB24.
 */
#define FU_DISPATCH_BY_PIXEL_SIZE(BITS, DEST, SRC, INVOKE) \
  switch ((BITS) / 8)                                      \
  {                                                        \
    case 1:                                                \
      INVOKE(uint8_t);                                     \
      break;                                               \
    case 2:                                                \
      if (SuitablyAligned<uint16_t>(DEST, SRC))            \
        INVOKE(uint16_t);                                  \
      else                                                 \
        INVOKE(Pixel<2>);                                  \
      break;                                               \
    case 3:                                                \
      INVOKE(Pixel<3>);                                    \
      break;                                               \
    case 4:                                                \
      if (SuitablyAligned<uint32_t>(DEST, SRC))            \
        INVOKE(uint32_t);                                  \
      else                                                 \
        INVOKE(Pixel<4>);                                  \
      break;                                               \
    default:                                               \
      break;                                               \
  }

template <bool NonEroding>
inline void DispatchScale2x(uint8_t* pDest, const uint8_t* pSrc, uint32_t w, uint32_t h, uint8_t bits)
{
#define FU_SCALE2X_AS(TYPE)                                                 \
  Scale2xTyped<TYPE, NonEroding>(reinterpret_cast<TYPE*>(pDest),            \
                                 reinterpret_cast<const TYPE*>(pSrc), w, h)
  FU_DISPATCH_BY_PIXEL_SIZE(bits, pDest, pSrc, FU_SCALE2X_AS)
#undef FU_SCALE2X_AS
}

inline void DispatchScaleDouble(uint8_t* pDest, const uint8_t* pSrc, uint32_t w, uint32_t h, uint8_t bits)
{
#define FU_SCALE_DOUBLE_AS(TYPE) \
  ScaleDoubleTyped<TYPE>(reinterpret_cast<TYPE*>(pDest), reinterpret_cast<const TYPE*>(pSrc), w, h)
  FU_DISPATCH_BY_PIXEL_SIZE(bits, pDest, pSrc, FU_SCALE_DOUBLE_AS)
#undef FU_SCALE_DOUBLE_AS
}

/*
 * Half-scaling picks one of a 2x2 block's four pixels: whichever colour is
 * repeated, preferring p, then q, then r, falling back to p.
 *
 * The three downscalers all reduce to this once the corners are named in the
 * right order. ScaleDown() feeds the corner nearest the frame's own corner
 * first (so detail is biased outwards, away from the centre), which is why the
 * caller varies the argument order per quadrant; ScaleDownPUP() has no such
 * bias and passes them in natural order.
 */
template <typename T>
static inline const T& PickHalfScale(const T& p, const T& q, const T& r, const T& s)
{
  if (p == q || p == r || p == s) return p;
  if (q == r || q == s) return q;
  if (r == s) return r;
  return p;
}

/*
 * Half-scale a frame into a (possibly larger) centered destination.
 *
 * Same shape as the upscalers: the pixel size is a template parameter so the
 * comparisons and stores are plain loads and stores rather than memcmp/memcpy
 * calls with a runtime length -- six of each per output pixel, in the old form.
 */
template <typename T>
inline void ScaleDownTyped(T* __restrict pDest, uint32_t destWidth, uint32_t destHeight,
                           const T* __restrict pSrc, uint32_t srcWidth, uint32_t srcHeight)
{
  // The destination can be larger than the halved source, so it is cleared:
  // the loop below only writes the centered region.
  memset(pDest, 0, (size_t)destWidth * destHeight * sizeof(T));

  const uint32_t xOffset = (destWidth - (srcWidth / 2)) / 2;
  const uint32_t yOffset = (destHeight - (srcHeight / 2)) / 2;
  const uint32_t halfWidth = srcWidth / 2, halfHeight = srcHeight / 2;

  for (uint32_t y = 0; y < srcHeight; y += 2)
  {
    const T* up = pSrc + (size_t)y * srcWidth;
    const T* dn = up + srcWidth;
    T* out = pDest + (size_t)(yOffset + y / 2) * destWidth + xOffset;
    const bool top = y < halfHeight;

    for (uint32_t x = 0, i = 0; x < srcWidth; x += 2, ++i)
    {
      Bound<T> ul = up[x];
      Bound<T> ur = up[x + 1];
      Bound<T> ll = dn[x];
      Bound<T> lr = dn[x + 1];
      out[i] = (x < halfWidth) ? (top ? PickHalfScale(ul, ur, ll, lr) : PickHalfScale(ll, lr, ul, ur))
                               : (top ? PickHalfScale(ur, ul, lr, ll) : PickHalfScale(lr, ll, ur, ul));
    }
  }
}

inline void DispatchScaleDown(uint8_t* pDest, uint32_t destWidth, uint32_t destHeight, const uint8_t* pSrc,
                              uint32_t srcWidth, uint32_t srcHeight, uint8_t bits)
{
#define FU_SCALE_DOWN_AS(TYPE)                                                \
  ScaleDownTyped<TYPE>(reinterpret_cast<TYPE*>(pDest), destWidth, destHeight, \
                       reinterpret_cast<const TYPE*>(pSrc), srcWidth, srcHeight)
  FU_DISPATCH_BY_PIXEL_SIZE(bits, pDest, pSrc, FU_SCALE_DOWN_AS)
#undef FU_SCALE_DOWN_AS
}

}  // namespace detail

inline void Helper::ScaleDownIndexed(uint8_t* pDestFrame, const uint16_t destWidth, const uint8_t destHeight,
                                     const uint8_t* pSrcFrame, const uint16_t srcWidth, const uint8_t srcHeight)
{
  memset(pDestFrame, 0, (size_t)destWidth * destHeight);
  const uint32_t xOffset = (destWidth - (srcWidth / 2)) / 2;
  const uint32_t yOffset = (destHeight - (srcHeight / 2)) / 2;
  const uint32_t halfWidth = srcWidth / 2, halfHeight = srcHeight / 2;

  for (uint32_t y = 0; y < srcHeight; y += 2)
  {
    const uint8_t* up = pSrcFrame + (size_t)y * srcWidth;
    const uint8_t* dn = up + srcWidth;
    uint8_t* out = pDestFrame + (size_t)(yOffset + y / 2) * destWidth + xOffset;
    const bool top = y < halfHeight;

    for (uint32_t x = 0, i = 0; x < srcWidth; x += 2, ++i)
    {
      const uint8_t ul = up[x], ur = up[x + 1], ll = dn[x], lr = dn[x + 1];
      if (x < halfWidth)
      {
        if (top)
          out[i] = detail::PickHalfScale(ul, ur, ll, lr);
        else
        {
          // NOTE: deliberately preserved. Unlike every other quadrant here and
          // unlike ScaleDown(), this one tests ll but yields lr. It looks like
          // a typo, but changing it would change what every caller renders, so
          // it is kept until someone decides that on purpose.
          if (ll == lr || ll == ul || ll == ur)
            out[i] = lr;
          else if (lr == ul || lr == ur)
            out[i] = lr;
          else if (ul == ur)
            out[i] = ul;
          else
            out[i] = ll;
        }
      }
      else
        out[i] = top ? detail::PickHalfScale(ur, ul, lr, ll) : detail::PickHalfScale(lr, ll, ur, ul);
    }
  }
}

inline void Helper::ScaleDownPUP(uint8_t* pDestFrame, const uint16_t destWidth, const uint8_t destHeight,
                                 const uint8_t* pSrcFrame, const uint16_t srcWidth, const uint8_t srcHeight)
{
  memset(pDestFrame, 0, (size_t)destWidth * destHeight);
  const uint32_t xOffset = (destWidth - (srcWidth / 2)) / 2;
  const uint32_t yOffset = (destHeight - (srcHeight / 2)) / 2;

  for (uint32_t y = 0; y < srcHeight; y += 2)
  {
    const uint8_t* up = pSrcFrame + (size_t)y * srcWidth;
    const uint8_t* dn = up + srcWidth;
    uint8_t* out = pDestFrame + (size_t)(yOffset + y / 2) * destWidth + xOffset;
    for (uint32_t x = 0, i = 0; x < srcWidth; x += 2, ++i)
      out[i] = detail::PickHalfScale(up[x], up[x + 1], dn[x], dn[x + 1]);
  }
}

inline void Helper::ScaleDown(uint8_t* pDestFrame, const uint16_t destWidth, const uint8_t destHeight,
                              const uint8_t* pSrcFrame, const uint16_t srcWidth, const uint8_t srcHeight, uint8_t bits)
{
  detail::DispatchScaleDown(pDestFrame, destWidth, destHeight, pSrcFrame, srcWidth, srcHeight, bits);
}


inline void Helper::ScaleUp(uint8_t* pDestFrame, const uint8_t* pSrcFrame, const uint16_t srcWidth,
                            const uint8_t srcHeight, uint8_t bits)
{
  // No memset: every destination pixel is written below.
  detail::DispatchScale2x<false>(pDestFrame, pSrcFrame, srcWidth, srcHeight, bits);
}

inline void Helper::ScaleUpIndexed(uint8_t* pDestFrame, const uint8_t* pSrcFrame, const uint16_t srcWidth,
                                   const uint8_t srcHeight)
{
  ScaleUp(pDestFrame, pSrcFrame, srcWidth, srcHeight, 8);
}

inline void Helper::Center(uint8_t* pDestFrame, const uint16_t destWidth, const uint8_t destHeight,
                           const uint8_t* pSrcFrame, const uint16_t srcWidth, const uint8_t srcHeight, uint8_t bits)
{
  const uint32_t xOffset = (destWidth - srcWidth) / 2;
  const uint32_t yOffset = (destHeight - srcHeight) / 2;
  const size_t bytes = bits / 8;  // RGB24 (3 byte) or RGB16 (2 byte) or indexed (1 byte)

  memset(pDestFrame, 0, (size_t)destWidth * destHeight * bytes);

  for (uint32_t y = 0; y < srcHeight; y++)
  {
    memcpy(&pDestFrame[((size_t)(yOffset + y) * destWidth + xOffset) * bytes],
           &pSrcFrame[(size_t)y * srcWidth * bytes], srcWidth * bytes);
  }
}

inline void Helper::CenterIndexed(uint8_t* pDestFrame, const uint16_t destWidth, const uint8_t destHeight,
                                  const uint8_t* pSrcFrame, const uint16_t srcWidth, const uint8_t srcHeight)
{
  Center(pDestFrame, destWidth, destHeight, pSrcFrame, srcWidth, srcHeight, 8);
}

inline void Helper::ScaleDoubleIndexed(uint8_t* pDestFrame, const uint8_t* pSrcFrame, uint16_t srcWidth, uint16_t srcHeight)
{
  detail::ScaleDoubleTyped<uint8_t>(pDestFrame, pSrcFrame, srcWidth, srcHeight);
}

inline void Helper::Scale2XIndexed(uint8_t* pDestFrame, const uint8_t* pSrcFrame, uint16_t srcWidth, uint16_t srcHeight)
{
  detail::Scale2xTyped<uint8_t, false>(pDestFrame, pSrcFrame, srcWidth, srcHeight);
}

inline void Helper::ScaleDouble(uint8_t* pDestFrame, const uint8_t* pSrcFrame, uint16_t srcWidth, uint16_t srcHeight,
                                uint8_t bits)
{
  detail::DispatchScaleDouble(pDestFrame, pSrcFrame, srcWidth, srcHeight, bits);
}

inline void Helper::ScaleUpBy(ScalingAlgorithm algorithm, uint8_t* pDestFrame, const uint8_t* pSrcFrame,
                              uint16_t srcWidth, uint16_t srcHeight, uint8_t bits)
{
  if (algorithm == ScalingAlgorithm::LineDoubling)
  {
    ScaleDouble(pDestFrame, pSrcFrame, srcWidth, srcHeight, bits);
    return;
  }
  if (algorithm == ScalingAlgorithm::Scale2xPreserve)
  {
    detail::DispatchScale2x<true>(pDestFrame, pSrcFrame, srcWidth, srcHeight, bits);
    return;
  }
  ScaleUp(pDestFrame, pSrcFrame, srcWidth, (uint8_t)srcHeight, bits);
}

inline void Helper::ScaleUpIndexedBy(ScalingAlgorithm algorithm, uint8_t* pDestFrame, const uint8_t* pSrcFrame,
                                     uint16_t srcWidth, uint16_t srcHeight)
{
  if (algorithm == ScalingAlgorithm::LineDoubling)
  {
    ScaleDoubleIndexed(pDestFrame, pSrcFrame, srcWidth, srcHeight);
    return;
  }
  if (algorithm == ScalingAlgorithm::Scale2xPreserve)
  {
    detail::Scale2xTyped<uint8_t, true>(pDestFrame, pSrcFrame, srcWidth, srcHeight);
    return;
  }
  Scale2XIndexed(pDestFrame, pSrcFrame, srcWidth, srcHeight);
}

}  // namespace FrameUtil
