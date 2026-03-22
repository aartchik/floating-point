#include <cstdint>
#include "operation.hpp"
#include <cstddef>
#include "rounding.hpp"
#include "big_int.hpp"

int32_t raw_bits_e(char fmt) { if (fmt == 'h') return 5; return 8; }
int32_t raw_bits_f(char fmt) { if (fmt == 'h') return 10; return 23; }
int32_t raw_bits_bias(char fmt) { if (fmt == 'h') return 15; return 127; }
int32_t raw_width(char fmt) { if (fmt == 'h') return 16; return 32; }

uint32_t raw_emask(char fmt) { return (1u << raw_bits_e(fmt)) - 1u; }
uint32_t raw_fmask(char fmt) {
    int32_t ff = raw_bits_f(fmt);
    if (ff >= 32) return ~0u;
    return (1u << ff) - 1u;
}

uint32_t op_pack_raw(char fmt, bool s, uint32_t e, uint32_t f);
uint32_t op_make_inf(char fmt, bool s);
uint32_t op_make_nan(char fmt);
uint32_t op_make_maxfinite(char fmt, bool s);
uint32_t op_make_zero(char fmt, bool s);

template <size_t N>
BigInt<N> op_big_shift_right_sticky(const BigInt<N>& x, int32_t sh) {
    if (sh <= 0) return x << size_t(-sh);

    if (sh >= static_cast<int32_t>(N)) {
        return x.is_zero() ? BigInt<N>(0) : BigInt<N>(1);
    }

    BigInt<N> r = x >> size_t(sh);

    bool sticky = false;
    for (int32_t i = 0; i < sh; ++i) {
        if (x.get_bit(i)) {
            sticky = true;
            break;
        }
    }

    if (sticky) {
        r.set_bit(0, true);
    }

    return r;
}


template <size_t N>
uint32_t op_big_to_float(char fmt, bool sign, const BigInt<N>& val, int32_t e2, int32_t round_type) {
    if (val.is_zero()) {
        if (round_type == 3) return op_make_zero(fmt, true);
        return op_make_zero(fmt, false);
    }

    int32_t ff = raw_bits_f(fmt);
    int32_t B = raw_bits_bias(fmt);

    int hb = val.highest_bit();
    int32_t exp_unbiased = e2 + hb;

    if (exp_unbiased > B) {
        if (round_type == 1) return op_make_inf(fmt, sign);
        if (round_type == 0) return op_make_maxfinite(fmt, sign);
        if (round_type == 2) return sign ? op_make_maxfinite(fmt, true) : op_make_inf(fmt, false);
        return sign ? op_make_inf(fmt, true) : op_make_maxfinite(fmt, false);
    }

    if (exp_unbiased >= 1 - B) {
        int shift = hb - ff;
        BigInt<N> shifted;
        bool g = false, r = false, s = false;

        if (shift > 0) {
            shifted = val >> shift;
            if (shift >= 1) g = val.get_bit(shift - 1);
            if (shift >= 2) r = val.get_bit(shift - 2);
            for (int i = 0; i < shift - 2; ++i) {
                if (val.get_bit(i)) { s = true; break; }
            }
        }
        else {
            shifted = val << size_t(-shift);
        }

        uint64_t base = shifted.w[0];
        bool any = g || r || s;

        if (round_type == 1) {
            if (g && (r || s || (base & 1ULL))) ++base;
        }
        else if (round_type == 2) {
            if (!sign && any) ++base;
        }
        else if (round_type == 3) {
            if (sign && any) ++base;
        }

        if (base >= (1ULL << (ff + 1))) {
            base >>= 1;
            ++exp_unbiased;
            if (exp_unbiased > B) {
                if (round_type == 1) return op_make_inf(fmt, sign);
                if (round_type == 0) return op_make_maxfinite(fmt, sign);
                if (round_type == 2) return sign ? op_make_maxfinite(fmt, true) : op_make_inf(fmt, false);
                return sign ? op_make_inf(fmt, true) : op_make_maxfinite(fmt, false);
            }
        }

        uint32_t e_raw = uint32_t(exp_unbiased + B);
        uint32_t frac = uint32_t(base - (1ULL << ff));
        return op_pack_raw(fmt, sign, e_raw, frac);
    }

    int32_t sub_e2 = 1 - B - ff;
    int32_t sh = sub_e2 - e2;

    BigInt<N> shifted;
    bool g = false, r = false, s = false;

    if (sh > 0) {
        shifted = val >> size_t(sh);

        if (sh >= 1) g = val.get_bit(sh - 1);
        if (sh >= 2) r = val.get_bit(sh - 2);
        for (int32_t i = 0; i < sh - 2; ++i) {
            if (val.get_bit(i)) {
                s = true;
                break;
            }
        }
    }
    else if (sh < 0) {
        shifted = val << size_t(-sh);
    }
    else {
        shifted = val;
    }

    uint64_t base = shifted.w[0];
    bool any = g || r || s;

    if (round_type == 1) {
        if (g && (r || s || (base & 1ULL))) ++base;
    }
    else if (round_type == 2) {
        if (!sign && any) ++base;
    }
    else if (round_type == 3) {
        if (sign && any) ++base;
    }

    if (base >= (1ULL << ff)) {
        return op_pack_raw(fmt, sign, 1u, 0u);
    }

    if (base == 0) {
        if (round_type == 3) return op_make_zero(fmt, true);
        return op_make_zero(fmt, false);
    }

    return op_pack_raw(fmt, sign, 0u, uint32_t(base));
}

