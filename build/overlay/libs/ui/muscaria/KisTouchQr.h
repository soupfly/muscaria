/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef KIS_TOUCH_QR_H
#define KIS_TOUCH_QR_H

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

/**
 * A small QR code maker for the QR code effect (8g): byte mode, error correction level M,
 * versions 1 to 10 (up to 213 bytes), with the mask chosen by the usual penalty rules.
 * Written from the QR code standard (ISO/IEC 18004). No Qt, so it can be tested alone.
 */
namespace MuscariaQr {

/// Rows of modules, true for dark; empty when the text is too long.
using Matrix = std::vector<std::vector<bool>>;

namespace detail {

inline int rawDataModules(int ver)
{
    int result = (16 * ver + 128) * ver + 64;
    if (ver >= 2) {
        const int numAlign = ver / 7 + 2;
        result -= (25 * numAlign - 10) * numAlign - 55;
        if (ver >= 7) result -= 36;
    }
    return result;
}

// Level M, versions 1..10.
const int ECC_PER_BLOCK[11] = {0, 10, 16, 26, 18, 24, 16, 18, 22, 22, 26};
const int BLOCKS[11] = {0, 1, 1, 1, 2, 2, 4, 4, 4, 5, 5};

inline int dataCodewords(int ver)
{
    return rawDataModules(ver) / 8 - ECC_PER_BLOCK[ver] * BLOCKS[ver];
}

inline uint8_t gfMul(uint8_t x, uint8_t y)
{
    int z = 0;
    for (int i = 7; i >= 0; --i) {
        z = (z << 1) ^ ((z >> 7) * 0x11D);
        z ^= ((y >> i) & 1) * x;
    }
    return uint8_t(z);
}

inline std::vector<uint8_t> rsDivisor(int degree)
{
    std::vector<uint8_t> result(degree, 0);
    result[degree - 1] = 1;
    uint8_t root = 1;
    for (int i = 0; i < degree; ++i) {
        for (int j = 0; j < degree; ++j) {
            result[j] = gfMul(result[j], root);
            if (j + 1 < degree) result[j] ^= result[j + 1];
        }
        root = gfMul(root, 0x02);
    }
    return result;
}

inline std::vector<uint8_t> rsRemainder(const std::vector<uint8_t> &data, const std::vector<uint8_t> &divisor)
{
    std::vector<uint8_t> result(divisor.size(), 0);
    for (uint8_t b : data) {
        const uint8_t factor = b ^ result[0];
        result.erase(result.begin());
        result.push_back(0);
        for (size_t i = 0; i < result.size(); ++i) result[i] ^= gfMul(divisor[i], factor);
    }
    return result;
}

inline std::vector<int> alignmentPositions(int ver)
{
    if (ver == 1) return {};
    const int numAlign = ver / 7 + 2;
    const int step = (ver * 4 + numAlign * 2 + 1) / (numAlign * 2 - 2) * 2;
    std::vector<int> result = {6};
    for (int i = 0, pos = ver * 4 + 10; i < numAlign - 1; ++i, pos -= step) result.insert(result.begin() + 1, pos);
    return result;
}

struct Grid {
    int size;
    Matrix modules;
    Matrix function;
    explicit Grid(int s) : size(s), modules(s, std::vector<bool>(s, false)), function(s, std::vector<bool>(s, false)) {}
    void set(int x, int y, bool dark)
    {
        modules[y][x] = dark;
        function[y][x] = true;
    }
};

inline void drawFormatBits(Grid &g, int mask)
{
    const int data = (0 << 3) | mask; // level M is 00
    int rem = data;
    for (int i = 0; i < 10; ++i) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
    const int bits = ((data << 10) | rem) ^ 0x5412;
    auto bit = [bits](int i) { return ((bits >> i) & 1) != 0; };
    for (int i = 0; i <= 5; ++i) g.set(8, i, bit(i));
    g.set(8, 7, bit(6));
    g.set(8, 8, bit(7));
    g.set(7, 8, bit(8));
    for (int i = 9; i < 15; ++i) g.set(14 - i, 8, bit(i));
    for (int i = 0; i < 8; ++i) g.set(g.size - 1 - i, 8, bit(i));
    for (int i = 8; i < 15; ++i) g.set(8, g.size - 15 + i, bit(i));
    g.set(8, g.size - 8, true);
}

inline void drawFunctionPatterns(Grid &g, int ver)
{
    const int size = g.size;
    for (int i = 0; i < size; ++i) {
        g.set(6, i, i % 2 == 0);
        g.set(i, 6, i % 2 == 0);
    }
    auto finder = [&g, size](int cx, int cy) {
        for (int dy = -4; dy <= 4; ++dy) {
            for (int dx = -4; dx <= 4; ++dx) {
                const int dist = std::max(std::abs(dx), std::abs(dy));
                const int x = cx + dx, y = cy + dy;
                if (x >= 0 && x < size && y >= 0 && y < size) g.set(x, y, dist != 2 && dist != 4);
            }
        }
    };
    finder(3, 3);
    finder(size - 4, 3);
    finder(3, size - 4);
    const std::vector<int> pos = alignmentPositions(ver);
    const int n = int(pos.size());
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            if ((i == 0 && j == 0) || (i == 0 && j == n - 1) || (i == n - 1 && j == 0)) continue;
            for (int dy = -2; dy <= 2; ++dy) {
                for (int dx = -2; dx <= 2; ++dx) {
                    g.set(pos[i] + dx, pos[j] + dy, std::max(std::abs(dx), std::abs(dy)) != 1);
                }
            }
        }
    }
    drawFormatBits(g, 0); // placeholder, redrawn with the chosen mask
    if (ver >= 7) {
        int rem = ver;
        for (int i = 0; i < 12; ++i) rem = (rem << 1) ^ ((rem >> 11) * 0x1F25);
        const long bits = (long(ver) << 12) | rem;
        for (int i = 0; i < 18; ++i) {
            const bool b = ((bits >> i) & 1) != 0;
            const int a = size - 11 + i % 3, c = i / 3;
            g.set(a, c, b);
            g.set(c, a, b);
        }
    }
}

