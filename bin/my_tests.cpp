#include <cstdlib>
#include <cstdio>
#include <iostream>
#include <fstream>
#include <filesystem>
#include "argparser.h"
#include "ham_encoding.h"
#include "ham_file.hpp"

using ham_enc::byte_t;
namespace fs = std::filesystem;

void TestEncoding() {
	size_t test_count = 1000;
	const size_t test_len = 3;
	const size_t block_size = 7;
	while (test_count--) {
		// (24)111001100110001110010110;
		char bytes[test_len];
		for (size_t i = 0; i < test_len; ++i) {
			bytes[i] = rand() % 256;
		}
		ham_enc::PrintSeq(bytes, test_len * 8); std::cout << '\n';

		std::fstream test_out("test.txt", std::ios::out | std::ios::binary);
		ham_enc::EncodeAndWrite(bytes, sizeof(bytes), test_out, block_size);
		if (test_out.fail()) {
			std::cout << "fail to encode\n";
		}

		test_out.close();
		
		char decoded[test_len];
		std::fstream test_in("test.txt", std::ios::in | std::ios::out | std::ios::binary);

		size_t sz = fs::file_size("test.txt");
		for (size_t i = 2; i < sz; i += 1) {
			test_in.seekg(i);
			char byte;
			test_in.get(byte);
			test_in.seekp(i);
			test_in.put(byte ^ (1 << (i % 9)));
			if (test_in.fail()) {
				std::cout << "dfgd\n";
				return;
			}
		}
		test_in.close();
		test_in.open("test.txt", std::ios::in | std::ios::out | std::ios::binary);

		bool failed = !ham_enc::ReadAndDecode(decoded, sizeof(decoded), test_in, block_size);
		if (failed) { std::cout << "FAILED 1\n"; break; }
		if (test_in.fail()) {
			std::cout << "fail to decode\n";
		}
		test_in.close();
		
		for (size_t i = 0; i < test_len; ++i) {
			if (decoded[i] != bytes[i]) {
				std::cout << test_count << " ERROR!!!\n";
				ham_enc::PrintSeq(decoded, test_len * 8); std::cout << '\n';
				failed = true;
				break;
			}
		}
		if (failed) { std::cout << "FAILED 2\n"; break; }
		std::cout << "ok " << test_count << "\n";
	}
}

