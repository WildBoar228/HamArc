#include <iostream>
#include <argparser.h>
#include <ham_encoding.h>

using ham_enc::byte_t;

int main(int /*argc*/, char* /*argv*/[]) {
	// TODO: implement HamArc

	size_t n;
	std::cin >> n;
	size_t seq_bytes = (n + 7) / 8;
	byte_t* seq = (byte_t*)malloc(seq_bytes * sizeof(byte_t));
	for (size_t i = 0; i < seq_bytes; ++i) {
		scanf("%d", &seq[i]);
		// std::cout << (byte_t)seq[i] << ":  ";
		// for (int j = 0; j < 8; ++j){
		// 	std::cout << (((int)seq[i] >> j) & 1);
		// }
		// std::cout << '\n';
	}

	std::cout << '\n';
	ham_enc::PrintSeq(seq, n, true);
	std::cout << '\n';

	size_t enc_bit_cnt;
	byte_t* enc = ham_enc::EncodeSequence(seq, n, enc_bit_cnt);

	std::cout << '\n';
	ham_enc::PrintSeq(enc, enc_bit_cnt);
	std::cout << '\n';

	size_t err_index;
	std::cout << "Add error: ";
	std::cin >> err_index;
	ham_enc::XorBit(enc, err_index, 1);
	ham_enc::PrintSeq(enc, enc_bit_cnt);
	std::cout << '\n';

	size_t dec_bit_cnt;
	byte_t* dec = ham_enc::DecodeSequence(enc, enc_bit_cnt, dec_bit_cnt);

	std::cout << '\n';
	ham_enc::PrintSeq(dec, dec_bit_cnt);
	ham_enc::PrintSeq(seq, n);
	std::cout << '\n';

	std::cout << "decoded (" << dec_bit_cnt << "): ";
	for (size_t i = 0; i < (dec_bit_cnt + 7) / 8; ++i) {
		printf("%d ", dec[i]);
	}
	printf("\n");

	return 0;
}
