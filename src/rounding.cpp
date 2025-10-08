#include "rounding.hpp"

int64_t iabs64(int64_t x) { if (x < 0) return -x; return x; }


int64_t round_div_to_int(int64_t q, int64_t r, int64_t d, int32_t round_type) {
    if (r == 0) return q;
    int32_t s = 0;
    if (q != 0) s = (q > 0) - (q < 0);
    else s = ((r > 0) - (r < 0)) * ((d > 0) - (d < 0));
    if (round_type == 0) return q;
    if (round_type == 1) {
        int64_t tr = iabs64(r) << 1;
        int64_t ad = iabs64(d);
        if (tr > ad) return q + s;
        if (tr < ad) return q;
        if (q & 1LL) return q + s;
        return q;
    }
    if (round_type == 2) return (s > 0) ? (q + 1) : q;
    return (s < 0) ? (q - 1) : q;
}