template <size_t N>
BigInt<N> op_get_significand_big(char fmt, uint32_t e, uint32_t f) {
    BigInt<N> m;
    int32_t ff = raw_bits_f(fmt);

    uint64_t sig = 0;
    if (e != 0) sig = (uint64_t(1) << ff) | f;
    else sig = f;

    m = BigInt<N>(sig);
    return m;
}

int32_t op_get_e2(char fmt, uint32_t e) {
    int32_t ff = raw_bits_f(fmt);
    int32_t B = raw_bits_bias(fmt);

    if (e != 0) return int32_t(e) - B - ff;
    return 1 - B - ff;
}

int32_t op_ilog2_u64(uint64_t v) {
    int32_t p = -1;
    while (v) {
        v >>= 1;
        ++p;
    }
    return p;
}

void op_unpack(char fmt, uint32_t x, bool& s, bool& z, bool& inf, bool& nan, uint32_t& e, uint32_t& f) {
    if (fmt == 'h') x &= 0xFFFFu;
    int32_t W = raw_width(fmt);
    int32_t ff = raw_bits_f(fmt);
    uint32_t em = raw_emask(fmt);
    s = (x >> (W - 1)) != 0;
    e = (x >> ff) & em;
    f = x & raw_fmask(fmt);
    nan = (e == em && f != 0);
    inf = (e == em && f == 0);
    z = (e == 0 && f == 0);
}

uint32_t op_quiet_nan(char fmt, uint32_t x) {
    uint32_t qbit = 1u << (raw_bits_f(fmt) - 1);
    x |= qbit;
    if (fmt == 'h') x &= 0xFFFFu;
    return x;
}

uint32_t op_propagate_nan2(char fmt, uint32_t a, uint32_t b) {
    bool sa, za, ia, na; uint32_t ea, fa;
    bool sb, zb, ib, nb; uint32_t eb, fb;
    op_unpack(fmt, a, sa, za, ia, na, ea, fa);
    op_unpack(fmt, b, sb, zb, ib, nb, eb, fb);

    if (na) return op_quiet_nan(fmt, a);
    if (nb) return op_quiet_nan(fmt, b);
    return 0;
}

uint32_t op_propagate_nan3(char fmt, uint32_t a, uint32_t b, uint32_t c) {
    bool sa, za, ia, na; uint32_t ea, fa;
    bool sb, zb, ib, nb; uint32_t eb, fb;
    bool sc, zc, ic, nc; uint32_t ec, fc;

    op_unpack(fmt, a, sa, za, ia, na, ea, fa);
    op_unpack(fmt, b, sb, zb, ib, nb, eb, fb);
    op_unpack(fmt, c, sc, zc, ic, nc, ec, fc);

    if (na) return op_quiet_nan(fmt, a);
    if (nb) return op_quiet_nan(fmt, b);
    if (nc) return op_quiet_nan(fmt, c);
    return 0;
}

