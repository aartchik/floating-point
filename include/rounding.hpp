#ifndef ROUNDING_HPP
#define ROUNDING_HPP
#include <cstdint>

int32_t normalize_rounding(int32_t x);
int64_t round_div_to_int(int64_t q, int64_t r, int64_t d, int32_t mode);

#endif
