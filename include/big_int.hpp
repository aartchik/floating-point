#ifndef BIG_INT_HPP
#define BIG_INT_HPP

#include <array>
#include <cstddef>
#include <cstdint>



template <size_t Bits>
class BigInt {
public:
    static constexpr size_t WORD_BITS = 64;
    static constexpr size_t WORDS = (Bits + WORD_BITS - 1) / WORD_BITS;

    BigInt();
    BigInt(uint64_t value);

    bool is_zero() const;
    bool get_bit(size_t pos) const;
    void set_bit(size_t pos, bool value);
    int highest_bit() const;

    BigInt& operator+=(const BigInt& other);
    BigInt& operator-=(const BigInt& other);
    BigInt& operator<<=(size_t shift);
    BigInt& operator>>=(size_t shift);

    std::array<uint64_t, WORDS> w{};

    void trim_unused_bits();
};


template <size_t Bits>
BigInt<Bits>::BigInt() = default;

template <size_t Bits>
BigInt<Bits>::BigInt(uint64_t value) {
    w[0] = value;
    trim_unused_bits();
}

template <size_t Bits>
bool BigInt<Bits>::is_zero() const {
    for (size_t i = 0; i < WORDS; ++i) {
        if (w[i] != 0) return false;
    }
    return true;
}

template <size_t Bits>
bool BigInt<Bits>::get_bit(size_t pos) const {
    if (pos >= Bits) return false;
    size_t wi = pos / WORD_BITS;
    size_t bi = pos % WORD_BITS;
    return (w[wi] >> bi) & 1ULL;
}

template <size_t Bits>
void BigInt<Bits>::set_bit(size_t pos, bool value) {
    if (pos >= Bits) return;
    size_t wi = pos / WORD_BITS;
    size_t bi = pos % WORD_BITS;
    if (value) {
        w[wi] |= (1ULL << bi);
    }
    else {
        w[wi] &= ~(1ULL << bi);
    }
}

template <size_t Bits>
int BigInt<Bits>::highest_bit() const {
    for (int i = static_cast<int>(WORDS) - 1; i >= 0; --i) {
        if (w[i] != 0) {
            for (int b = 63; b >= 0; --b) {
                if ((w[i] >> b) & 1ULL) {
                    int pos = i * 64 + b;
                    if (pos < static_cast<int>(Bits)) return pos;
                }
            }
        }
    }
    return -1;
}

template <size_t Bits>
BigInt<Bits>& BigInt<Bits>::operator+=(const BigInt& other) {
    *this = *this + other;
    return *this;
}

template <size_t Bits>
BigInt<Bits>& BigInt<Bits>::operator-=(const BigInt& other) {
    *this = *this - other;
    return *this;
}

template <size_t Bits>
BigInt<Bits>& BigInt<Bits>::operator<<=(size_t shift) {
    *this = *this << shift;
    return *this;
}

template <size_t Bits>
BigInt<Bits>& BigInt<Bits>::operator>>=(size_t shift) {
    *this = *this >> shift;
    return *this;
}

template <size_t Bits>
void BigInt<Bits>::trim_unused_bits() {
    constexpr size_t used_bits_last = Bits % WORD_BITS;
    if constexpr (used_bits_last != 0) {
        const uint64_t mask = (1ULL << used_bits_last) - 1ULL;
        w[WORDS - 1] &= mask;
    }
}

template <size_t Bits>
bool operator==(const BigInt<Bits>& a, const BigInt<Bits>& b) {
    return a.w == b.w;
}

template <size_t Bits>
bool operator!=(const BigInt<Bits>& a, const BigInt<Bits>& b) {
    return !(a == b);
}

template <size_t Bits>
bool operator<(const BigInt<Bits>& a, const BigInt<Bits>& b) {
    for (int i = static_cast<int>(BigInt<Bits>::WORDS) - 1; i >= 0; --i) {
        if (a.w[i] != b.w[i]) return a.w[i] < b.w[i];
    }
    return false;
}

template <size_t Bits>
bool operator>(const BigInt<Bits>& a, const BigInt<Bits>& b) {
    return b < a;
}

template <size_t Bits>
bool operator<=(const BigInt<Bits>& a, const BigInt<Bits>& b) {
    return !(b < a);
}

