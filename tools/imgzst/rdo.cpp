#include "rdo.h"

#include <algorithm>
#include <math.h>
#include <string.h>

static const uint32_t CHUNK_STRUCT = 0x1;
static const uint32_t CHUNK_TEXTURE_NATIVE = 0x15;
static const uint32_t CHUNK_TEX_DICTIONARY = 0x16;
static const uint32_t PLATFORM_D3D9 = 9;
static const size_t CHUNK_HEADER_SIZE = 12;
static const size_t NATIVE_HEADER_SIZE = 88;
// smaller ones have nothing to win and more to lose
static const int MIN_TEXTURE_SIZE = 32;

// how many blocks back a repeat is looked for
static const int WINDOW = 512;
// what zstd takes for them, in bits: a half of the block as is, one more repeat, one at the same distance as the last
static const float BITS_HALF = 34.0f;
static const float BITS_REPEAT = 12.0f;
static const float BITS_REPEAT_LAST = 6.0f;
// ends no one had before are a bit worse than own ones, they break the repeats of the original
static const float BITS_NEW_ENDS = 50.0f;

static const float FORBIDDEN = 1e9f;
// the eye's weights of red, green and blue, squared they're 2, 4 and 1
static const float WEIGHTS[3] = {1.41421356f, 2.0f, 1.0f};
static const float WEIGHTS_SUM = 7.0f;

struct Palette
{
    float colors[3][4];
    bool bTransparent;            // the last index is
};

struct Block
{
    uint32_t ends, indices;
};

struct Pixels
{
    float colors[3][16];
    float mean[3];
    uint32_t transparent;            // a bit for each
    int numOpaque;
};

// what each of the pixels costs with each of the palette's colours
struct ErrorTable
{
    float pixels[4][16];
};

// the same for four pixels at once, by a byte of the indices
struct IndexErrors
{
    float bytes[4][256];
};