uint32_t op_pack_raw(char fmt, bool s, uint32_t e, uint32_t f) {
    int32_t ff = raw_bits_f(fmt);
    int32_t W = raw_width(fmt);
    uint32_t sign = s ? (1u << (W - 1)) : 0u;
    uint32_t v = sign | (e << ff) | (f & raw_fmask(fmt));
    if (fmt == 'h') v &= 0xFFFFu;
    return v;
}

uint32_t op_make_inf(char fmt, bool s) { return op_pack_raw(fmt, s, raw_emask(fmt), 0); }

uint32_t op_make_nan(char fmt) {
    uint32_t qbit = 1u << (raw_bits_f(fmt) - 1);
    return op_pack_raw(fmt, false, raw_emask(fmt), qbit);
}

uint32_t op_make_maxfinite(char fmt, bool s) {
    uint32_t e = raw_emask(fmt) - 1u;
    uint32_t f = raw_fmask(fmt);
    return op_pack_raw(fmt, s, e, f);
}

uint32_t op_make_zero(char fmt, bool s) { return op_pack_raw(fmt, s, 0, 0); }

void op_to_M_e2(char fmt, uint32_t e, uint32_t f, uint64_t& M, int32_t& e2) {
    int32_t ff = raw_bits_f(fmt);
    int32_t B = raw_bits_bias(fmt);
    if (e != 0) {
        M = (uint64_t(1) << ff) | f;
        e2 = int32_t(e) - B - ff;
    }
    else {
        M = f;
        e2 = 1 - B - ff;
    }
}

uint64_t op_shift_with_grs(uint64_t m, int32_t d) {
    if (d <= 0) return (m << 3);
    if (d >= 128) return m ? 1u : 0u;
    uint64_t high = m >> d;
    uint64_t guard = ((m >> (d - 1)) & 1u);
    uint64_t roundb = (d >= 2) ? ((m >> (d - 2)) & 1u) : 0u;
    uint64_t sticky = 0u;
    if (d >= 3) {
        uint64_t mask = (uint64_t(1) << (d - 2)) - 1u;
        sticky = (m & mask) ? 1u : 0u;
    }
    return (high << 3) | (guard << 2) | (roundb << 1) | sticky;
}

uint64_t op_rshift1_ext(uint64_t ext) {
    uint64_t high = ext >> 3;
    uint64_t gnew = high & 1u;
    uint64_t high_sh = high >> 1;
    uint64_t oldg = (ext >> 2) & 1u;
    uint64_t oldr = (ext >> 1) & 1u;
    uint64_t olds = ext & 1u;
    uint64_t rnew = oldg;
    uint64_t snew = (oldr | olds) ? 1u : 0u;
    return (high_sh << 3) | (gnew << 2) | (rnew << 1) | snew;
}

uint64_t op_lshift1_ext(uint64_t ext) {
    uint64_t high = ext >> 3;
    uint64_t g = (ext >> 2) & 1u;
    uint64_t r = (ext >> 1) & 1u;
    uint64_t s = ext & 1u;
    uint64_t high2 = (high << 1) | g;
    uint64_t g2 = r;
    uint64_t r2 = s;
    uint64_t s2 = s;
    return (high2 << 3) | (g2 << 2) | (r2 << 1) | s2;
}

