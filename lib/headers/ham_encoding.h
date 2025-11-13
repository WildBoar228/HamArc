#pragma once

#include <cstdint>
#include <cstdlib>

namespace ham_enc {
    using byte_t = uint8_t;

    inline bool GetBit(const byte_t* seq, size_t bit_index);
    inline void SetBitTo(byte_t* seq, size_t bit_index, bool value);
    inline void XorBit(byte_t* seq, size_t bit_index, bool value);

    void PrintSeq(const byte_t* seq, size_t bit_cnt, bool skip = false);

    byte_t* EncodeSequence(const byte_t* origin, size_t bit_cnt,
                           size_t& enc_bit_cnt);
    byte_t* DecodeSequence(const byte_t* encoded, size_t enc_bit_cnt,
                           size_t& dec_bit_cnt);
} // namespace ham_enc
