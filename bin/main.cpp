#include <iostream>
#include <filesystem>
#include "argparser.h"
#include "ham_encoding.h"
#include "ham_file.hpp"

using ham_enc::byte_t;
namespace fs = std::filesystem;

int main(int /*argc*/, char* /*argv*/[]) {
	const fs::path cur_path = fs::current_path();
	const fs::path archive_path = cur_path / "archive.haf";

	// {
	// 	ham_file::Archive a(ham_file::kDefaultPageSize, 0, archive_path);
	// 	const fs::path add_file_path = cur_path / "CMakeLists.txt";
	// 	a.AddFile(add_file_path);
	// 	const fs::path add_file_path2 = cur_path / ".gitignore";
	// 	a.AddFile(add_file_path2);
	// 	const fs::path add_file_path3 = cur_path / "tests/resources/Book.pdf";
	// 	a.AddFile(add_file_path3);
	// 	const fs::path add_file_path4 = cur_path / "tests/resources/BjarneStroustrup.jpg";
	// 	a.AddFile(add_file_path4);

	// 	a.CloseArchive();
	// }

	std::cout << "READ ARCHIVE\n";
	ham_file::Archive a_read(archive_path);
	a_read.ExtractFile("Book.pdf");
	a_read.CloseArchive();

	return 0;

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

	// size_t err_index;
	// std::cout << "Add error: ";
	// std::cin >> err_index;
	// ham_enc::XorBit(enc, err_index, 1);
	// ham_enc::PrintSeq(enc, enc_bit_cnt);
	// std::cout << '\n';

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
