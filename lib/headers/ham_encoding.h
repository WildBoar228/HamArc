#pragma once

#include <cstdint>
#include <cstdlib>
#include <fstream>

namespace ham_enc {
    using byte_t = char;

    const size_t kMinBlockSize = 4;

    inline bool GetBit(const byte_t* seq, size_t bit_index);
    inline void SetBitTo(byte_t* seq, size_t bit_index, bool value);
    void XorBit(byte_t* seq, size_t bit_index, bool value);

    size_t CalcEncodedSize(size_t bit_cnt);
    size_t CalcDecodedSize(size_t bit_cnt);
    size_t ToBytes(size_t bits);

    void GetShiftedBits(const byte_t* source, size_t src_len,
                        size_t shift, size_t bit_cnt,
                        byte_t* write_to);
    void SetShiftedBits(const byte_t* source,
                        size_t shift, size_t bit_cnt,
                        byte_t* write_to);

    void PrintSeq(const byte_t* seq, size_t bit_cnt, bool skip = false);

    byte_t* EncodeBlock(const byte_t* origin, size_t bit_cnt,
                        size_t& enc_bit_cnt);
    byte_t* DecodeBlock(const byte_t* encoded, size_t enc_bit_cnt,
                        size_t& dec_bit_cnt, bool& failed);

    byte_t* EncodeSequence(const byte_t* buf, size_t buf_size,
                           size_t block_size, size_t& enc_size);
    byte_t* DecodeSequence(const byte_t* buf, size_t buf_size,
                           size_t block_size, size_t dec_size,
                           bool& failed);

    size_t SequenceBlowup(size_t seq_size, size_t block_size);
    size_t SequencePreimage(size_t seq_size, size_t block_size);

    void EncodeAndWrite(void* arr, size_t size, std::fstream& file,
                        size_t block_size);
    bool ReadAndDecode(void* arr, size_t size, std::fstream& file,
                       size_t block_size);
} // namespace ham_enc
