#include <iostream>
#include <bitset>
#include <iomanip> 
#include "parse_float.hpp"



int print(uint32_t number) { // Пример числа
    // Создаем битовый набор размером 8 бит, например, для байта
    std::bitset<24> bits(number);
    std::cout << "Биты числа " << number << ": " << bits.to_string() << std::endl;
    return 0;
}

uint32_t maskN(int32_t N)
{
    return (N == 32) ? 0xFFFFFFFFu : ((1u << N) - 1u);
}


void half_precision(uint32_t value1)
{
    uint32_t value = value1 & maskN(HALF_SIZE);
    uint32_t S = (value >> HALF_SIGN) & 1u;
    uint32_t Exp = (value >> HALF_M) & maskN(HALF_EXP);
    uint32_t M = (value & maskN(HALF_M));

    uint32_t M_value = M << 2;
    int64_t Exp_value = (int64_t)Exp - 15;


    if (Exp == 0 && (M == 0))
    {
        std::cout << ((S == 1) ? "-" : "") << "0x0p+0" << " " << std::hex << "0x" << std::uppercase << std::setw(4) << std::setfill('0') << value1;
        return;
    }
    else if (Exp == 31 && (M == 0))
    {
        std::cout << ((S == 1) ? "-" : "") << "inf" << " " << std::hex << "0x" << std::uppercase << std::setw(4) << std::setfill('0') << value1;
        return;
    }
    else if (Exp == 31)
    {
        std::cout << "nan" << " " << std::hex << "0x" << std::uppercase << std::setw(4) << std::setfill('0') << value1;
        return;
    }
    else if (Exp == 0 && M != 0) {
        std::cout << (S ? "-" : "") << "0x0." << std::hex << std::setw(3) << std::setfill('0') << M_value 
            << std::dec << std::setfill(' ') << "p-14" << " " << std::hex << "0x" << std::uppercase << std::setw(4) << std::setfill('0') << value1;
        return;
    }
    
    std::cout << ((S == 1) ? "-" : "") << "0x1." << std::hex << std::setw(3) << std::setfill('0') << M_value 
        << std::setfill(' ') << std::dec << "p" << ((Exp_value >= 0) ? "+" : "") << Exp_value << " " << std::hex << "0x" << std::uppercase << std::setw(4) << std::setfill('0') << value1;

}

void single_precision(uint32_t value1)
{
    uint32_t value = value1 & maskN(SINGLE_SIZE);;
    uint32_t S = (value >> SINGLE_SIGN) & 1u;
    uint32_t Exp = (value >> SINGLE_M) & maskN(SINGLE_EXP);
    uint32_t M = (value & maskN(SINGLE_M));

    int64_t Exp_value = (int64_t)Exp - 127;
    uint32_t M_value = M << 1;


    if (Exp == 0 && (M == 0))
    {
        std::cout << ((S == 1) ? "-" : "") << "0x0p+0" << " " << std::hex << "0x" << std::uppercase << std::setw(8) << std::setfill('0') << value1;
        return;
    }
    else if (Exp == 255 && (M == 0))
    {
        std::cout << ((S == 1) ? "-" : "") << "inf" << " " << std::hex << "0x" << std::uppercase << std::setw(8) << std::setfill('0') << value1;
        return;
    }
    else if (Exp == 255)
    {
        std::cout << "nan" << " " << std::hex << "0x" << std::uppercase << std::setw(8) << std::setfill('0') << value1;
        return;
    }
    if (Exp == 0 && M != 0) {                           
        uint32_t frac24 = M << 1;             
        std::cout << (S ? "-" : "") << "0x0." << std::hex << std::setw(6) << std::setfill('0') << frac24 << std::dec << std::setfill(' ') << "p-126"
            << " " << std::hex << "0x" << std::uppercase << std::setw(8) << std::setfill('0') << value1;
        return;
    }

    std::cout << ((S == 1) ? "-" : "")
    << "0x1." << std::hex << std::setw(6) << std::setfill('0') << M_value << std::setfill(' ')
    << std::dec << "p" << ((Exp_value >= 0) ? "+" : "") << Exp_value 
        << " " << std::hex << "0x" << std::uppercase << std::setw(8) << std::setfill('0') << value1;
}