uint32_t op_pack_from_ext(char fmt, bool sign, int32_t exp2, uint64_t ext, int32_t round_type) {
    int32_t ff = raw_bits_f(fmt);
    int32_t fe = raw_bits_e(fmt);
    int32_t B = raw_bits_bias(fmt);
    uint32_t EXP_RAW_MAX = (1u << fe) - 1u;

    uint64_t high = ext >> 3;
    if (high == 0) {
        if (round_type == 3) return op_make_zero(fmt, true);
        return op_make_zero(fmt, false);
    }

    uint64_t H1 = uint64_t(1) << ff;
    uint64_t H2 = H1 << 1;

    while (high >= H2) {
        ext = op_rshift1_ext(ext);
        ++exp2;
        high = ext >> 3;
    }

    int32_t emin_norm_e2 = 1 - B - ff;

    if (exp2 < emin_norm_e2) {
        int32_t k = emin_norm_e2 - exp2;
        for (int32_t i = 0; i < k; i++) ext = op_rshift1_ext(ext);

        high = ext >> 3;
        uint64_t g = (ext >> 2) & 1u;
        uint64_t r = (ext >> 1) & 1u;
        uint64_t s = ext & 1u;

        uint64_t base = high;
        uint64_t any = (g | r | s);

        if (round_type == 1) {
            if (g && ((r | s) || (base & 1u))) base += 1u;
        }
        else if (round_type == 2) {
            if (!sign && any) base += 1u;
        }
        else if (round_type == 3) {
            if (sign && any) base += 1u;
        }
        if (base >= H1) {
            return op_pack_raw(fmt, sign, 1u, 0u);
        }
        return op_pack_raw(fmt, sign, 0u, uint32_t(base));
    }

    while (high < H1) {
        ext = op_lshift1_ext(ext);
        --exp2;
        high = ext >> 3;
        if (high == 0) {
            if (round_type == 3) return op_make_zero(fmt, true);
            return op_make_zero(fmt, false);
        }
    }

    int64_t e_raw = int64_t(exp2) + ff + B;
    if (e_raw >= int64_t(EXP_RAW_MAX)) {
        if (round_type == 1) return op_make_inf(fmt, sign);
        if (round_type == 0) return op_make_maxfinite(fmt, sign);
        if (round_type == 3) return sign ? op_make_inf(fmt, true) : op_make_maxfinite(fmt, false);
        return sign ? op_make_maxfinite(fmt, true) : op_make_inf(fmt, false);
    }

    uint64_t g = (ext >> 2) & 1u;
    uint64_t r = (ext >> 1) & 1u;
    uint64_t s = ext & 1u;

    uint64_t base = high;
    uint64_t any = (g | r | s);

    if (round_type == 1) {
        if (g && ((r | s) || (base & 1u))) base += 1u;
    }
    else if (round_type == 2) {
        if (!sign && any) base += 1u;
    }
    else if (round_type == 3) {
        if (sign && any) base += 1u;
    }

    if (base >= (H1 << 1)) {
        base >>= 1;
        ++e_raw;
        if (e_raw >= int64_t(EXP_RAW_MAX)) {
            if (round_type == 1) return op_make_inf(fmt, sign);
            if (round_type == 3) return sign ? op_make_inf(fmt, true) : op_make_maxfinite(fmt, false);
            if (round_type == 2) return sign ? op_make_maxfinite(fmt, true) : op_make_inf(fmt, false);
            return op_make_maxfinite(fmt, sign);
        }
    }

    uint32_t frac = uint32_t(base - H1);
    return op_pack_raw(fmt, sign, uint32_t(e_raw), frac);
}

uint32_t op_normalize_pack(char fmt, bool sign, uint64_t mant, int32_t exp2, int32_t round_type) {
    uint64_t ext = mant << 3;
    return op_pack_from_ext(fmt, sign, exp2, ext, round_type);
}

uint32_t op_addsub_core(char fmt, uint32_t a, uint32_t b, int32_t round_type, bool negate_b) {
    bool sa, za, ia, na; uint32_t ea, fa;
    bool sb, zb, ib, nb; uint32_t eb, fb;
    op_unpack(fmt, a, sa, za, ia, na, ea, fa);
    op_unpack(fmt, b, sb, zb, ib, nb, eb, fb);

    if (negate_b) sb = !sb;

    uint32_t nanv = op_propagate_nan2(fmt, a, b);
    if (nanv) return nanv;

    if (ia && ib) {
        if (sa != sb) return op_make_nan(fmt);
        return op_make_inf(fmt, sa);
    }
    if (ia) return op_make_inf(fmt, sa);
    if (ib) return op_make_inf(fmt, sb);

    if (za && zb) {
        if (round_type == 3) return op_make_zero(fmt, true);
        if (sa && sb) return op_make_zero(fmt, true);
        return op_make_zero(fmt, false);
    }
    if (za) return op_pack_raw(fmt, sb, eb, fb);
    if (zb) return op_pack_raw(fmt, sa, ea, fa);

    using BI = BigInt<320>;

    BI Ma = op_get_significand_big<320>(fmt, ea, fa);
    BI Mb = op_get_significand_big<320>(fmt, eb, fb);

    int32_t e2a = op_get_e2(fmt, ea);
    int32_t e2b = op_get_e2(fmt, eb);

    int32_t common_e2 = (e2a < e2b) ? e2a : e2b;
    BI Aa = Ma << size_t(e2a - common_e2);
    BI Bb = Mb << size_t(e2b - common_e2);

    BI res;
    bool sign;

    if (sa == sb) {
        res = Aa + Bb;
        sign = sa;
    }
    else {
        if (Aa >= Bb) {
            res = Aa - Bb;
            sign = sa;
        }
        else {
            res = Bb - Aa;
            sign = sb;
        }
    }

    return op_big_to_float(fmt, sign, res, common_e2, round_type);
}