inline bool maskBit(int mask, int x, int y)
{
    switch (mask) {
    case 0: return (x + y) % 2 == 0;
    case 1: return y % 2 == 0;
    case 2: return x % 3 == 0;
    case 3: return (x + y) % 3 == 0;
    case 4: return (x / 3 + y / 2) % 2 == 0;
    case 5: return x * y % 2 + x * y % 3 == 0;
    case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
    default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
    }
}

inline void applyMask(Grid &g, int mask)
{
    for (int y = 0; y < g.size; ++y) {
        for (int x = 0; x < g.size; ++x) {
            if (!g.function[y][x] && maskBit(mask, x, y)) g.modules[y][x] = !g.modules[y][x];
        }
    }
}

inline long penalty(const Matrix &m)
{
    const int size = int(m.size());
    long result = 0;
    auto line = [&](bool rows) {
        for (int a = 0; a < size; ++a) {
            int run = 0;
            bool colour = false;
            std::vector<bool> seq;
            for (int b = 0; b < size; ++b) {
                const bool v = rows ? m[a][b] : m[b][a];
                seq.push_back(v);
                if (b == 0 || v != colour) {
                    if (run >= 5) result += 3 + (run - 5);
                    colour = v;
                    run = 1;
                } else {
                    ++run;
                }
            }
            if (run >= 5) result += 3 + (run - 5);
            // Finder-like 1:1:3:1:1 with four light modules on one side.
            static const bool pat[7] = {true, false, true, true, true, false, true};
            for (int b = 0; b + 7 <= size; ++b) {
                bool match = true;
                for (int k = 0; k < 7 && match; ++k) match = seq[b + k] == pat[k];
                if (!match) continue;
                bool before = true, after = true;
                for (int k = 1; k <= 4; ++k) {
                    if (b - k >= 0 && seq[b - k]) before = false;
                    if (b + 6 + k < size && seq[b + 6 + k]) after = false;
                }
                if (before || after) result += 40;
            }
        }
    };
    line(true);
    line(false);
    int dark = 0;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            if (m[y][x]) ++dark;
            if (x + 1 < size && y + 1 < size && m[y][x] == m[y][x + 1] && m[y][x] == m[y + 1][x] && m[y][x] == m[y + 1][x + 1]) result += 3;
        }
    }
    const int total = size * size;
    const int k = (std::abs(dark * 20 - total * 10) + total - 1) / total - 1;
    result += std::max(0, k) * 10;
    return result;
}

} // namespace detail

