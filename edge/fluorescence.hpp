#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace dental {
// Example thresholds for bench tests only. Calibrate with the actual camera.
struct Rules {
    int red_min = 60;
    int rg_percent = 130;
    int bg_delta = 10;
    int rb_max_percent = 220;
    int glare_min = 240;
    int votes = 5;
};

struct Counts { uint32_t valid, raw, clean; };

template<int W = 320, int H = 240>
class Scanner {
    static_assert(W > 0 && H > 0, "Empty frame");
    uint8_t rows[3][W + 2];
    static void mark(uint8_t* mask, size_t i) {
        if (mask) mask[i >> 3] |= uint8_t(1u << (i & 7));
    }
public:
    static constexpr size_t bytes = (size_t(W) * H + 7) / 8;
    // Packed RGB565, no stride. ROI is half-open. Supply separate buffers
    // of at least bytes each, or nullptr for counts only.
    bool scan(const uint8_t* frame, size_t length, bool high_first,
              int left, int top, int right, int bottom, const Rules& t,
              Counts& count, uint8_t* raw = nullptr, uint8_t* clean = nullptr) {
        if (!frame || length != size_t(W)*H*2 || left < 0 || top < 0 ||
            right > W || bottom > H || left >= right || top >= bottom ||
            (raw && raw == clean) || t.votes < 1 || t.votes > 9) return false;
        count = Counts{0,0,0};
        if (raw) memset(raw, 0, bytes);
        if (clean) memset(clean, 0, bytes);
        memset(rows, 0, sizeof rows);
        for (int y = top; y <= bottom; ++y) {
            uint8_t* next = rows[y % 3];
            memset(next, 0, W+2);
            if (y < bottom) for (int x = left; x < right; ++x) {
                const size_t i = size_t(y)*W+x;
                const uint8_t* p = frame + 2*i;
                const int word = (int(p[high_first ? 0 : 1]) << 8) | p[high_first ? 1 : 0];
                const int r = (word >> 11)*255/31;
                const int g = ((word >> 5)&63)*255/63;
                const int b = (word&31)*255/31;
                if (r >= t.glare_min && g >= t.glare_min && b >= t.glare_min) continue;
                ++count.valid;
                if (r >= t.red_min && 100*r >= t.rg_percent*g &&
                    b-g >= t.bg_delta && 100*r <= t.rb_max_percent*b) {
                    next[x+1] = 1;
                    ++count.raw;
                    mark(raw, i);
                }
            }
            // Emit the previous row after its lower neighbour is known.
            if (y == top) continue;
            for (int x = left; x < right; ++x) {
                if (!rows[(y+2)%3][x+1]) continue;
                int votes = 0;
                for (const auto& row : rows)
                    votes += row[x] + row[x+1] + row[x+2];
                if (votes >= t.votes) {
                    ++count.clean;
                    mark(clean, size_t(y-1)*W+x);
                }
            }
        }
        return true;
    }
};
} // namespace dental
