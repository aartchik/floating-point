#include <cstdint>
#include "operation.hpp"
#include "rounding.hpp"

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

int32_t op_ilog2_u64(uint64_t v) {
    int32_t p = -1;
    while (v) { v >>= 1; ++p; }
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

uint32_t op_pack_raw(char fmt, bool s, uint32_t e, uint32_t f) {
    int32_t ff = raw_bits_f(fmt);
    int32_t W = raw_width(fmt);
    uint32_t sign = s ? (1u << (W - 1)) : 0u;
    uint32_t v = sign | (e << ff) | (f & raw_fmask(fmt));
    if (fmt == 'h') v &= 0xFFFFu;
    return v;
}

uint32_t op_make_inf(char fmt, bool s) { return op_pack_raw(fmt, s, raw_emask(fmt), 0); }
uint32_t op_make_nan(char fmt) { return op_pack_raw(fmt, false, raw_emask(fmt), 1u); }
uint32_t op_make_maxfinite(char fmt, bool s) {
    uint32_t e = raw_emask(fmt) - 1u;
    uint32_t f = raw_fmask(fmt);
    return op_pack_raw(fmt, s, e, f);
}
uint32_t op_make_zero(char fmt, bool s) { return op_pack_raw(fmt, s, 0, 0); }

void op_to_M_e2(char fmt, uint32_t e, uint32_t f, uint64_t& M, int32_t& e2) {
    int32_t ff = raw_bits_f(fmt);
    int32_t B = raw_bits_bias(fmt);
    if (e != 0) { M = (uint64_t(1) << ff) | f; e2 = int32_t(e) - B - ff; }
    else { M = f; e2 = 1 - B - ff; }
}

uint64_t op_shift_with_grs(uint64_t m, int32_t d) {
    if (d <= 0) return (m << 3);
    if (d >= 128) return m ? 1u : 0u;
    uint64_t high = m >> d;
    uint64_t guard = (d - 1 >= 0) ? ((m >> (d - 1)) & 1u) : 0u;
    uint64_t roundb = (d - 2 >= 0) ? ((m >> (d - 2)) & 1u) : 0u;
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
    uint64_t s2 = 0u;
    return (high2 << 3) | (g2 << 2) | (r2 << 1) | s2;
}

uint32_t op_pack_from_ext(char fmt, bool sign, int32_t exp2, uint64_t ext, int32_t round_type) {
    int32_t ff = raw_bits_f(fmt);
    int32_t fe = raw_bits_e(fmt);
    int32_t B = raw_bits_bias(fmt);
    uint32_t EXP_RAW_MAX = (1u << fe) - 1u;

    uint64_t high = ext >> 3;
    if (high == 0) {
        int32_t m = normalize_rounding(round_type);
        if (m == 3) return op_make_zero(fmt, true);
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
        for (int32_t i = 0;i < k;i++) ext = op_rshift1_ext(ext);
        high = ext >> 3;
        uint64_t g = (ext >> 2) & 1u;
        uint64_t r = (ext >> 1) & 1u;
        uint64_t s = ext & 1u;

        uint64_t base = high;
        int32_t m = normalize_rounding(round_type);
        uint64_t any = (g | r | s);
        if (m == 1) {
            if (g && ((r | s) || (base & 1u))) base += 1u;
        }
        else if (m == 2) {
            if (!sign && any) base += 1u;
        }
        else if (m == 3) {
            if (sign && any) base += 1u;
        }
        if (base >= H1) {
            return op_pack_raw(fmt, sign, 1u, 0u);
        }
        else {
            return op_pack_raw(fmt, sign, 0u, uint32_t(base));
        }
    }

    while (high < H1) {
        ext = op_lshift1_ext(ext);
        --exp2;
        high = ext >> 3;
        if (high == 0) {
            int32_t m = normalize_rounding(round_type);
            if (m == 3) return op_make_zero(fmt, true);
            return op_make_zero(fmt, false);
        }
    }

    int64_t e_raw = int64_t(exp2) + ff + B;
    if (e_raw >= int64_t(EXP_RAW_MAX)) {
        int32_t m = normalize_rounding(round_type);
        if (m == 1) return op_make_inf(fmt, sign);
        if (m == 0) return op_make_maxfinite(fmt, sign);
        if (m == 3) return sign ? op_make_inf(fmt, true) : op_make_maxfinite(fmt, false);
        return sign ? op_make_maxfinite(fmt, true) : op_make_inf(fmt, false);
    }

    uint64_t g = (ext >> 2) & 1u;
    uint64_t r = (ext >> 1) & 1u;
    uint64_t s = ext & 1u;

    uint64_t base = high;
    int32_t m = normalize_rounding(round_type);
    uint64_t any = (g | r | s);
    if (m == 1) {
        if (g && ((r | s) || (base & 1u))) base += 1u;
    }
    else if (m == 2) {
        if (!sign && any) base += 1u;
    }
    else if (m == 3) {
        if (sign && any) base += 1u;
    }

    if (base >= (H1 << 1)) {
        base >>= 1;
        ++e_raw;
        if (e_raw >= int64_t(EXP_RAW_MAX)) {
            if (m == 1) return op_make_inf(fmt, sign);
            if (m == 3) return sign ? op_make_inf(fmt, true) : op_make_maxfinite(fmt, false);
            if (m == 2) return sign ? op_make_maxfinite(fmt, true) : op_make_inf(fmt, false);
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

    if (na) return a;
    if (nb) return b;

    if (ia && ib) {
        if (sa != sb) return op_make_nan(fmt);
        return op_make_inf(fmt, sa);
    }
    if (ia) return op_make_inf(fmt, sa);
    if (ib) return op_make_inf(fmt, sb);

    if (za && zb) {
        int32_t m = normalize_rounding(round_type);
        if (m == 3) return op_make_zero(fmt, true);
        return op_make_zero(fmt, false);
    }
    if (za) return op_pack_raw(fmt, sb, eb, fb);
    if (zb) return op_pack_raw(fmt, sa, ea, fa);

    int32_t ff = raw_bits_f(fmt);
    int32_t B = raw_bits_bias(fmt);

    uint64_t Ma = (ea != 0) ? ((uint64_t(1) << ff) | fa) : uint64_t(fa);
    uint64_t Mb = (eb != 0) ? ((uint64_t(1) << ff) | fb) : uint64_t(fb);

    int32_t Ea = (ea != 0) ? int32_t(ea) : 1;
    int32_t Eb = (eb != 0) ? int32_t(eb) : 1;

    int32_t Er = Ea;
    int32_t d = Ea - Eb;

    uint64_t Aext, Bext;
    if (Eb > Ea) {
        Er = Eb;
        d = Eb - Ea;
        Aext = op_shift_with_grs(Ma, d);
        Bext = (Mb << 3);
    }
    else {
        Aext = (Ma << 3);
        Bext = op_shift_with_grs(Mb, d);
    }

    uint64_t ext;
    bool sr;
    if (sa == sb) { ext = Aext + Bext; sr = sa; }
    else {
        if (Aext >= Bext) { ext = Aext - Bext; sr = sa; }
        else { ext = Bext - Aext; sr = sb; }
    }

    if ((ext >> 3) == 0) {
        int32_t m = normalize_rounding(round_type);
        if (m == 3) return op_make_zero(fmt, true);
        return op_make_zero(fmt, false);
    }

    int32_t e2 = Er - B - ff;
    return op_pack_from_ext(fmt, sr, e2, ext, round_type);
}

uint32_t op_mul_core(char fmt, uint32_t a, uint32_t b, int32_t round_type) {
    bool sa, za, ia, na; uint32_t ea, fa;
    bool sb, zb, ib, nb; uint32_t eb, fb;
    op_unpack(fmt, a, sa, za, ia, na, ea, fa);
    op_unpack(fmt, b, sb, zb, ib, nb, eb, fb);
    if (na) return a;
    if (nb) return b;
    bool s = sa ^ sb;
    if ((ia && zb) || (ib && za)) return op_make_nan(fmt);
    if (ia || ib) return op_make_inf(fmt, s);
    if (za || zb) return op_make_zero(fmt, s);
    uint64_t Ma, Mb; int32_t e2a, e2b;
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
    if (na) return a;
    if (nb) return b;
    bool s = sa ^ sb;
    if (ia && ib) return op_make_nan(fmt);
    if (ia) return op_make_inf(fmt, s);
    if (ib) return op_make_zero(fmt, s);
    if (zb) { if (za) return op_make_nan(fmt); return op_make_inf(fmt, s); }
    if (za) return op_make_zero(fmt, s);

    uint64_t Ma, Mb; int32_t e2a, e2b;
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


uint32_t op_fma_core(char fmt, uint32_t a, uint32_t b, uint32_t c, int32_t mode) {
    bool sa, za, ia, na; uint32_t ea, fa;
    bool sb, zb, ib, nb; uint32_t eb, fb;
    bool sc, zc, ic, nc; uint32_t ec, fc;
    op_unpack(fmt, a, sa, za, ia, na, ea, fa);
    op_unpack(fmt, b, sb, zb, ib, nb, eb, fb);
    op_unpack(fmt, c, sc, zc, ic, nc, ec, fc);

    if (na) return a;
    if (nb) return b;
    if (nc) return c;

    if ((ia && zb) || (ib && za)) return op_make_nan(fmt);
    if (ia || ib) {
        bool sp = sa ^ sb;
        if (ic && (sp != sc)) return op_make_nan(fmt);
        return op_make_inf(fmt, ic ? sc : sp);
    }
    if (ic) return op_make_inf(fmt, sc);

    uint64_t Ma, Mb, Mc; int32_t e2a, e2b, e2c;
    op_to_M_e2(fmt, ea, fa, Ma, e2a);
    op_to_M_e2(fmt, eb, fb, Mb, e2b);
    op_to_M_e2(fmt, ec, fc, Mc, e2c);

    bool sp = sa ^ sb;
    uint64_t P = Ma * Mb;
    int32_t e2p = e2a + e2b;

    int32_t ff = raw_bits_f(fmt);
    uint64_t Aext, Bext; int32_t e2r;

    if (e2p < e2c) {
        int32_t d = (e2c - e2p) + ff;
        Aext = op_shift_with_grs(P, d);
        Bext = (Mc << 3);
        e2r = e2c;
    }
    else {
        int32_t d = (e2p - e2c) + ff;
        Aext = op_shift_with_grs(P, d);
        Bext = (Mc << 3);
        e2r = e2p;
    }

    uint64_t ext; bool sr;
    if (sp == sc) { ext = Aext + Bext; sr = sp; }
    else {
        if (Aext >= Bext) { ext = Aext - Bext; sr = sp; }
        else { ext = Bext - Aext; sr = sc; }
    }

    if ((ext >> 3) == 0) {
        int32_t m = normalize_rounding(mode);
        if (m == 3) return op_make_zero(fmt, true);
        return op_make_zero(fmt, false);
    }

    return op_pack_from_ext(fmt, sr, e2r, ext, mode);
}

uint32_t op_mad_core(char fmt, uint32_t a, uint32_t b, uint32_t c, int32_t round_type) {
    bool sa, za, ia, na; uint32_t ea, fa;
    bool sb, zb, ib, nb; uint32_t eb, fb;
    bool sc, zc, ic, nc; uint32_t ec, fc;
    op_unpack(fmt, a, sa, za, ia, na, ea, fa);
    op_unpack(fmt, b, sb, zb, ib, nb, eb, fb);
    op_unpack(fmt, c, sc, zc, ic, nc, ec, fc);

    if (na) return a;
    if (nb) return b;
    if (nc) return c;

    if (((ia && !zb) || (ib && !za)) && ic) return op_make_nan(fmt);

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

