#ifndef PARSE_FLOAT_HPP
#define PARSE_FLOAT_HPP

#include <iostream>
#include <bitset>
#include <iomanip> 

const uint32_t HALF_SIZE = 16;
const uint32_t HALF_SIGN = 15;
const uint32_t HALF_M = 10;
const uint32_t HALF_EXP = 5;


const uint32_t SINGLE_SIZE = 32;
const uint32_t SINGLE_SIGN = 31;
const uint32_t SINGLE_M = 23;
const uint32_t SINGLE_EXP = 8;


int print(uint32_t number);

uint32_t maskN(int32_t N);

void half_precision(uint32_t value1);

void single_precision(uint32_t value1);



#endif