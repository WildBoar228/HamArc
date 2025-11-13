#include <cstdlib>
#include <iostream>
#include "ham_encoding.h"

namespace ham_enc {
    inline bool IsPowerOfTwo(size_t x) {
        return (x & (x - 1)) == 0;
    }

    inline bool IsParityBit(size_t x) {
        return (x & (x + 1)) == 0;
    }

    inline bool GetBit(const byte_t* seq, size_t bit_index) {
        return (seq[bit_index / 8] >> (bit_index % 8)) & 1;
    }

    inline void SetBitTo(byte_t* seq, size_t bit_index, bool value) {
        if (GetBit(seq, bit_index) != value) {
            XorBit(seq, bit_index, 1);
        }
    }

    inline void XorBit(byte_t* seq, size_t bit_index, bool value) {
        seq[bit_index / 8] ^= ((value & 1) << (bit_index % 8));
    }
    
    void PrintSeq(const byte_t* seq, size_t bit_cnt, bool skip) {
        std::cout << "(" << bit_cnt << ")";
        size_t shift = 0;
        size_t enc_i = 0;
        for (size_t i = 0; i < bit_cnt; ++i, ++enc_i) {
            while ((enc_i & (enc_i + 1)) == 0 && skip) {
                std::cout << '-';
                ++enc_i;
            }
            std::cout << ham_enc::GetBit(seq, i);
        }
        std::cout << ';';
    }

    byte_t* EncodeSequence(const byte_t* origin, size_t bit_cnt,
                           size_t& enc_bit_cnt) {
        enc_bit_cnt = bit_cnt;
        while ((1 << (enc_bit_cnt - bit_cnt)) - 1 < enc_bit_cnt) {
            ++enc_bit_cnt;
        }

        std::cout << "origin: "; ham_enc::PrintSeq(origin, bit_cnt); std::cout << '\n';

        byte_t* encoded = (byte_t*)malloc((enc_bit_cnt + 7) / 8 * sizeof(byte_t));
        size_t origin_i = 0;
        for (size_t enc_i = 0; enc_i < enc_bit_cnt; ++enc_i) {
            while (IsParityBit(enc_i)) {
                SetBitTo(encoded, enc_i, 0);
                ++enc_i;
            }
            if (enc_i < enc_bit_cnt) {
                SetBitTo(encoded, enc_i, GetBit(origin, origin_i++));
            }
        }

        for (size_t i = enc_bit_cnt - 1; i != SIZE_MAX; --i) {
            for (size_t bit = 0; bit < sizeof(byte_t) * 8; ++bit) {
                if ((i >> bit) & 1) {
                    XorBit(encoded, (1 << bit) - 1, GetBit(encoded, i));
                }
            }
        }

        std::cout << "encoded: "; ham_enc::PrintSeq(encoded, enc_bit_cnt); std::cout << '\n';

        return encoded;
    }

    byte_t* DecodeSequence(const byte_t* encoded, size_t enc_bit_cnt,
                           size_t& dec_bit_cnt) {
        dec_bit_cnt = enc_bit_cnt;
        for (size_t pow2 = 1; pow2 <= dec_bit_cnt; pow2 *= 2) {
            --dec_bit_cnt;
        }
        byte_t* decoded = (byte_t*)malloc((dec_bit_cnt + 7) / 8 * sizeof(byte_t));
        for (size_t i = 0; i < (dec_bit_cnt + 7) / 8; ++i) { decoded[i] = 0; }

        size_t err_index = 0;
        for (size_t par_i = 0; (1 << par_i) - 1 < enc_bit_cnt; ++par_i) {
            bool check = 0;
            for (size_t i = 0; i < enc_bit_cnt; ++i) {
                if ((i >> par_i) & 1) {
                    check ^= GetBit(encoded, i);
                }
            }
            if (check != GetBit(encoded, (1 << par_i) - 1)) {
                std::cout << ((1 << par_i) - 1) << "th bit fuckup\n";
                err_index |= 1 << par_i;
            }
        }

        if (err_index) {
            std::cout << "error detected in bit " << err_index << '\n';
            if (err_index > enc_bit_cnt && !IsParityBit(err_index)) {
                std::cout << "WARNING:  cannot decode!\n";
            }
        }

        size_t dec_i = 0;
        for (size_t enc_i = 0; enc_i < enc_bit_cnt; ++enc_i) {
            if (IsParityBit(enc_i)) { continue; }
            if (enc_i < enc_bit_cnt) {
                SetBitTo(
                    decoded, dec_i++,
                    GetBit(encoded, enc_i) ^ (enc_i == err_index ? 1 : 0)
                );
            }
        }

        return decoded;
    }
} // namespace ham_enc
