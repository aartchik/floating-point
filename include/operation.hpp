#ifndef OPERATION_HPP
#define OPERATION_HPP

#include <cstdint>

uint32_t single_add(uint32_t a, uint32_t b, int32_t round_type);
uint32_t single_sub(uint32_t a, uint32_t b, int32_t round_type);
uint32_t single_mul(uint32_t a, uint32_t b, int32_t round_type);
uint32_t single_div(uint32_t a, uint32_t b, int32_t round_type);

uint32_t half_add(uint32_t a, uint32_t b, int32_t round_type);
uint32_t half_sub(uint32_t a, uint32_t b, int32_t round_type);
uint32_t half_mul(uint32_t a, uint32_t b, int32_t round_type);
uint32_t half_div(uint32_t a, uint32_t b, int32_t round_type);

uint32_t single_fma(uint32_t a, uint32_t b, uint32_t c, int32_t round_type);
uint32_t half_fma(uint32_t a, uint32_t b, uint32_t c, int32_t round_type);
uint32_t single_mad(uint32_t a, uint32_t b, uint32_t c, int32_t round_type);
uint32_t half_mad(uint32_t a, uint32_t b, uint32_t c, int32_t round_type);

#endif