uint32_t op_mul_core(char fmt, uint32_t a, uint32_t b, int32_t round_type) {
    bool sa, za, ia, na; uint32_t ea, fa;
    bool sb, zb, ib, nb; uint32_t eb, fb;
    op_unpack(fmt, a, sa, za, ia, na, ea, fa);
    op_unpack(fmt, b, sb, zb, ib, nb, eb, fb);

    uint32_t nanv = op_propagate_nan2(fmt, a, b);
    if (nanv) return nanv;

    bool s = sa ^ sb;
    if ((ia && zb) || (ib && za)) return op_make_nan(fmt);
    if (ia || ib) return op_make_inf(fmt, s);
    if (za || zb) return op_make_zero(fmt, s);

    uint64_t Ma, Mb;
    int32_t e2a, e2b;
    op_to_M_e2(fmt, ea, fa, Ma, e2a);
    op_to_M_e2(fmt, eb, fb, Mb, e2b);

    uint64_t P = Ma * Mb;
    int32_t e2 = e2a + e2b;
    return op_normalize_pack(fmt, s, P, e2, round_type);
}

uint32_t op_div_core(char fmt, uint32_t a, uint32_t b, int32_t round_type) {
    bool sa, za, ia, na; uint32_t ea, fa;
    bool sb, zb, ib, nb; uint32_t eb, fb;
    op_unpack(fmt, a, sa, za, ia, na, ea, fa);
    op_unpack(fmt, b, sb, zb, ib, nb, eb, fb);

    uint32_t nanv = op_propagate_nan2(fmt, a, b);
    if (nanv) return nanv;

    bool s = sa ^ sb;
    if (za && zb) return op_make_nan(fmt);
    if (ia && ib) return op_make_nan(fmt);
    if (ia) return op_make_inf(fmt, s);
    if (ib) return op_make_zero(fmt, s);
    if (zb) return op_make_inf(fmt, s);
    if (za) return op_make_zero(fmt, s);

    uint64_t Ma, Mb;
    int32_t e2a, e2b;
    op_to_M_e2(fmt, ea, fa, Ma, e2a);
    op_to_M_e2(fmt, eb, fb, Mb, e2b);

    int32_t ff = raw_bits_f(fmt);
    int32_t G = (raw_width(fmt) == 16) ? 8 : 10;
    int32_t sh = ff + G;

    uint64_t num = Ma << sh;
    uint64_t q = num / Mb;
    uint64_t r = num % Mb;

    int32_t e2 = e2a - e2b - sh;

    if (q != 0 && r != 0) {
        int32_t msb = op_ilog2_u64(q);
        int64_t rawCand = int64_t(e2) + msb + raw_bits_bias(fmt);
        bool will_rshift = false;
        if (rawCand <= 0) {
            int64_t subsh = int64_t(e2) + raw_bits_bias(fmt) - 1 + ff;
            if (subsh < 0) will_rshift = true;
        }
        else {
            int32_t rawE = int32_t(rawCand);
            int64_t normsh = int64_t(e2) - (int64_t(rawE) - raw_bits_bias(fmt) - ff);
            if (normsh < 0) will_rshift = true;
        }
        if (will_rshift) q |= 1u;
    }

    return op_normalize_pack(fmt, s, q, e2, round_type);
}

