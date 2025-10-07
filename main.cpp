#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include "parse_float.hpp"
#include "operation.hpp"

uint32_t parse_hex_u32(const char* s) {
    return static_cast<uint32_t>(std::stoull(s, nullptr, 16));
}

int32_t parse_i32(const char* s) {
    return static_cast<int32_t>(std::strtol(s, nullptr, 10));
}

int main(int argc, char* argv[]) {
    if (argc < 3) { std::cerr << "incorrect input"; return 1; }
    if (!argv[1] || (argv[1][0] != 's' && argv[1][0] != 'h')) { std::cerr << "incorrect format"; return 1; }
    char fmt = argv[1][0];

    if (argc == 4) {
        int32_t mode = parse_i32(argv[2]);
        (void)mode;
        uint32_t raw = parse_hex_u32(argv[3]);
        print_value_hexfloat(fmt, raw);
        return 0;
    }

    if (argc < 6) { std::cerr << "incorrect input"; return 1; }
    int32_t mode = parse_i32(argv[2]);
    std::string op = argv[3];

    if (op.size() == 1 && (op[0] == '+' || op[0] == '-' || op[0] == '*' || op[0] == '/')) {
        if (argc != 6) { std::cerr << "incorrect input"; return 1; }
        uint32_t a = parse_hex_u32(argv[4]);
        uint32_t b = parse_hex_u32(argv[5]);
        uint32_t res = 0;

        if (fmt == 's') {
            if (op[0] == '+') res = single_add(a, b, mode);
            else if (op[0] == '-') res = single_sub(a, b, mode);
            else if (op[0] == '*') res = single_mul(a, b, mode);
            else res = single_div(a, b, mode);
        }
        else {
            if (op[0] == '+') res = half_add(a, b, mode);
            else if (op[0] == '-') res = half_sub(a, b, mode);
            else if (op[0] == '*') res = half_mul(a, b, mode);
            else res = half_div(a, b, mode);
        }

        print_value_hexfloat(fmt, res);
        return 0;
    }

    if (op == "fma" || op == "mad") {
        if (argc != 7) { std::cerr << "incorrect input"; return 1; }
        uint32_t a = parse_hex_u32(argv[4]);
        uint32_t b = parse_hex_u32(argv[5]);
        uint32_t c = parse_hex_u32(argv[6]);
        uint32_t res = 0;

        if (op == "fma") {
            if (fmt == 's') res = single_fma(a, b, c, mode);
            else res = half_fma(a, b, c, mode);
        }
        else {
            if (fmt == 's') res = single_mad(a, b, c, mode);
            else res = half_mad(a, b, c, mode);
        }

        print_value_hexfloat(fmt, res);
        return 0;
    }

    std::cerr << "incorrect input";
    return 1;
}