inline Matrix encode(const std::string &text, int forceMask = -1)
{
    using namespace detail;
    const int len = int(text.size());
    int ver = 0;
    for (int v = 1; v <= 10; ++v) {
        const int ccBits = v < 10 ? 8 : 16;
        if (4 + ccBits + 8 * len <= dataCodewords(v) * 8) {
            ver = v;
            break;
        }
    }
    if (!ver) return {};

    // The data bits.
    std::vector<bool> bits;
    auto put = [&bits](long value, int n) {
        for (int i = n - 1; i >= 0; --i) bits.push_back(((value >> i) & 1) != 0);
    };
    put(0x4, 4);
    put(len, ver < 10 ? 8 : 16);
    for (unsigned char c : text) put(c, 8);
    const int capacity = dataCodewords(ver) * 8;
    put(0, std::min(4, capacity - int(bits.size())));
    put(0, (8 - int(bits.size()) % 8) % 8);
    for (uint8_t pad = 0xEC; int(bits.size()) < capacity; pad ^= 0xEC ^ 0x11) put(pad, 8);
    std::vector<uint8_t> data(bits.size() / 8, 0);
    for (size_t i = 0; i < bits.size(); ++i) {
        if (bits[i]) data[i >> 3] |= uint8_t(1 << (7 - (i & 7)));
    }

    // Error correction, in blocks, interleaved.
    const int numBlocks = BLOCKS[ver];
    const int eccLen = ECC_PER_BLOCK[ver];
    const int raw = rawDataModules(ver) / 8;
    const int numShort = numBlocks - raw % numBlocks;
    const int shortLen = raw / numBlocks;
    const std::vector<uint8_t> divisor = rsDivisor(eccLen);
    std::vector<std::vector<uint8_t>> blocks;
    for (int i = 0, k = 0; i < numBlocks; ++i) {
        const int datLen = shortLen - eccLen + (i < numShort ? 0 : 1);
        std::vector<uint8_t> dat(data.begin() + k, data.begin() + k + datLen);
        k += datLen;
        const std::vector<uint8_t> ecc = rsRemainder(dat, divisor);
        if (i < numShort) dat.push_back(0);
        dat.insert(dat.end(), ecc.begin(), ecc.end());
        blocks.push_back(dat);
    }
    std::vector<uint8_t> all;
    for (size_t i = 0; i < blocks[0].size(); ++i) {
        for (int j = 0; j < numBlocks; ++j) {
            if (int(i) != shortLen - eccLen || j >= numShort) all.push_back(blocks[j][i]);
        }
    }

    // Place them.
    Grid g(ver * 4 + 17);
    drawFunctionPatterns(g, ver);
    size_t bit = 0;
    for (int right = g.size - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        for (int vert = 0; vert < g.size; ++vert) {
            for (int j = 0; j < 2; ++j) {
                const int x = right - j;
                const bool upward = ((right + 1) & 2) == 0;
                const int y = upward ? g.size - 1 - vert : vert;
                if (!g.function[y][x] && bit < all.size() * 8) {
                    g.modules[y][x] = ((all[bit >> 3] >> (7 - (bit & 7))) & 1) != 0;
                    ++bit;
                }
            }
        }
    }

    int best = 0;
    long bestPenalty = -1;
    for (int mask = 0; mask < 8; ++mask) {
        Grid t = g;
        applyMask(t, mask);
        drawFormatBits(t, mask);
        const long p = penalty(t.modules);
        if (bestPenalty < 0 || p < bestPenalty) {
            bestPenalty = p;
            best = mask;
        }
    }
    if (forceMask >= 0) best = forceMask;
    applyMask(g, best);
    drawFormatBits(g, best);
    return g.modules;
}

} // namespace MuscariaQr

#endif
