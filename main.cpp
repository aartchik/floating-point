#include <iostream>
#include "parse_float.hpp"


uint32_t parse_32_hex(char* hex)
{
    uint32_t value = std::stoull(hex, nullptr, 16);
    return value;
}



int main(int32_t argc, char* argv[])
{
    char fmt = *argv[1];
    int32_t type_round = atoi(argv[2]);

    if (argc == 4)
    {
        uint32_t number = parse_32_hex(argv[3]);
        if (fmt == 's')
            single_precision(number);
        else if (fmt == 'h')
            half_precision(number);
        else
            std::cerr << "Incorrect type fmt";
    }
    else if (argc == 6)
    {
        char operation = *argv[3];

        if (std::string(argv[3]).size() != 1) {
            std::cerr << "incorrect operation";
            return 1;
        }

        int64_t first = parse_32_hex(argv[4]);
        int64_t second = parse_32_hex(argv[5]);
    }

    else if (argc == 7)
    {
        std::string operation = argv[3];

        if (std::string(argv[3]).size() != 3) {
            std::cerr << "incorrect operation";
            return 1;
        }

        int64_t first = parse_32_hex(argv[4]);
        int64_t second = parse_32_hex(argv[5]);
        int64_t three = parse_32_hex(argv[6]);
    }

}