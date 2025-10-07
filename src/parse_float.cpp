#include "parse_float.hpp"

#include <cstdint>
#include <iostream>

uint32_t mask16(uint32_t x) { return x & 0xFFFFu; }

int32_t bits_e(char fmt) { if (fmt == 'h') return 5; return 8; }
int32_t bits_f(char fmt) { if (fmt == 'h') return 10; return 23; }
int32_t bias(char fmt) { if (fmt == 'h') return 15; return 127; }
int32_t width_bits(char fmt) { if (fmt == 'h') return 16; return 32; }
int32_t hex_frac_digits(char fmt) { if (fmt == 'h') return 3; return 6; }

void print_hex_fixed(uint32_t v, int32_t nhex) {
    char buf[17];
    const char* d = "0123456789ABCDEF";
    for (int32_t i = nhex - 1;i >= 0;--i) { buf[i] = d[v & 15u]; v >>= 4; }
    std::cout << "0x";
    for (int32_t i = 0;i < nhex;i++) std::cout << buf[i];
}

void print_value_hexfloat(char fmt, uint32_t raw) {
    if (fmt == 'h') raw = mask16(raw);

    int32_t fe = bits_e(fmt);
    int32_t ff = bits_f(fmt);
    int32_t B = bias(fmt);
    int32_t W = width_bits(fmt);

    uint32_t s = raw >> (W - 1);
    uint32_t em = (1u << fe) - 1u;
    uint32_t e = (raw >> ff) & em;
    uint32_t f = raw & ((ff >= 32) ? 0u : ((1u << ff) - 1u));

    if (e == em) {
        if (f == 0) { if (s) std::cout << "-inf"; else std::cout << "inf"; }
        else std::cout << "nan";

        std::cout << " ";
        if (fmt == 'h') print_hex_fixed(raw, 4); else print_hex_fixed(raw, 8);

        std::cout << "\n";
        return;
    }

    if (e == 0 && f == 0) {
        if (s) std::cout << "-0x0."; else std::cout << "0x0.";
        int32_t d = hex_frac_digits(fmt);
        for (int32_t i = 0;i < d;i++) std::cout << '0';
        std::cout << "p+0";

        std::cout << " ";
        if (fmt == 'h') print_hex_fixed(raw, 4); else print_hex_fixed(raw, 8);

        std::cout << "\n";
        return;
    }

    uint64_t S = 0; int32_t e2 = 0;
    if (e != 0) { S = (uint64_t(1) << ff) | f; e2 = e - B - ff; }
    else { S = f; e2 = 1 - B - ff; }

    int32_t msb = -1;
    for (int32_t i = ff;i >= 0;i--) if ((S >> i) & 1u) { msb = i; break; }
    int32_t sh = ff - msb;
    if (sh > 0) { S <<= sh; e2 -= sh; }

    uint64_t F = S & ((ff >= 64) ? ~uint64_t(0) : ((uint64_t(1) << ff) - 1u));

    int32_t d = hex_frac_digits(fmt);
    int32_t pad = d * 4 - ff;
    uint64_t FE = (pad > 0) ? (F << pad) : F;

    if (s) std::cout << '-';
    std::cout << "0x1.";
    for (int32_t k = d - 1;k >= 0;k--) {
        int32_t nib = int32_t((FE >> (k * 4)) & 0xFu);
        char c = nib < 10 ? char('0' + nib) : char('a' + (nib - 10));
        std::cout << c;
    }
    int32_t P = e2 + ff;
    std::cout << "p" << (P >= 0 ? "+" : "") << P;


    std::cout << " ";
    if (fmt == 'h') print_hex_fixed(raw, 4); else print_hex_fixed(raw, 8);

    std::cout << "\n";
}

