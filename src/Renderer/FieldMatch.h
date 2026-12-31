#pragma once
// How much a picture woven from two fields combs, for inverse telecine.
// Ported from FFmpeg's vf_fieldmatch.c (luma only, 8 bit):
//   Copyright (c) 2012 Fredrik Mellbin, Copyright (c) 2013 Clément Bœsch
//   GNU Lesser General Public License 2.1 or later
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

class FieldMatch
{
  public:
    struct Picture
    {
        const uint8_t* data = nullptr;
        int pitch = 0;
    };

  private:
    int width = 0, height = 0;
    std::vector<uint8_t> mask;
    std::vector<int> blocks;

  public:
    void Resize(int w, int h)
    {
        if (w == width && h == height)
            return;
        width = w;
        height = h;
        mask.assign(size_t(w) * h, 0);
        blocks.assign(size_t(w / 16 + 2) * (h / 16 + 2) * 4, 0);
    }

    // Most combed pixels in any 16x16 block of the picture woven from the even
    // rows of `even` and the odd rows of `odd`; over about 80 it shows.
    int CombedScore(Picture even, Picture odd)
    {
        constexpr int Threshold = 9;
        std::fill(mask.begin(), mask.end(), uint8_t(0));
        const auto row = [&](int y)
        {
            const auto& from = y & 1 ? odd : even;
            return from.data + size_t(y) * from.pitch;
        };
        for (int y = 2; y < height - 2; y++)
        {
            const uint8_t *a = row(y - 2), *b = row(y - 1), *c = row(y), *d = row(y + 1), *e = row(y + 2);
            uint8_t* out = mask.data() + size_t(y) * width;
            for (int x = 0; x < width; x++)
                out[x] = uint8_t((std::abs(c[x] - b[x]) > Threshold) & (std::abs(c[x] - d[x]) > Threshold) &
                                 (std::abs(4 * c[x] - 3 * (b[x] + d[x]) + a[x] + e[x]) > Threshold * 6));
        }
        // Four grids, each shifted by half a block.
        std::fill(blocks.begin(), blocks.end(), 0);
        const int across = width / 16 + 2;
        for (int y = 1; y < height - 1; y++)
        {
            const uint8_t* m = mask.data() + size_t(y) * width;
            int* own = blocks.data() + size_t(y / 16) * across * 4;
            int* low = blocks.data() + size_t((y + 8) / 16) * across * 4;
            for (int x = 0; x < width; x++)
                if (m[x] && m[x - width] && m[x + width])
                {
                    own[x / 16 * 4]++;
                    own[(x + 8) / 16 * 4 + 1]++;
                    low[x / 16 * 4 + 2]++;
                    low[(x + 8) / 16 * 4 + 3]++;
                }
        }
        return *std::max_element(blocks.begin(), blocks.end());
    }

    // Mean difference (0-255) of one field between two pictures, and the
    // largest one of any 32x32 area: a repeated field differs nowhere.
    struct Change
    {
        double mean = 0, area = 0;
    };

    Change FieldChange(Picture a, Picture b, bool top)
    {
        Change out;
        double total = 0;
        int areas = 0;
        for (int y0 = 0; y0 + 32 <= height; y0 += 32)
            for (int x0 = 0; x0 + 32 <= width; x0 += 32)
            {
                int sum = 0;
                for (int y = y0 + (top ? 0 : 1); y < y0 + 32; y += 2)
                {
                    const uint8_t* p = a.data + size_t(y) * a.pitch + x0;
                    const uint8_t* q = b.data + size_t(y) * b.pitch + x0;
                    for (int x = 0; x < 32; x++)
                        sum += std::abs(int(p[x]) - int(q[x]));
                }
                const double mean = sum / 512.;
                total += mean;
                areas++;
                out.area = std::max(out.area, mean);
            }
        out.mean = areas ? total / areas : 0;
        return out;
    }
};
