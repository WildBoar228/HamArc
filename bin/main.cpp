#include <cstdlib>
#include <iostream>
#include <filesystem>
#include <string>
#include <vector>
#include "argparser.h"
#include "ham_encoding.h"
#include "ham_file.hpp"
#include "argparser.h"

using ham_enc::byte_t;
namespace fs = std::filesystem;

nargparse::ArgumentParser parser;

enum class Action {
	kCreateArchive,
	kShowFileList,
	kExtractFile,
	kAppendFile,
	kDeleteFile,
	kConcatenate
};

const size_t kMaxPathLength = 512;
const size_t kMaxFileCount = 512;

char archive_name[kMaxPathLength];
char file_name[kMaxPathLength];
size_t file_count = 0;
int page_size = ham_file::kDefaultPageSize;
int block_size = ham_file::kEncodingParamForMeta;

bool CanBeBlockSize(const int& x) {
	return (x & (x + 1)) == 0; // 2^m - 1
}

void Append(std::vector<std::string>& files);

void CreateArchive(std::vector<std::string>& files) {
	ham_file::Archive a(page_size, block_size, archive_name);
	a.CloseArchive();
	Append(files);
}

void FileList() {
	ham_file::Archive a(archive_name);
	a.PrintFileList();
	a.CloseArchive();
}

void Extract(std::vector<std::string>& files) {
	ham_file::Archive a(archive_name);
	a.ExtractFiles(files);
	a.CloseArchive();
}

void Append(std::vector<std::string>& files) {
	ham_file::Archive a(archive_name);
	for (size_t i = 0; i < files.size(); ++i) {
		a.AddFile(files[i]);
	}
	a.CloseArchive();
}

void DeleteFiles(std::vector<std::string>& files) {
	ham_file::Archive a(archive_name);
	a.DeleteFiles(files);
	a.CloseArchive();
}

void Concat(std::string arch1, std::string arch2) {
	ham_file::Archive a1(arch1);
	ham_file::Archive a2(arch2);
	ham_file::Archive* merged = a1.MergeWith(a2, page_size, block_size,
											 archive_name);
	merged->CloseArchive();
	delete merged;
}

int main(int argc, char* argv[]) {
	bool create = false;
	bool show_list = false;
	bool extract = false;
	bool append = false;
	bool del = false;
	bool concatenate = false;

	parser = nargparse::CreateParser("hamarc");
	nargparse::AddFlag(parser, "-c", "--create", &create, "create archive");
	nargparse::AddArgument(parser, "-f", "--file", &archive_name, "archive path");
	nargparse::AddFlag(parser, "-l", "--list", &show_list, "show archive's file list");
	nargparse::AddFlag(parser, "-x", "--extract", &extract, "extract files from archive");
	nargparse::AddFlag(parser, "-a", "--append", &append, "append file to archive");
	nargparse::AddFlag(parser, "-d", "--delete", &del, "delete file from archive");
	nargparse::AddFlag(parser, "-A", "--concatenate", &concatenate, "concatenate archives");
	nargparse::AddArgument(parser, nullptr, nullptr, file_name, "files",
						   nargparse::kNargsZeroOrMore);
	nargparse::AddArgument(parser, "-p", "--page-size", &page_size, "page size",
						   nargparse::kNargsOptional);
	nargparse::AddArgument(parser, "-b", "--block-size", &block_size, "encoding block size",
						   nargparse::kNargsOptional, CanBeBlockSize, "2^m - 1");
	nargparse::AddHelp(parser);

	if (!nargparse::Parse(parser, argc, argv)) {
		std::cerr << "Wrong arguments!\n\n";
		nargparse::PrintHelp(parser);
		return 1;
	}

	std::vector<std::string> files;
	file_count = nargparse::GetRepeatedCount(parser, "files");
	const char* name;
	for (size_t i = 0; i < file_count; ++i) {
		nargparse::GetRepeated(parser, "files", i, &name);
		files.push_back(std::string(name));
	}
	
	for (size_t i = 0; i < file_count; ++i) {
		std::cout << files[i];
		std::cout << '\n';
	}

	if (create) {
		std::cout << "Create " << archive_name << "\n";
		CreateArchive(files);
	} else if (show_list) {
		std::cout << "Show file list\n";
		FileList();
	} else if (extract) {
		std::cout << "Extract files...\n";
		file_count = nargparse::GetRepeatedCount(parser, "files");
		Extract(files);
	} else if (append) {
		std::cout << "Append files...\n";
		Append(files);
	} else if (del) {
		std::cout << "Delete files...\n";
		DeleteFiles(files);
	} else if (concatenate) {
		std::cout << "Concatenate archives\n";
		if (files.size() < 2) {
			std::cerr << "ERROR: pass 2 archives as free arguments.\n";
			return 2;
		}
		Concat(files[0], files[1]);
	}

	return 0;
}


/*
build/bin/hamarc --create --file=archive.haf
build/bin/hamarc -a --file=archive.haf tests/resources/cmake.txt tests/resources/git.txt tests/resources/BjarneStroustrup.jpg tests/resources/Book.pdf
build/bin/hamarc --list --file=archive.haf
build/bin/hamarc -x --file=archive.haf git.txt
build/bin/hamarc --list --file=archive.haf
build/bin/hamarc -d --file=archive.haf cmake.txt git.txt
build/bin/hamarc --list --file=archive.haf

build/bin/hamarc --create --file=archive2.haf
build/bin/hamarc -a --file=archive2.haf tests/resources/cmake.txt tests/resources/git.txt
build/bin/hamarc --list --file=archive2.haf
build/bin/hamarc -A -f merged.haf archive.haf archive2.haf
build/bin/hamarc --list --file=merged.haf
build/bin/hamarc -x -f merged.haf 
*/