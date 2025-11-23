#include <cstdlib>
#include <cstring>
#include <iostream>
#include "ham_encoding.h"

namespace ham_enc {
    inline bool IsPowerOfTwo(size_t x) {
        return (x & (x - 1)) == 0;
    }

    inline bool IsParityBit(size_t x) {
        return (x & (x + 1)) == 0;
    }

    inline size_t NthParity(size_t x) {
        return (1 << x) - 1;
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

    size_t CalcEncodedSize(size_t bit_cnt) {
        size_t enc_bit_cnt = bit_cnt;
        while ((1 << (enc_bit_cnt - bit_cnt)) - 1 < enc_bit_cnt) {
            ++enc_bit_cnt;
        }
        return enc_bit_cnt;
    }

    size_t CalcDecodedSize(size_t bit_cnt)
    {
        size_t dec_bit_cnt = bit_cnt;
        for (size_t par = 0; par < bit_cnt; par = par * 2 + 1) {
            --dec_bit_cnt;
        }
        return dec_bit_cnt;
    }

    inline size_t ToBytes(size_t bits) {
        return (bits + 7) / 8;
    }

    byte_t FirstBits(byte_t source, uint8_t cnt) {
        byte_t ans = (source & ((1 << cnt) - 1));
        // printf("FirstBits(%d, %d): %d\n", source, cnt, ans);
        return ans;
    }

    byte_t LastBits(byte_t source, uint8_t cnt) {
        byte_t ans = FirstBits(source >> (8 - cnt), cnt);
        // printf("LastBits(%d, %d): %d\n", source, cnt, ans);
        return ans;
    }

    void GetShiftedBits(const byte_t* source, size_t shift, size_t bit_cnt,
                        byte_t* write_to) {
        size_t start_byte = shift / 8;
        size_t end_byte = (shift + bit_cnt) / 8;
        size_t i = 0;
        size_t take;
        for (size_t i = 0; i * 8 < bit_cnt; ++i) {
            write_to[i] = 0;
            write_to[i] |= LastBits(source[start_byte], 8 - shift % 8);
            ++start_byte;
            // std::cout << "1: "; PrintSeq(&write_to[i], 8 - shift % 8); std::cout << '\n';
            if (start_byte <= end_byte) {
                write_to[i] |= FirstBits(source[start_byte], shift % 8) << (8 - shift % 8);
            }
            // std::cout << "2: "; PrintSeq(&write_to[i], 8); std::cout << '\n';
        }
    }

    void SetShiftedBits(const byte_t* source, size_t shift,
                        size_t bit_cnt, byte_t* write_to) {
        for (size_t i = 0; i < bit_cnt; ++i) {
            SetBitTo(write_to, shift + i, GetBit(source, i));
        }
    }

    void PrintSeq(const byte_t* seq, size_t bit_cnt, bool skip)
    {
        std::cout << "(" << bit_cnt << ")";
        size_t shift = 0;
        size_t enc_i = 0;
        for (size_t i = 0; i < bit_cnt; ++i, ++enc_i) {
            // if (skip && i == bit_cnt - 1) {
            //     std::cout << "|";
            // }
            while (IsParityBit(enc_i) && skip) {
                std::cout << '-';
                ++enc_i;
            }
            std::cout << ham_enc::GetBit(seq, i);
        }
        std::cout << ';';
    }

    byte_t* EncodeBlock(const byte_t* origin, size_t bit_cnt,
                        size_t& enc_bit_cnt) {
        enc_bit_cnt = CalcEncodedSize(bit_cnt);

        // std::cout << "origin: "; ham_enc::PrintSeq(origin, bit_cnt); std::cout << '\n';

        byte_t* encoded = (byte_t*)malloc(ToBytes(enc_bit_cnt) * sizeof(byte_t));
        size_t origin_i = 0;
        // byte_t total_parity = 0;
        for (size_t enc_i = 0; enc_i < enc_bit_cnt; ++enc_i) {
            while (IsParityBit(enc_i)) {
                SetBitTo(encoded, enc_i, 0);
                ++enc_i;
            }
            if (enc_i < enc_bit_cnt) {
                SetBitTo(encoded, enc_i, GetBit(origin, origin_i++));
            }
        }
        
        // for (size_t enc_i = 0; enc_i < enc_bit_cnt - 1; ++enc_i) {
        //     total_parity ^= GetBit(encoded, enc_i);
        // }
        // SetBitTo(encoded, enc_bit_cnt - 1, total_parity);

        for (size_t i = enc_bit_cnt - 1; i != SIZE_MAX; --i) {
            for (size_t bit = 0; bit < sizeof(byte_t) * 8; ++bit) {
                if ((i >> bit) & 1) {
                    XorBit(encoded, NthParity(bit), GetBit(encoded, i));
                }
            }
        }

        // std::cout << "encoded: "; ham_enc::PrintSeq(encoded, enc_bit_cnt); std::cout << '\n';

        return encoded;
    }

    byte_t* DecodeBlock(const byte_t* encoded, size_t enc_bit_cnt,
                        size_t& dec_bit_cnt, bool& failed) {
        dec_bit_cnt = CalcDecodedSize(enc_bit_cnt);

        byte_t* decoded = (byte_t*)malloc(ToBytes(dec_bit_cnt) * sizeof(byte_t));
        for (size_t i = 0; i < ToBytes(dec_bit_cnt); ++i) { decoded[i] = 0; }

        size_t err_index = 0;
        for (size_t par_i = 0; NthParity(par_i) < enc_bit_cnt; ++par_i) {
            bool check = 0;
            for (size_t i = 0; i < enc_bit_cnt; ++i) {
                if ((i >> par_i) & 1) {
                    check ^= GetBit(encoded, i);
                }
            }
            if (check != GetBit(encoded, NthParity(par_i))) {
                // std::cout << NthParity(par_i) << "th bit fuckup\n";
                err_index |= 1 << par_i;
            }
        }

        failed = false;
        if (err_index) {
            // std::cout << "error detected in bit " << err_index << '\n';
            if (err_index > enc_bit_cnt && !IsParityBit(err_index)) {
                std::cout << "WARNING:  cannot decode!\n";
                failed = true;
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

    byte_t* EncodeSequence(const byte_t* buf, size_t buf_size,
                           size_t block_size, size_t& enc_size) {
        if (buf_size == 0) {
            enc_size = 0;
            return nullptr;
        }
        if (block_size < 3) {
            std::cerr << "ERROR: too small Hamming block size!\n";
            return nullptr;
        }

        // std::cout << "\n  EncodeSequence("; PrintSeq(buf, buf_size * 8);
        // std::cout << ", " << block_size << ")\n";

        size_t origin_bits = CalcDecodedSize(block_size);
        size_t block_bytes = ToBytes(block_size);

        byte_t* origin_block = reinterpret_cast<byte_t*>(
            malloc(ToBytes(origin_bits) * sizeof(byte_t))
        );
        byte_t* encoded_block;

        size_t block_cnt = (buf_size * 8 - 1) / origin_bits + 1;
        enc_size = block_cnt * block_bytes;
        // std::cout << "encode (" << buf_size << ", " << block_size << ") -> " << enc_size << '\n';
        byte_t* encoded_seq = reinterpret_cast<byte_t*>(
            malloc(enc_size * sizeof(byte_t))
        );
        
        // std::cout << "buf_size = " << buf_size << ", block_bytes = " << block_bytes << '\n';
        // std::cout << "block_cnt = " << block_cnt << ", origin_bits = " << origin_bits << '\n';

        size_t blocks_copied = 0;
        size_t take;
        for (size_t i = 0; i < buf_size * 8;
             i += origin_bits, ++blocks_copied) {
            // std::cout << "\nbit " << i << "\n";
            take = origin_bits;
            if (i + take > buf_size * 8) {
                take = buf_size * 8 - i;
            }
            GetShiftedBits(buf, i, take, origin_block);
            encoded_block = EncodeBlock(origin_block, origin_bits, block_size);
            // std::cout << "encode bits: "; PrintSeq(origin_block, origin_bits);
            // std::cout << "  ->  "; PrintSeq(encoded_block, block_size); std::cout << '\n';
            // SetShiftedBits(buf, i, take, origin_block);
            memcpy(&encoded_seq[blocks_copied * block_bytes],
                   encoded_block, block_bytes);
        }
        // std::cout << "finished encoding\n";
        // std::cout << "finally: "; PrintSeq(encoded_seq, enc_size * 8); std::cout << '\n';

        free(origin_block);
        free(encoded_block);

        return encoded_seq;
    }
    
    byte_t* DecodeSequence(const byte_t* buf, size_t buf_size,
                           size_t block_size, size_t dec_size,
                           bool& failed) {
        if (buf_size == 0) {
            return nullptr;
        }
        if (block_size < 3) {
            std::cerr << "ERROR: too small Hamming block size!\n";
            return nullptr;
        }

        // std::cout << "\n  DecodeSequence("; PrintSeq(buf, buf_size * 8);
        // std::cout << ", " << block_size << ")\n";

        size_t dec_bits = CalcDecodedSize(block_size);
        size_t block_bytes = ToBytes(block_size);
        size_t block_cnt = buf_size / block_bytes;
        // std::cout << "buf_size = " << buf_size << ", block_bytes = " << block_bytes << '\n';
        // std::cout << "block_cnt = " << block_cnt << ", dec_bits = " << dec_bits << '\n';
        // size_t dec_size = ToBytes(block_cnt * dec_bits / 8);
        // std::cout << "decode (" << buf_size << ", " << block_size << ") -> " << dec_size << '\n';

        size_t blocks_copied = 0;
        size_t take;

        const byte_t* encoded_block;
        byte_t* decoded_block;
        
        byte_t* decoded_seq = reinterpret_cast<byte_t*>(
            malloc(dec_size * sizeof(byte_t))
        );
        
        failed = false;
        bool fail = false;
        for (size_t i = 0; i < block_cnt * dec_bits && i < dec_size * 8;
             i += dec_bits, ++blocks_copied) {
            encoded_block = &buf[blocks_copied * block_bytes];
            decoded_block = DecodeBlock(
                encoded_block,
                block_size, dec_bits, fail
            );
            // std::cout << "decode bits: "; PrintSeq(encoded_block, block_size);
            // std::cout << "  ->  "; PrintSeq(decoded_block, dec_bits); std::cout << '\n';
            if (fail) {
                failed = true;
                break;
            }
            SetShiftedBits(decoded_block, i, dec_bits, decoded_seq);
        }
        // std::cout << "finished decoding\n";
        // std::cout << "finally: "; PrintSeq(decoded_seq, dec_size * 8); std::cout << '\n';

        return decoded_seq;
    }

    size_t SequenceBlowup(size_t seq_size, size_t block_size) {
        size_t origin_bits = CalcDecodedSize(block_size);
        size_t block_bytes = ToBytes(block_size);
        size_t block_cnt = (seq_size * 8 - 1) / origin_bits + 1;
        return block_cnt * block_bytes;
    }

    size_t SequencePreimage(size_t seq_size, size_t block_size) {
        size_t block_bytes = ToBytes(block_size);
        size_t block_cnt = seq_size / block_bytes;
        size_t dec_bits = CalcDecodedSize(block_size);
        return block_cnt * dec_bits / 8;
    }

    void EncodeAndWrite(void* arr, size_t size, std::fstream &file,
                        size_t block_size) {
        size_t enc_size;
        char* enc_meta = ham_enc::EncodeSequence(
            reinterpret_cast<byte_t*>(arr),
            size, block_size, enc_size
        );
        file.write(reinterpret_cast<const char*>(enc_meta), enc_size);
        free(enc_meta);
    }
    
    bool ReadAndDecode(void* arr, size_t size, std::fstream &file,
                       size_t block_size) {
        size_t enc_size = SequenceBlowup(size, block_size);
        std::cout << "blowup(" << size << ") = " << enc_size << '\n';
        char* enc_meta = reinterpret_cast<char*>(malloc(enc_size * sizeof(char)));
        file.read(reinterpret_cast<char*>(enc_meta), enc_size);

        size_t dec_size;
        bool failed = false;
        char* dec_meta = ham_enc::DecodeSequence(
            reinterpret_cast<ham_enc::byte_t*>(enc_meta),
            enc_size, block_size, size, failed
        );
        if (failed || dec_size < size) {  return false; }

        memcpy(arr, dec_meta, size);
        free(enc_meta);
        free(dec_meta);

        return true;
    }
} // namespace ham_enc