int main(int /*argc*/, char* /*argv*/[]) {
	// TestEncoding();
	// return 0;

	const fs::path cur_path = fs::current_path();
	const fs::path archive_path = cur_path / "archive.haf";
	const fs::path archive_path2 = cur_path / "archive2.haf";
	const fs::path merged_arch_path = cur_path / "merged.haf";

	{
		ham_file::Archive a(ham_file::kDefaultPageSize, 7, archive_path);
		// std::cout << ham_enc::SequenceBlowup(4080, 8) << '\n';
		const fs::path add_file_path = cur_path / "tests/resources/cmake.txt";
		a.AddFile(add_file_path);
		const fs::path add_file_path2 = cur_path / "tests/resources/git.txt";
		a.AddFile(add_file_path2);
		const fs::path add_file_path3 = cur_path / "tests/resources/BjarneStroustrup.jpg";
		a.AddFile(add_file_path3);
		const fs::path add_file_path4 = cur_path / "tests/resources/Book.pdf";
		a.AddFile(add_file_path4);
		a.PrintFileList();

		a.CloseArchive();
	}

	{
		std::cout << "spoil...\n";
		std::fstream file(archive_path, std::ios::in | std::ios::out | std::ios::binary);
		size_t sz = fs::file_size(archive_path);
		for (size_t i = 0; i < sz; i += 1) {
			file.seekg(i);
			char byte;
			file.get(byte);
			file.seekp(i);
			file.put(byte ^ 4);
		}
		file.close();
		std::cout << "spoilt\n";
	}

	{
		std::cout << "READ ARCHIVE\n";
		ham_file::Archive a_read(archive_path);
		a_read.PrintFileList();
		a_read.ExtractFiles({"git.txt"});
		a_read.PrintFileList();
		a_read.CloseArchive();
	}

	{
		std::cout << "READ ARCHIVE\n";
		ham_file::Archive a_read(archive_path);
		a_read.PrintFileList();
		a_read.DeleteFiles({
			"cmake.txt", "git.txt"
			// "BjarneStroustrup.jpg",
			// "Book.pdf" 
		});
		a_read.PrintFileList();
		a_read.CloseArchive();
	}

	{
		std::cout << "2nd ARCHIVE\n";
		ham_file::Archive a2(ham_file::kDefaultPageSize, 7, archive_path2);
		const fs::path add_file_path = cur_path / "tests/resources/cmake.txt";
		a2.AddFile(add_file_path);
		const fs::path add_file_path2 = cur_path / "tests/resources/git.txt";
		a2.AddFile(add_file_path2);
		a2.PrintFileList();

		a2.CloseArchive();
	}

	{
		std::cout << "spoil...\n";
		std::fstream file(archive_path2, std::ios::in | std::ios::out | std::ios::binary);
		size_t sz = fs::file_size(archive_path2);
		for (size_t i = 0; i < sz; i += 1) {
			file.seekg(i);
			char byte;
			file.get(byte);
			file.seekp(i);
			file.put(byte ^ (i & 8));
		}
		file.close();
		std::cout << "spoilt\n";
	}

	{
		std::cout << "\nMERGE\n";
		ham_file::Archive a(archive_path);
		ham_file::Archive a2(archive_path2);
		ham_file::Archive* merged = a.MergeWith(
			a2, ham_file::kDefaultPageSize, 15, merged_arch_path
		);
		std::cout << "merge complete\n";
		merged->PrintFileList();

		a.CloseArchive();
		std::cout << "a closed\n";
		a2.CloseArchive();
		std::cout << "a2 closed\n";
		merged->CloseArchive();
		std::cout << "merged closed\n";
		delete merged;
	}

	{
		std::cout << "spoil...\n";
		std::fstream file(merged_arch_path, std::ios::in | std::ios::out | std::ios::binary);
		size_t sz = fs::file_size(merged_arch_path);
		for (size_t i = 0; i < sz; i += 2) {
			file.seekg(i);
			char byte;
			file.get(byte);
			file.seekp(i);
			file.put(byte ^ (i & 8));
		}
		file.close();
		std::cout << "spoilt\n";
	}

	{
		std::cout << "OPEN MERGED\n";
		ham_file::Archive merged(merged_arch_path);
		std::cout << "merged opened\n";
		merged.PrintFileList();
		merged.ExtractFiles({"git.txt", "BjarneStroustrup.jpg", "Book.pdf"});
		merged.PrintFileList();
		merged.CloseArchive();
	}

	std::cout << "victory!\n";

	return 0;

	size_t n;
	std::cin >> n;
	size_t seq_bytes = ham_enc::ToBytes(n);
	byte_t* seq = (byte_t*)malloc(seq_bytes * sizeof(byte_t));
	for (size_t i = 0; i < seq_bytes; ++i) {
		scanf("%d", &seq[i]);
	}

	// size_t shift = 13;
	// byte_t* seq2 = (byte_t*)malloc(seq_bytes * sizeof(byte_t));
	// ham_enc::PrintSeq(seq, n); std::cout << '\n';
	// ham_enc::GetShiftedBits(seq, shift, n - shift, seq2);
	// ham_enc::PrintSeq(seq2, n - shift); std::cout << '\n';

	size_t enc_size, dec_size;
	bool failed_to_decode = false;
	byte_t* encoded = ham_enc::EncodeSequence(seq, seq_bytes, 8, enc_size);
	encoded[2] ^= 1;
	byte_t* decoded = ham_enc::DecodeSequence(encoded, enc_size, 8,
											  dec_size, failed_to_decode);
	if (failed_to_decode) {
		std::cout << "We lost...\n";
	}

	ham_enc::PrintSeq(seq, n); std::cout << '\n';
	ham_enc::PrintSeq(decoded, dec_size * 8); std::cout << '\n';

	return 0;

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