static uint32_t ReadLE32(const uint8_t* p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

static void WriteLE32(uint8_t* p, uint32_t value)
{
    for (int i = 0; i < 4; i++)
        p[i] = (uint8_t)(value >> (i * 8));
}

static Palette GetPalette(uint32_t ends, bool bDxt1)
{
    Palette palette;
    int c[4][3];
    for (int i = 0; i < 2; i++)
    {
        int color = (ends >> (i * 16)) & 0xFFFF;
        int r = color >> 11, g = (color >> 5) & 63, b = color & 31;
        c[i][0] = r << 3 | r >> 2;
        c[i][1] = g << 2 | g >> 4;
        c[i][2] = b << 3 | b >> 2;
    }
    palette.bTransparent = bDxt1 && (ends & 0xFFFF) <= ends >> 16;
    for (int k = 0; k < 3; k++)
    {
        c[2][k] = palette.bTransparent ? (c[0][k] + c[1][k]) / 2 : (2 * c[0][k] + c[1][k]) / 3;
        c[3][k] = palette.bTransparent ? 0 : (c[0][k] + 2 * c[1][k]) / 3;
        for (int i = 0; i < 4; i++)
            palette.colors[k][i] = c[i][k] * WEIGHTS[k];
    }
    return palette;
}

static Pixels GetPixels(const Palette& palette, uint32_t indices)
{
    Pixels pixels = {};
    for (int i = 0; i < 16; i++)
    {
        int index = indices >> (i * 2) & 3;
        bool bTransparent = palette.bTransparent && index == 3;
        for (int k = 0; k < 3; k++)
        {
            pixels.colors[k][i] = palette.colors[k][index];
            if (!bTransparent)
                pixels.mean[k] += palette.colors[k][index];
        }
        if (bTransparent)
            pixels.transparent |= 1u << i;
        else
            pixels.numOpaque++;
    }
    for (float& mean : pixels.mean)
        mean /= std::max(pixels.numOpaque, 1);
    return pixels;
}

static void GetErrors(const Pixels& pixels, const Palette& palette, ErrorTable& errors)
{
    for (int index = 0; index < 4; index++)
    {
        const float color[3] = {palette.colors[0][index], palette.colors[1][index], palette.colors[2][index]};
        float* pErrors = errors.pixels[index];
        for (int i = 0; i < 16; i++)
        {
            float r = pixels.colors[0][i] - color[0], g = pixels.colors[1][i] - color[1], b = pixels.colors[2][i] - color[2];
            pErrors[i] = r * r + g * g + b * b;
        }
        if (!palette.bTransparent && !pixels.transparent)
            continue;
        bool bTransparent = palette.bTransparent && index == 3;
        for (int i = 0; i < 16; i++)
        {
            bool bWasTransparent = pixels.transparent >> i & 1;
            if (bTransparent != bWasTransparent)
                pErrors[i] = FORBIDDEN;
            else if (bTransparent)
                pErrors[i] = 0.0f;
        }
    }
}

static void GetIndexErrors(const ErrorTable& errors, IndexErrors& indexErrors)
{
    for (int i = 0; i < 4; i++)
    {
        float low[16], high[16];
        for (int j = 0; j < 16; j++)
        {
            low[j] = errors.pixels[j & 3][i * 4] + errors.pixels[j >> 2][i * 4 + 1];
            high[j] = errors.pixels[j & 3][i * 4 + 2] + errors.pixels[j >> 2][i * 4 + 3];
        }
        for (int j = 0; j < 256; j++)
            indexErrors.bytes[i][j] = low[j & 15] + high[j >> 4];
    }
}

static float GetError(const IndexErrors& errors, uint32_t indices)
{
    return errors.bytes[0][indices & 0xFF] + errors.bytes[1][indices >> 8 & 0xFF] + errors.bytes[2][indices >> 16 & 0xFF] + errors.bytes[3][indices >> 24];
}

static float GetError(const ErrorTable& errors, uint32_t indices)
{
    float error = 0.0f;
    for (int i = 0; i < 16; i++)
        error += errors.pixels[indices >> (i * 2) & 3][i];
    return error;
}

static float FindIndices(const ErrorTable& errors, uint32_t& indices)
{
    float error = 0.0f;
    indices = 0;
    for (int i = 0; i < 16; i++)
    {
        float a = std::min(errors.pixels[0][i], errors.pixels[1][i]), b = std::min(errors.pixels[2][i], errors.pixels[3][i]);
        uint32_t index = b < a ? (errors.pixels[3][i] < errors.pixels[2][i] ? 3 : 2) : (errors.pixels[1][i] < errors.pixels[0][i] ? 1 : 0);
        error += std::min(a, b);
        indices |= index << (i * 2);
    }
    return error;
}

// least squares, false if the ends would come out in the other order: it's the palette's kind
static bool FitEnds(const Pixels& pixels, uint32_t indices, bool bTransparent, uint32_t& ends)
{
    static const float OPAQUE_PARTS[4] = {1.0f, 0.0f, 2.0f / 3.0f, 1.0f / 3.0f};
    static const float TRANSPARENT_PARTS[4] = {1.0f, 0.0f, 0.5f, 0.0f};
    static const int MAX_VALUES[3] = {31, 63, 31}, SHIFTS[3] = {11, 5, 0};
    float aa = 0.0f, ab = 0.0f, bb = 0.0f, sumsA[3] = {}, sumsB[3] = {};
    for (int i = 0; i < 16; i++)
    {
        int index = indices >> (i * 2) & 3;
        if (bTransparent && index == 3)
            continue;
        float a = bTransparent ? TRANSPARENT_PARTS[index] : OPAQUE_PARTS[index], b = 1.0f - a;
        aa += a * a;
        ab += a * b;
        bb += b * b;
        for (int k = 0; k < 3; k++)
        {
            sumsA[k] += a * pixels.colors[k][i];
            sumsB[k] += b * pixels.colors[k][i];
        }
    }
    float det = aa * bb - ab * ab;
    if (fabsf(det) < 0.001f)
        return false;
    uint32_t colors[2] = {};
    for (int k = 0; k < 3; k++)
    {
        float scale = MAX_VALUES[k] / (255.0f * WEIGHTS[k] * det);
        float values[2] = {(sumsA[k] * bb - sumsB[k] * ab) * scale, (sumsB[k] * aa - sumsA[k] * ab) * scale};
        for (int i = 0; i < 2; i++)
            colors[i] |= (uint32_t)(std::clamp(values[i], 0.0f, (float)MAX_VALUES[k]) + 0.5f) << SHIFTS[k];
    }
    ends = colors[0] | colors[1] << 16;
    return (colors[0] <= colors[1]) == bTransparent;
}

// the blocks already done. optimisation: as arrays, so the compiler compares several at once
struct PastBlocks
{
    std::vector<Block> blocks;
    std::vector<float> colors[3][4];
    std::vector<float> quarters[12];             // sums of 2x2 pixels, transparent ones are black
    std::vector<float> noTransparent;            // what a transparent pixel costs with the palette

    PastBlocks(size_t count) : blocks(count), noTransparent(count)
    {
        for (auto& channel : colors)
        {
            for (std::vector<float>& color : channel)
                color.resize(count);
        }
        for (std::vector<float>& quarter : quarters)
            quarter.resize(count);
    }

    void Set(size_t i, const Block& block, const Palette& palette, const float* pQuarters)
    {
        for (int j = 0; j < 12; j++)
            quarters[j][i] = pQuarters[j];
        blocks[i] = block;
        noTransparent[i] = palette.bTransparent ? 0.0f : FORBIDDEN;
        for (int k = 0; k < 3; k++)
        {
            for (int j = 0; j < 4; j++)
                colors[k][j][i] = palette.colors[k][palette.bTransparent && j == 3 ? 2 : j];            // the others can't take the transparent one
        }
    }
};

static float Max(float a, float b)
{
    return a > b ? a : b;
}

static float Min(float a, float b)
{
    return a < b ? a : b;
}

// adds what numPixels of the colour cost with the closest one of each palette
static void AddErrors(const PastBlocks& past, int first, int count, const float* pColor, float numPixels, float* __restrict pErrors)
{
    const float* __restrict r0 = &past.colors[0][0][first], * __restrict r1 = &past.colors[0][1][first], * __restrict r2 = &past.colors[0][2][first], * __restrict r3 = &past.colors[0][3][first];
    const float* __restrict g0 = &past.colors[1][0][first], * __restrict g1 = &past.colors[1][1][first], * __restrict g2 = &past.colors[1][2][first], * __restrict g3 = &past.colors[1][3][first];
    const float* __restrict b0 = &past.colors[2][0][first], * __restrict b1 = &past.colors[2][1][first], * __restrict b2 = &past.colors[2][2][first], * __restrict b3 = &past.colors[2][3][first];
    const float r = pColor[0], g = pColor[1], b = pColor[2];
    for (int i = 0; i < count; i++)
    {
        float d0 = (r0[i] - r) * (r0[i] - r) + (g0[i] - g) * (g0[i] - g) + (b0[i] - b) * (b0[i] - b);
        float d1 = (r1[i] - r) * (r1[i] - r) + (g1[i] - g) * (g1[i] - g) + (b1[i] - b) * (b1[i] - b);
        float d2 = (r2[i] - r) * (r2[i] - r) + (g2[i] - g) * (g2[i] - g) + (b2[i] - b) * (b2[i] - b);
        float d3 = (r3[i] - r) * (r3[i] - r) + (g3[i] - g) * (g3[i] - g) + (b3[i] - b) * (b3[i] - b);
        pErrors[i] += numPixels * Min(Min(d0, d1), Min(d2, d3));
    }
}

static void GetQuarters(const Pixels& pixels, float* pQuarters)
{
    for (int k = 0; k < 3; k++)
    {
        const float* p = pixels.colors[k];
        for (int i = 0; i < 4; i++)
        {
            int j = (i & 1) * 2 + (i >> 1) * 8;
            pQuarters[k * 4 + i] = p[j] + p[j + 1] + p[j + 4] + p[j + 5];
        }
    }
}

// the least the blocks taken as a whole can cost
static void GetLeastErrors(const PastBlocks& past, int first, int count, const float* pQuarters, float* __restrict pErrors)
{
    for (int j = 0; j < 12; j++)
    {
        const float* __restrict pOther = &past.quarters[j][first];
        const float quarter = pQuarters[j];
        for (int i = 0; i < count; i++)
            pErrors[i] += (pOther[i] - quarter) * (pOther[i] - quarter) * 0.25f;
    }
}

void RdoProcess(const RdoPart& part, float level)
{
    size_t stride = part.bDxt1 ? 8 : 16;
    PastBlocks past(part.numBlocks);
    float repeatBits[WINDOW + 1];
    for (int i = 1; i <= WINDOW; i++)
        repeatBits[i] = BITS_REPEAT + 0.6f * log2f(i * 8.0f);
    int lastDist = 0;

    for (int n = 0; n < (int)part.numBlocks; n++)
    {
        uint8_t* pBlock = part.pData + n * stride + (part.bDxt1 ? 0 : 8);
        const Block original = {ReadLE32(pBlock), ReadLE32(pBlock + 4)};
        const Palette palette = GetPalette(original.ends, part.bDxt1);
        const Pixels pixels = GetPixels(palette, original.indices);

        int numPixels[4] = {};            // of each index
        for (int i = 0; i < 32; i += 2)
            numPixels[original.indices >> i & 3]++;

        // noise is seen the most where it's smooth
        float variance = 0.0f;
        for (int i = 0; i < 16; i++)
        {
            float r = pixels.colors[0][i] - pixels.mean[0], g = pixels.colors[1][i] - pixels.mean[1], b = pixels.colors[2][i] - pixels.mean[2];
            if (!(pixels.transparent >> i & 1))
                variance += r * r + g * g + b * b;
        }
        float deviation = sqrtf(variance / (std::max(pixels.numOpaque, 1) * WEIGHTS_SUM));
        float maxDeviation = 6.0f + deviation * 0.5f;
        float maxError = maxDeviation * maxDeviation * WEIGHTS_SUM * 16.0f;
        // of an error, in the level's bits
        float scale = (1.0f + 9.0f * std::max(1.0f - deviation / 14.0f, 0.0f)) / (WEIGHTS_SUM * 16.0f * level);

        const int first = std::max(0, n - WINDOW), count = n - first;
        float bits[WINDOW], costs[WINDOW];            // of a repeat of each of the blocks before
        for (int i = 0; i < count; i++)
            bits[i] = repeatBits[count - i];
        if (lastDist && lastDist <= count)
            bits[count - lastDist] = BITS_REPEAT_LAST;

        // the original may be a repeat already
        float endsBits = BITS_HALF, indicesBits = BITS_HALF, blockBits = BITS_HALF * 2.0f;
        for (int i = 0; i < count; i++)
        {
            const Block& other = past.blocks[first + i];
            bool bEnds = other.ends == original.ends, bIndices = other.indices == original.indices;
            if (bEnds)
                endsBits = std::min(endsBits, bits[i]);
            if (bIndices)
                indicesBits = std::min(indicesBits, bits[i]);
            if (bEnds && bIndices)
                blockBits = std::min(blockBits, bits[i]);
        }

        Block best = original;
        float bestCost = std::min(blockBits, endsBits + indicesBits);
        int bestDist = 0;
        auto Try = [&](uint32_t ends, uint32_t indices, float error, float bits, int dist) {
            float cost = error * scale + bits;
            if (error > maxError || cost >= bestCost)
                return;
            bestCost = cost;
            best = {ends, indices};
            bestDist = dist;
        };

        ErrorTable errors;
        IndexErrors indexErrors;
        GetErrors(pixels, palette, errors);
        GetIndexErrors(errors, indexErrors);

        // with the ends of each and the best indices for them, a block taken as a whole can't be better
        float endsErrors[WINDOW] = {};
        for (int i = 0; i < 4; i++)
        {
            float color[3] = {palette.colors[0][i], palette.colors[1][i], palette.colors[2][i]};
            if (!numPixels[i])
                continue;
            if (palette.bTransparent && i == 3)
            {
                for (int j = 0; j < count; j++)
                    endsErrors[j] += past.noTransparent[first + j];
            }
            else
                AddErrors(past, first, count, color, (float)numPixels[i], endsErrors);
        }

        float quarters[12], leastErrors[WINDOW] = {};
        GetQuarters(pixels, quarters);
        GetLeastErrors(past, first, count, quarters, leastErrors);

        auto FindCheapest = [&](const float* pErrors) {
            for (int i = 0; i < count; i++)
                costs[i] = pErrors[i] * scale + bits[i];
            int cheapest = -1;
            float cost = FORBIDDEN;
            for (int i = 0; i < count; i++)
            {
                if (costs[i] < cost && pErrors[i] <= maxError)
                {
                    cost = costs[i];
                    cheapest = i;
                }
            }
            return cheapest;
        };

        // someone's indices with the block's own ends
        float indicesErrors[WINDOW];
        for (int i = 0; i < count; i++)
            indicesErrors[i] = GetError(indexErrors, past.blocks[first + i].indices);
        uint32_t closestIndices = original.indices;
        int cheapest = FindCheapest(indicesErrors);
        if (cheapest >= 0)
        {
            closestIndices = past.blocks[first + cheapest].indices;
            Try(original.ends, closestIndices, indicesErrors[cheapest], BITS_HALF + bits[cheapest], 0);
        }

        // someone's ends, with new indices or with the indices of another
        cheapest = FindCheapest(endsErrors);
        if (cheapest >= 0)
        {
            const uint32_t ends = past.blocks[first + cheapest].ends;
            const float otherBits = bits[cheapest];
            uint32_t indices;
            GetErrors(pixels, GetPalette(ends, part.bDxt1), errors);
            float error = FindIndices(errors, indices);
            Try(ends, indices, error, BITS_HALF + otherBits, 0);
            if (error * scale + otherBits + BITS_REPEAT_LAST < bestCost)
            {
                GetIndexErrors(errors, indexErrors);
                for (int i = 0; i < count; i++)
                    indicesErrors[i] = GetError(indexErrors, past.blocks[first + i].indices);
                cheapest = FindCheapest(indicesErrors);
                if (cheapest >= 0)
                    Try(ends, past.blocks[first + cheapest].indices, indicesErrors[cheapest], otherBits + bits[cheapest], 0);
            }
        }

        // someone's block as a whole
        for (int i = 0; i < count; i++)
            costs[i] = Max(endsErrors[i], leastErrors[i]) * scale + bits[i];
        for (int k = count - 1; k >= 0; k--)
        {
            if (costs[k] < bestCost && endsErrors[k] <= maxError)
            {
                const int i = first + k;
                const Block& other = past.blocks[i];
                // what a pixel with one index costs with another
                float indexCosts[16];
                for (int j = 0; j < 16; j++)
                {
                    float r = palette.colors[0][j >> 2] - past.colors[0][j & 3][i], g = palette.colors[1][j >> 2] - past.colors[1][j & 3][i],
                          b = palette.colors[2][j >> 2] - past.colors[2][j & 3][i];
                    indexCosts[j] = r * r + g * g + b * b;
                }
                if (palette.bTransparent || past.noTransparent[i] == 0.0f)
                {
                    bool bOtherTransparent = past.noTransparent[i] == 0.0f;
                    for (int j = 0; j < 16; j++)
                    {
                        bool bA = palette.bTransparent && j >> 2 == 3, bB = bOtherTransparent && (j & 3) == 3;
                        if (bA || bB)
                            indexCosts[j] = bA == bB ? 0.0f : FORBIDDEN;
                    }
                }
                float sums[4] = {};
                for (int j = 0; j < 32; j += 8)
                {
                    uint32_t a = original.indices >> j, b = other.indices >> j;
                    sums[0] += indexCosts[(a & 3) << 2 | (b & 3)];
                    sums[1] += indexCosts[(a >> 2 & 3) << 2 | (b >> 2 & 3)];
                    sums[2] += indexCosts[(a >> 4 & 3) << 2 | (b >> 4 & 3)];
                    sums[3] += indexCosts[(a >> 6 & 3) << 2 | (b >> 6 & 3)];
                }
                Try(other.ends, other.indices, sums[0] + sums[1] + sums[2] + sums[3], bits[k], n - i);
            }
        }

        // someone's indices with ends made for them
        for (uint32_t indices : {closestIndices, best.indices})
        {
            uint32_t ends;
            if (indices == original.indices || BITS_NEW_ENDS >= bestCost || !FitEnds(pixels, indices, palette.bTransparent, ends))
                continue;
            GetErrors(pixels, GetPalette(ends, part.bDxt1), errors);
            Try(ends, indices, GetError(errors, indices), BITS_NEW_ENDS, 0);
        }

        if (bestDist)
            lastDist = bestDist;
        WriteLE32(pBlock, best.ends);
        WriteLE32(pBlock + 4, best.indices);

        const Palette bestPalette = GetPalette(best.ends, part.bDxt1);
        GetQuarters(GetPixels(bestPalette, best.indices), quarters);
        past.Set(n, best, bestPalette, quarters);
    }
}

static void FindTextureParts(uint8_t* pFile, size_t posn, size_t end, size_t cutSize, std::vector<RdoPart>& parts)
{
    if (posn + CHUNK_HEADER_SIZE + NATIVE_HEADER_SIZE > end || ReadLE32(pFile + posn) != CHUNK_STRUCT)
        return;
    const uint8_t* pNative = pFile + posn + CHUNK_HEADER_SIZE;
    bool bDxt1 = !memcmp(pNative + 76, "DXT1", 4);
    if (ReadLE32(pNative) != PLATFORM_D3D9 || (!bDxt1 && memcmp(pNative + 76, "DXT3", 4) != 0 && memcmp(pNative + 76, "DXT5", 4) != 0))
        return;
    int width = pNative[80] | pNative[81] << 8, height = pNative[82] | pNative[83] << 8, numLevels = pNative[85];
    size_t stride = bDxt1 ? 8 : 16;
    posn += CHUNK_HEADER_SIZE + NATIVE_HEADER_SIZE;
    for (int i = 0; i < numLevels && posn + 4 <= end; i++, width /= 2, height /= 2)
    {
        size_t size = ReadLE32(pFile + posn);
        posn += 4;
        if (size > end - posn || width < MIN_TEXTURE_SIZE || height < MIN_TEXTURE_SIZE || size != (size_t)((width + 3) / 4) * ((height + 3) / 4) * stride)
            return;
        // a repeat of what's in another frame gives nothing
        for (size_t levelEnd = posn + size; posn < levelEnd;)
        {
            size_t cut = std::min((posn / cutSize + 1) * cutSize, levelEnd);
            size_t numBlocks = (cut - posn + stride - 1) / stride;
            parts.push_back({pFile + posn, numBlocks, bDxt1});
            posn += numBlocks * stride;
        }
    }
}

void RdoFindParts(uint8_t* pFile, size_t size, size_t cutSize, std::vector<RdoPart>& parts)
{
    if (size < CHUNK_HEADER_SIZE || ReadLE32(pFile) != CHUNK_TEX_DICTIONARY)
        return;
    size_t end = std::min(size, CHUNK_HEADER_SIZE + (size_t)ReadLE32(pFile + 4));
    for (size_t posn = CHUNK_HEADER_SIZE; posn + CHUNK_HEADER_SIZE <= end;)
    {
        uint32_t type = ReadLE32(pFile + posn);
        size_t chunkSize = ReadLE32(pFile + posn + 4);
        posn += CHUNK_HEADER_SIZE;
        if (chunkSize > end - posn)
            return;
        if (type == CHUNK_TEXTURE_NATIVE)
            FindTextureParts(pFile, posn, posn + chunkSize, cutSize, parts);
        posn += chunkSize;
    }
}
