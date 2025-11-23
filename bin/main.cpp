#include <iostream>
#include <filesystem>
#include "argparser.h"
#include "ham_encoding.h"
// #include "ham_file.hpp"

using ham_enc::byte_t;
namespace fs = std::filesystem;

int main(int /*argc*/, char* /*argv*/[]) {
	// const fs::path cur_path = fs::current_path();
	// const fs::path archive_path = cur_path / "archive.haf";
	// const fs::path archive_path2 = cur_path / "archive2.haf";
	// const fs::path merged_arch_path = cur_path / "merged.haf";

	// {
	// 	ham_file::Archive a(ham_file::kDefaultPageSize, 0, archive_path);
	// 	const fs::path add_file_path = cur_path / "tests/resources/cmake.txt";
	// 	a.AddFile(add_file_path);
	// 	const fs::path add_file_path2 = cur_path / "tests/resources/git.txt";
	// 	a.AddFile(add_file_path2);
	// 	const fs::path add_file_path3 = cur_path / "tests/resources/BjarneStroustrup.jpg";
	// 	a.AddFile(add_file_path3);
	// 	const fs::path add_file_path4 = cur_path / "tests/resources/Book.pdf";
	// 	a.AddFile(add_file_path4);
	// 	a.PrintFileList();

	// 	a.CloseArchive();
	// }

	// {
	// 	std::cout << "READ ARCHIVE\n";
	// 	ham_file::Archive a_read(archive_path);
	// 	a_read.PrintFileList();
	// 	a_read.ExtractFiles({"BjarneStroustrup.jpg"});
	// 	a_read.PrintFileList();
	// 	a_read.CloseArchive();
	// }

	// {
	// 	std::cout << "READ ARCHIVE\n";
	// 	ham_file::Archive a_read(archive_path);
	// 	a_read.PrintFileList();
	// 	a_read.DeleteFiles({"cmake.txt", "git.txt"});
	// 	a_read.PrintFileList();
	// 	a_read.CloseArchive();
	// }

	// // {
	// // 	std::cout << "READ ARCHIVE\n";
	// // 	ham_file::Archive a_read(archive_path);
	// // 	a_read.PrintFileList();
	// // 	a_read.ExtractFiles({"Book.pdf"});
	// // 	a_read.PrintFileList();
	// // 	a_read.CloseArchive();
	// // }

	// {
	// 	std::cout << "2nd ARCHIVE\n";
	// 	ham_file::Archive a2(ham_file::kDefaultPageSize, 0, archive_path2);
	// 	const fs::path add_file_path = cur_path / "tests/resources/cmake.txt";
	// 	a2.AddFile(add_file_path);
	// 	const fs::path add_file_path2 = cur_path / "tests/resources/git.txt";
	// 	a2.AddFile(add_file_path2);
	// 	a2.PrintFileList();

	// 	a2.CloseArchive();
	// }

	// {
	// 	std::cout << "\nMERGE\n";
	// 	ham_file::Archive a(archive_path);
	// 	ham_file::Archive a2(archive_path2);
	// 	ham_file::Archive* merged = a.MergeWith(
	// 		a2, ham_file::kDefaultPageSize, merged_arch_path
	// 	);
	// 	std::cout << "merge complete\n";

	// 	a.CloseArchive();
	// 	std::cout << "a closed\n";
	// 	a2.CloseArchive();
	// 	std::cout << "a2 closed\n";
	// 	merged->CloseArchive();
	// 	std::cout << "merged closed\n";
	// 	delete merged;
	// }

	// {
	// 	std::cout << "OPEN MERGED\n";
	// 	ham_file::Archive merged(merged_arch_path);
	// 	merged.PrintFileList();
	// 	merged.ExtractFiles({"Book.pdf", "git.txt"});
	// 	merged.PrintFileList();
	// 	merged.CloseArchive();
	// }

	// return 0;

	size_t n;
	std::cin >> n;
	size_t seq_bytes = ham_enc::ToBytes(n);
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
	byte_t* enc = ham_enc::EncodeBlock(seq, n, enc_bit_cnt);

	std::cout << '\n';
	ham_enc::PrintSeq(enc, enc_bit_cnt);
	std::cout << '\n';

	size_t err_index;
	std::cout << "Add error: ";
	std::cin >> err_index;
	ham_enc::XorBit(enc, err_index, 1);
	ham_enc::PrintSeq(enc, enc_bit_cnt);
	std::cout << '\n';
	
	std::cout << "Add error 2: ";
	std::cin >> err_index;
	ham_enc::XorBit(enc, err_index, 1);
	ham_enc::PrintSeq(enc, enc_bit_cnt);
	std::cout << '\n';

	size_t dec_bit_cnt;
	bool ok;
	byte_t* dec = ham_enc::DecodeBlock(enc, enc_bit_cnt, dec_bit_cnt, ok);
	if (!ok) {
		std::cout << "We lost...\n";
		return 0;
	}

	std::cout << '\n';
	ham_enc::PrintSeq(dec, dec_bit_cnt);
	ham_enc::PrintSeq(seq, n);
	std::cout << '\n';

	std::cout << "decoded (" << dec_bit_cnt << "): ";
	for (size_t i = 0; i < ham_enc::ToBytes(dec_bit_cnt); ++i) {
		printf("%d ", dec[i]);
	}
	printf("\n");

	return 0;
}