template <size_t Bits>
bool operator>=(const BigInt<Bits>& a, const BigInt<Bits>& b) {
    return !(a < b);
}

template <size_t Bits>
BigInt<Bits> operator+(const BigInt<Bits>& a, const BigInt<Bits>& b) {
    BigInt<Bits> r;
    unsigned __int128 carry = 0;

    for (size_t i = 0; i < BigInt<Bits>::WORDS; ++i) {
        unsigned __int128 sum =
            static_cast<unsigned __int128>(a.w[i]) +
            static_cast<unsigned __int128>(b.w[i]) +
            carry;
        r.w[i] = static_cast<uint64_t>(sum);
        carry = sum >> 64;
    }

    r.trim_unused_bits();
    return r;
}

template <size_t Bits>
BigInt<Bits> operator-(const BigInt<Bits>& a, const BigInt<Bits>& b) {
    BigInt<Bits> r;
    uint64_t borrow = 0;

    for (size_t i = 0; i < BigInt<Bits>::WORDS; ++i) {
        uint64_t bi = b.w[i] + borrow;
        borrow = (a.w[i] < bi) ? 1 : 0;
        r.w[i] = a.w[i] - bi;
    }

    r.trim_unused_bits();
    return r;
}

template <size_t Bits>
BigInt<Bits> operator<<(const BigInt<Bits>& a, size_t shift) {
    BigInt<Bits> r;

    if (shift >= Bits) return r;

    size_t word_shift = shift / 64;
    size_t bit_shift = shift % 64;

    for (int i = static_cast<int>(BigInt<Bits>::WORDS) - 1; i >= 0; --i) {
        if (i < static_cast<int>(word_shift)) continue;

        uint64_t value = a.w[i - word_shift] << bit_shift;
        if (bit_shift != 0 && i > static_cast<int>(word_shift)) {
            value |= a.w[i - word_shift - 1] >> (64 - bit_shift);
        }
        r.w[i] = value;
    }

    r.trim_unused_bits();
    return r;
}

template <size_t Bits>
BigInt<Bits> operator>>(const BigInt<Bits>& a, size_t shift) {
    BigInt<Bits> r;

    if (shift >= Bits) return r;

    size_t word_shift = shift / 64;
    size_t bit_shift = shift % 64;

    for (size_t i = 0; i < BigInt<Bits>::WORDS; ++i) {
        if (i + word_shift >= BigInt<Bits>::WORDS) continue;

        uint64_t value = a.w[i + word_shift] >> bit_shift;
        if (bit_shift != 0 && i + word_shift + 1 < BigInt<Bits>::WORDS) {
            value |= a.w[i + word_shift + 1] << (64 - bit_shift);
        }
        r.w[i] = value;
    }

    r.trim_unused_bits();
    return r;
}

template <size_t A, size_t B>
BigInt<A + B> mul_wide(const BigInt<A>& a, const BigInt<B>& b) {
    BigInt<A + B> r;

    for (size_t i = 0; i < BigInt<A>::WORDS; ++i) {
        unsigned __int128 carry = 0;

        for (size_t j = 0; j < BigInt<B>::WORDS; ++j) {
            size_t k = i + j;
            if (k >= BigInt<A + B>::WORDS) break;

            unsigned __int128 cur =
                static_cast<unsigned __int128>(r.w[k]) +
                static_cast<unsigned __int128>(a.w[i]) *
                static_cast<unsigned __int128>(b.w[j]) +
                carry;

            r.w[k] = static_cast<uint64_t>(cur);
            carry = cur >> 64;
        }

        size_t pos = i + BigInt<B>::WORDS;
        if (pos < BigInt<A + B>::WORDS) {
            unsigned __int128 cur =
                static_cast<unsigned __int128>(r.w[pos]) + carry;
            r.w[pos] = static_cast<uint64_t>(cur);

            unsigned __int128 c2 = cur >> 64;
            size_t next = pos + 1;
            while (c2 != 0 && next < BigInt<A + B>::WORDS) {
                unsigned __int128 cur2 =
                    static_cast<unsigned __int128>(r.w[next]) + c2;
                r.w[next] = static_cast<uint64_t>(cur2);
                c2 = cur2 >> 64;
                ++next;
            }
        }
    }

    return r;
}

#endif