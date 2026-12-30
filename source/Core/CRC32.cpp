#include "CRC32.h"

#include "CpuInfo.h"
#include "Platform/common.h"

#include <string.h>

#if defined(ARCH_X64)
#include <immintrin.h>
#elif defined(__ARM_FEATURE_CRC32)
#include <arm_acle.h>
#endif

#if defined(ARCH_X64) && !defined(COMPILER_MSVC)
#define TARGET_PCLMUL __attribute__((target("pclmul,sse4.1")))
#else
#define TARGET_PCLMUL
#endif

static const uint32 POLYNOMIAL = 0xedb88320;

struct SCrcTables
{
    uint32 a[8][256];
};

static constexpr SCrcTables MakeTables()
{
    SCrcTables tables = {};
    for (uint32 i = 0; i < 256; i++)
    {
        uint32 crc = i;
        for (int32 bit = 0; bit < 8; bit++)
            crc = (crc >> 1) ^ (crc & 1 ? POLYNOMIAL : 0);
        tables.a[0][i] = crc;
    }
    for (uint32 i = 0; i < 256; i++)
    {
        for (int32 t = 1; t < 8; t++)
            tables.a[t][i] = (tables.a[t - 1][i] >> 8) ^ tables.a[0][tables.a[t - 1][i] & 0xff];
    }
    return tables;
}

static constexpr SCrcTables s_tables = MakeTables();

// optimisation: 8 bytes at a time by 8 tables. it and the ones below take and give the crc before its last inversion
static uint32 Update(uint32 crc, const uint8* pData, size_t size)
{
    const auto& a = s_tables.a;
    for (; size >= 8; size -= 8, pData += 8)
    {
        uint32 low, high;
        memcpy(&low, pData, 4);
        memcpy(&high, pData + 4, 4);
        low ^= crc;
        crc = a[7][low & 0xff] ^ a[6][(low >> 8) & 0xff] ^ a[5][(low >> 16) & 0xff] ^ a[4][low >> 24] ^ a[3][high & 0xff] ^ a[2][(high >> 8) & 0xff] ^ a[1][(high >> 16) & 0xff] ^
              a[0][high >> 24];
    }
    for (; size > 0; size--, pData++)
        crc = a[0][(crc ^ *pData) & 0xff] ^ (crc >> 8);
    return crc;
}

#if defined(ARCH_X64)

static const size_t FOLD_LEAST_SIZE = 64;

TARGET_PCLMUL static inline __m128i Load(const uint8* pData)
{
    return _mm_loadu_si128((const __m128i*)pData);
}

TARGET_PCLMUL static inline __m128i Fold(__m128i x, __m128i k, __m128i next)
{
    return _mm_xor_si128(_mm_xor_si128(_mm_clmulepi64_si128(x, k, 0x00), _mm_clmulepi64_si128(x, k, 0x11)), next);
}

// optimisation: carry-less multiplications fold 64 bytes at a time. intel's "Fast CRC Computation for Generic Polynomials
// Using PCLMULQDQ Instruction", the constants are from there. the size is a multiple of 16, FOLD_LEAST_SIZE or more
TARGET_PCLMUL static uint32 UpdateFolding(uint32 crc, const uint8* pData, size_t size)
{
    const __m128i k1k2 = _mm_set_epi64x(0x01c6e41596, 0x0154442bd4);
    const __m128i k3k4 = _mm_set_epi64x(0x00ccaa009e, 0x01751997d0);
    const __m128i k5 = _mm_set_epi64x(0, 0x0163cd6124);
    const __m128i polynomial = _mm_set_epi64x(0x01f7011641, 0x01db710641);
    const __m128i mask = _mm_setr_epi32(~0, 0, ~0, 0);

    __m128i x0 = _mm_xor_si128(Load(pData), _mm_cvtsi32_si128((int32)crc));
    __m128i x1 = Load(pData + 16);
    __m128i x2 = Load(pData + 32);
    __m128i x3 = Load(pData + 48);
    pData += 64;
    size -= 64;
    for (; size >= 64; size -= 64, pData += 64)
    {
        x0 = Fold(x0, k1k2, Load(pData));
        x1 = Fold(x1, k1k2, Load(pData + 16));
        x2 = Fold(x2, k1k2, Load(pData + 32));
        x3 = Fold(x3, k1k2, Load(pData + 48));
    }
    x0 = Fold(x0, k3k4, x1);
    x0 = Fold(x0, k3k4, x2);
    x0 = Fold(x0, k3k4, x3);
    for (; size >= 16; size -= 16, pData += 16)
        x0 = Fold(x0, k3k4, Load(pData));

    // 128 bits to 64, then to 32
    x0 = _mm_xor_si128(_mm_srli_si128(x0, 8), _mm_clmulepi64_si128(x0, k3k4, 0x10));
    x0 = _mm_xor_si128(_mm_srli_si128(x0, 4), _mm_clmulepi64_si128(_mm_and_si128(x0, mask), k5, 0x00));
    __m128i t = _mm_and_si128(_mm_clmulepi64_si128(_mm_and_si128(x0, mask), polynomial, 0x10), mask);
    t = _mm_clmulepi64_si128(t, polynomial, 0x00);
    return (uint32)_mm_extract_epi32(_mm_xor_si128(x0, t), 1);
}

#elif defined(__ARM_FEATURE_CRC32)

// optimisation: arm has instructions for this very crc
static uint32 UpdateArm(uint32 crc, const uint8* pData, size_t size)
{
    for (; size >= 8; size -= 8, pData += 8)
    {
        uint64 value;
        memcpy(&value, pData, 8);
        crc = __crc32d(crc, value);
    }
    for (; size > 0; size--, pData++)
        crc = __crc32b(crc, *pData);
    return crc;
}

#endif

uint32 CRC32::Get(const void* pData, size_t size, uint32 crc)
{
    const uint8* pBytes = (const uint8*)pData;
    crc = ~crc;
#if defined(ARCH_X64)
    static const bool s_bFolds = CCpuInfo::HasPCLMUL();
    if (s_bFolds && size >= FOLD_LEAST_SIZE)
    {
        const size_t folded = size & ~(size_t)15;
        crc = UpdateFolding(crc, pBytes, folded);
        pBytes += folded;
        size -= folded;
    }
    return ~Update(crc, pBytes, size);
#elif defined(__ARM_FEATURE_CRC32)
    return ~UpdateArm(crc, pBytes, size);
#else
    return ~Update(crc, pBytes, size);
#endif
}