uint32_t op_fma_core(char fmt, uint32_t a, uint32_t b, uint32_t c, int32_t round_type) {
    bool sa, za, ia, na; uint32_t ea, fa;
    bool sb, zb, ib, nb; uint32_t eb, fb;
    bool sc, zc, ic, nc; uint32_t ec, fc;
    op_unpack(fmt, a, sa, za, ia, na, ea, fa);
    op_unpack(fmt, b, sb, zb, ib, nb, eb, fb);
    op_unpack(fmt, c, sc, zc, ic, nc, ec, fc);

    uint32_t nanv = op_propagate_nan3(fmt, a, b, c);
    if (nanv) return nanv;

    bool sp = sa ^ sb;

    if ((ia && zb) || (ib && za)) return op_make_nan(fmt);
    if (ia || ib) {
        if (ic && (sp != sc)) return op_make_nan(fmt);
        return op_make_inf(fmt, sp);
    }
    if (ic) return op_make_inf(fmt, sc);

    using BI = BigInt<640>;

    BI Ma = op_get_significand_big<640>(fmt, ea, fa);
    BI Mb = op_get_significand_big<640>(fmt, eb, fb);
    BI Mc = op_get_significand_big<640>(fmt, ec, fc);

    int32_t e2a = op_get_e2(fmt, ea);
    int32_t e2b = op_get_e2(fmt, eb);
    int32_t e2c = op_get_e2(fmt, ec);

    auto prod_wide = mul_wide(Ma, Mb);
    BigInt<640> P;
    for (size_t i = 0; i < BigInt<640>::WORDS; ++i) {
        P.w[i] = prod_wide.w[i];
    }

    int32_t e2p = e2a + e2b;
    int32_t common_e2 = (e2p < e2c) ? e2p : e2c;

    BI Pw = P << size_t(e2p - common_e2);
    BI Cw = Mc << size_t(e2c - common_e2);

    BI res;
    bool sign;

    if (sp == sc) {
        res = Pw + Cw;
        sign = sp;
    }
    else {
        if (Pw >= Cw) {
            res = Pw - Cw;
            sign = sp;
        }
        else {
            res = Cw - Pw;
            sign = sc;
        }
    }

    return op_big_to_float(fmt, sign, res, common_e2, round_type);
}

uint32_t op_mad_core(char fmt, uint32_t a, uint32_t b, uint32_t c, int32_t round_type) {
    uint32_t p = (fmt == 's') ? single_mul(a, b, round_type) : half_mul(a, b, round_type);
    return (fmt == 's') ? single_add(p, c, round_type) : half_add(p, c, round_type);
}

uint32_t single_mul(uint32_t a, uint32_t b, int32_t round_type) { return op_mul_core('s', a, b, round_type); }
uint32_t half_mul(uint32_t a, uint32_t b, int32_t round_type) { return op_mul_core('h', a, b, round_type); }
uint32_t single_div(uint32_t a, uint32_t b, int32_t round_type) { return op_div_core('s', a, b, round_type); }
uint32_t half_div(uint32_t a, uint32_t b, int32_t round_type) { return op_div_core('h', a, b, round_type); }

uint32_t single_add(uint32_t a, uint32_t b, int32_t round_type) { return op_addsub_core('s', a, b, round_type, false); }
uint32_t single_sub(uint32_t a, uint32_t b, int32_t round_type) { return op_addsub_core('s', a, b, round_type, true); }
uint32_t half_add(uint32_t a, uint32_t b, int32_t round_type) { return op_addsub_core('h', a, b, round_type, false); }
uint32_t half_sub(uint32_t a, uint32_t b, int32_t round_type) { return op_addsub_core('h', a, b, round_type, true); }

uint32_t single_fma(uint32_t a, uint32_t b, uint32_t c, int32_t round_type) { return op_fma_core('s', a, b, c, round_type); }
uint32_t half_fma(uint32_t a, uint32_t b, uint32_t c, int32_t round_type) { return op_fma_core('h', a, b, c, round_type); }
uint32_t single_mad(uint32_t a, uint32_t b, uint32_t c, int32_t round_type) { return op_mad_core('s', a, b, c, round_type); }
uint32_t half_mad(uint32_t a, uint32_t b, uint32_t c, int32_t round_type) { return op_mad_core('h', a, b, c, round_type); }