#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cstdlib>
#include "ham_file.hpp"
#include "ham_encoding.h"



namespace fs = std::filesystem;

namespace ham_file {
    std::string FileNameFromPath(const fs::path& file_path) {
        return file_path.filename().u8string();
    }

    FilePage::~FilePage() {
        // DEBUG_LOG("~FilePage(%x)\n", this);
        if (next_ != nullptr) { delete next_; }
    }

    FilePage* FilePage::NextPage() {
        if (next_ == nullptr) {
            if (next_page_start_ == kNoPage) {
                return nullptr;
            } else {
                AddNextPage(archive_.LoadPage(next_page_start_));
                return next_;
            }
        } else {
            return next_;
        }
    }

    FilePage* FilePage::PrevPage() {
        if (prev_ == nullptr) {
            if (prev_page_start_ == kNoPage) {
                return nullptr;
            } else {
                AddPrevPage(archive_.LoadPage(prev_page_start_));
                return prev_;
            }
        } else {
            return prev_;
        }
    }

    size_t FilePage::ReadFromPage(char* buf, size_t buf_size, size_t shift) {
        DEBUG_LOG("page(%d).ReadFromPage(buf=%x, buf_size=%d, shift=%d) %d\n",
                  start_pos_, buf, buf_size, shift, data_start_ + shift);
        if (shift >= archive_.PageDataLen()) { return 0; }
        size_t read_cnt = buf_size;
        if (shift + read_cnt > archive_.PageDataLen()) {
            read_cnt = archive_.PageDataLen() - shift;
        }
        archive_.GetIo().seekg(data_start_ + shift);
        if (archive_.GetIo().fail()) {
            // std::cerr << "FAILED seekg to " << data_start_ + shift << "\n";
        }
        archive_.GetIo().read(buf, read_cnt);
        if (archive_.GetIo().fail()) {
            // std::cerr << "FAILED to read data: " << archive_.GetIo().gcount() << "/" << read_cnt << "\n";
        }

        return read_cnt;
    }

    size_t FilePage::WriteToPage(const char* buf, size_t buf_size,
                               size_t shift) {
        DEBUG_LOG("page(%d).WriteToPage(buf=%x, buf_size=%d, shift=%d)\n",
                  start_pos_, buf, buf_size, shift);
        if (shift >= archive_.PageDataLen()) { return 0; }
        size_t write_cnt = buf_size;
        if (shift + write_cnt > archive_.PageDataLen()) {
            write_cnt = archive_.PageDataLen() - shift;
        }
        archive_.GetIo().seekp(data_start_ + shift);
        if (archive_.GetIo().fail()) {
            std::cerr << "FAILED seekp to " << data_start_ + shift << "\n";
        }
        archive_.GetIo().write(buf, write_cnt);
        if (archive_.GetIo().fail()) {
            std::cerr << "FAILED to write data\n";
        }

        return write_cnt;
    }

    void FilePage::MoveDataToAnother(FilePage *other) {
        size_t buf_size = archive_.PageDataLen();
        char* buf = (char*)malloc(buf_size * sizeof(char));
        ReadFromPage(buf, buf_size);
        other->WriteToPage(buf, buf_size);
        free(buf);
    }

    // void FilePage::WriteMeta() {
    //     // DEBUG_LOG("WriteMeta(seek %d, write" ")\n", start_pos_, prev_, next_);
    //     archive_.GetIo().seekp(start_pos_);

    //     archive_.GetIo().write(
    //         reinterpret_cast<const char*>(&prev_page_start_),
    //         sizeof(prev_page_start_)
    //     );
    //     archive_.GetIo().write(
    //         reinterpret_cast<const char*>(&next_page_start_),
    //         sizeof(next_page_start_)
    //     );
    // }

    void FilePage::WriteMeta() {
        // DEBUG_LOG("WriteMeta(seek %d, write" ")\n", start_pos_, prev_, next_);
        archive_.GetIo().seekp(start_pos_);
        // std::cout << "enc: " << prev_page_start_ << " -> .. -> " << next_page_start_ << '\n';
        size_t meta[] = {prev_page_start_, next_page_start_};
        ham_enc::EncodeAndWrite(
            meta, sizeof(meta), archive_.GetIo(), kEncodingParamForMeta
        );
    }

    // void FilePage::LoadMeta() {
    //     DEBUG_LOG("FilePage(%x)::LoadMeta(seek %d)\n", this, start_pos_);
    //     char num_buf[sizeof(size_t)];
    //     archive_.GetIo().clear();
    //     archive_.GetIo().seekg(start_pos_);
    //     if (archive_.GetIo().fail()) {
    //         std::cerr << "failed to read " << start_pos_ << "\n";
    //     }
        
    //     archive_.GetIo().read(
    //         reinterpret_cast<char*>(&prev_page_start_), sizeof(prev_page_start_)
    //     );
        
    //     archive_.GetIo().read(
    //         reinterpret_cast<char*>(&next_page_start_), sizeof(next_page_start_)
    //     );
    //     DEBUG_LOG("   Linked list:  %x->..->%x\n", prev_page_start_, next_page_start_);
    // }

    void FilePage::LoadMeta() {
        DEBUG_LOG("FilePage(%x)::LoadMeta(seek %d)\n", this, start_pos_);
        char num_buf[sizeof(size_t)];
        archive_.GetIo().clear();
        archive_.GetIo().seekg(start_pos_);
        if (archive_.GetIo().fail()) {
            std::cerr << "failed to read " << start_pos_ << "\n";
        }
        
        size_t meta[2];

        if (!ham_enc::ReadAndDecode(meta, sizeof(meta),
                                    archive_.GetIo(), kEncodingParamForMeta)) {
            std::cerr << "ERROR: archive is broken\n";
            throw std::exception();
        }
        prev_page_start_ = meta[0];
        next_page_start_ = meta[1];
        
        std::cout << prev_page_start_ << " -> .. -> " << next_page_start_ << '\n';
        DEBUG_LOG("   Linked list:  %x->..->%x\n", prev_page_start_, next_page_start_);
    }

    void FilePage::AddNextPage(FilePage* page) {
        if (page == nullptr) { page = archive_.AllocatePage(); }
        DEBUG_LOG("FilePage(%d)->AddNextPage(FilePage(%d))\n", start_pos_, page->start_pos_);
        next_ = page;
        next_page_start_ = next_->start_pos_;
        page->prev_ = this;
        page->prev_page_start_ = start_pos_;
    }

    void FilePage::AddPrevPage(FilePage* page) {
        if (page == nullptr) { return; }
        DEBUG_LOG("FilePage(%d)->AddPrevPage(FilePage(%d))\n", start_pos_, page->start_pos_);
        prev_ = page;
        prev_page_start_ = prev_->start_pos_;
        page->next_ = this;
        page->next_page_start_ = start_pos_;
    }

    void FilePage::SavePageChain() {
        DEBUG_LOG("SavePageChain(%d)\n", start_pos_);
        FilePage* page = this;
        while (page != nullptr) {
            page->WriteMeta();
            page = page->next_;
        }
    };

    File::File(Archive& archive) : archive_(archive) {
        DEBUG_LOG("File(Archive& archive)\n");
        head_page_ = archive.AllocatePage();
    }

    File::File(Archive &archive, FilePage *page) : archive_(archive) {
        head_page_ = page;
    }

    File::File(Archive& archive, FilePage* page,
               std::string& name, size_t file_size) : archive_(archive) {
        DEBUG_LOG("File(Archive&, FilePage*, std::string&, size_t)\n");
        head_page_ = page;
        file_name_ = name;
        file_size_ = file_size;
    }

    File::File(Archive& archive,
               const fs::path& origin_path): File(archive) {
        DEBUG_LOG("File(origin_path=%s)\n", origin_path.c_str());
        std::fstream origin_file( origin_path, std::ios::in | std::ios::binary);
        if (origin_file.fail()) {
            std::cerr << "Failed to open file " << origin_path << '\n';
            return;
        }
        file_name_ = FileNameFromPath(origin_path);
        file_size_ = 0;
        size_t buf_size = kIoBufferSize;
        char* buf = (char*)malloc(buf_size * sizeof(char));
        
        while (!origin_file.eof()) {
            DEBUG_LOG("\nnew page\n");
            origin_file.read(buf, buf_size);
            size_t read_cnt = origin_file.gcount();
            if (origin_file.fail() && !origin_file.eof()) {
                std::cerr << "Can't read from " << origin_path << "(" << read_cnt << ")" << "!\n";
                break;
            }
            file_size_ += read_cnt;
            Write(read_cnt);
            Write(buf, read_cnt);
        }
        free(buf);
        origin_file.close();

        // Reopen();
    }

    File::~File() {
        // DEBUG_LOG("~File()\n");
        if (head_page_ != nullptr) { delete head_page_; }
    }

    bool File::SeekPos(size_t& cur_pos, FilePage*& cur_page,
                       size_t pos, bool add_next) {
        if (pos >= archive_.ArchiveSize()) {
            std::cerr << "ERROR: try to acces position " << pos << '\n';
            return false;
        }
        size_t cur_page_num = cur_pos / archive_.PageDataLen();
        size_t target_page_num = pos / archive_.PageDataLen();
        while (cur_page_num < target_page_num) {
            if (cur_page->IsLastPage()) {
                if (add_next) {
                    cur_page->AddNextPage();
                } else {
                    cur_page = head_page_;
                    cur_pos = 0;
                    return false;
                }
            }
            cur_page = cur_page->NextPage();
            ++cur_page_num;
        }
        while (cur_page_num > target_page_num) {
            if (cur_page->IsFirstPage()) {
                cur_page = head_page_;
                cur_pos = 0;
                return false;
            }
            cur_page = cur_page->PrevPage();
            --cur_page_num;
        }
        cur_pos = pos;
        return true;
    }

    bool File::SeekWrite(size_t pos, bool add_next) {
        // DEBUG_LOG("File::SeekWrite(pos=%d, add_next=%d), write_pos_=%d\n",
        //           pos, add_next, write_pos_);
        return SeekPos(write_pos_, write_page_, pos, add_next);
    }

    bool File::SeekRead(size_t pos, bool add_next) {
        // DEBUG_LOG("File::SeekRead(pos=%d, add_next=%d), read_pos_=%d\n",
        //           pos, add_next, read_pos_);
        return SeekPos(read_pos_, read_page_, pos, add_next);
    }

    void File::Write(const char *buf, size_t buf_size)
    {
        size_t enc_size = 0;
        char* encoded = ham_enc::EncodeSequence(
            buf, buf_size, archive_.EncodingBlock(), enc_size
        );
        size_t got = 0;

        while (got < enc_size) {
            DEBUG_LOG("File::Write(encoded=%x, enc_size=%d)\n", encoded, enc_size - got);
            if (write_page_ == nullptr) {
                write_page_ = head_page_;
            }

            size_t write_cnt = write_page_->WriteToPage(
                &encoded[got], enc_size - got,
                write_pos_ % archive_.PageDataLen()
            );
            SeekWrite(write_pos_ + write_cnt, true);
            got += write_cnt;
        }

        free(encoded);
    }

    void File::Write(size_t num) {
        Write((const char*)&num, sizeof(num));
    }

    void File::Write(void* buf, size_t len) {
        Write((const char*)buf, len);
    }

    void File::Write(const std::string& buf) {
        if (buf.empty()) return;
        Write(buf.c_str(), buf.size() * sizeof(buf[0]));
    }

    void File::Read(char* buf, size_t buf_size) {
        size_t enc_size = ham_enc::SequenceBlowup(buf_size, archive_.EncodingBlock());
        char* encoded = reinterpret_cast<char*>(malloc(enc_size * sizeof(char)));
        size_t got = 0;

        while (got < enc_size) {
            DEBUG_LOG("File::Read(enc_read=%x, enc_size=%d)\n", encoded, enc_size - got);
            if (read_page_ == nullptr) {
                read_page_ = head_page_;
            }

            size_t read_cnt = read_page_->ReadFromPage(
                &encoded[got], enc_size - got,
                read_pos_ % archive_.PageDataLen()
            );
            SeekRead(read_pos_ + read_cnt);
            if (read_cnt == 0 && got < enc_size) {
                std::cerr << "WTF???\n";
                break;
            }

            got += read_cnt;
        }

        bool failed = false;
        char* decoded = ham_enc::DecodeSequence(encoded, enc_size,
                                                archive_.EncodingBlock(),
                                                buf_size, failed);
        memcpy(buf, decoded, buf_size);
        
        if (failed) {
            std::cerr << "ERROR: archive is broken\n";
            throw std::exception();
        }

        free(encoded);
        free(decoded);
    }

    void File::Read(size_t& num) {
        Read(reinterpret_cast<char*>(&num), sizeof(num));
    }

    void File::Read(void* buf, size_t len) {
        Read(reinterpret_cast<char*>(buf), len);
    }

    void File::Read(std::string &buf) {
        if (buf.empty()) return;
        Read(&buf[0], buf.size() * sizeof(buf[0]));
    }

    void File::Reopen() {
        size_t head_start = head_page_->StartPos();
        // head_page_->SavePageChain();
        delete head_page_;
        head_page_ = archive_.LoadPage(head_start);
    }

    void File::Close()
    {
        DEBUG_LOG("File(%s)::Close()\n", file_name_.c_str());
        if (head_page_ != nullptr) { head_page_->SavePageChain(); }
    }

    Archive::Archive(size_t page_size, size_t encoding_block_bits,
                     const fs::path& arch_path)
            : page_size_(page_size),
              enc_block_size_(encoding_block_bits),
              arch_path_(arch_path),
              arch_file_(arch_path, std::ios::out | std::ios::binary) {
        DEBUG_LOG("Archive(page_size=%d, enc_block_size=%d, arch_path=%s)\n",
                  page_size, encoding_block_bits, arch_path.c_str());
        if (arch_file_.fail()) {
            std::cerr << "ERROR: can't create archive " << arch_path_ << '\n';
            throw std::exception();
        }
        std::cout << "start\n";
        SaveArchiveMeta();
        description_ = new File(*this);
    }

    Archive::Archive(const fs::path& arch_path)
            : arch_path_(arch_path),
              arch_file_(arch_path, std::ios::in | std::ios::out | std::ios::binary) {
        DEBUG_LOG("Archive(arch_path=%s)\n", arch_path.c_str());
        if (arch_file_.fail()) {
            std::cerr << "ERROR: can't open archive " << arch_path_ << '\n';
            throw std::exception();
        }
        std::cout << "start 2\n";
        std::cout << "archive size:  " << fs::file_size(arch_path_) << '\n';
        LoadDescription();
		std::cout << "archive created\n";
    }

    Archive::~Archive() {
        DEBUG_LOG("~Archive()\n");
        delete description_;
        for (size_t i = 0; i < files_.size(); ++i) {
            delete files_[i];
        }
    }

    FilePage* Archive::AllocatePage() {
        DEBUG_LOG("> AllocatePage()\n");
        ++page_cnt_;
        char* empty_page = (char*)calloc(page_size_, sizeof(char));
        arch_file_.seekp(0, std::ios_base::end);
        arch_file_.write(empty_page, page_size_);
        free(empty_page);
        FilePage* page = new FilePage(ArchiveSize() - page_size_, *this, nullptr, nullptr);
        return page;
    }

    FilePage* Archive::LoadPage(size_t start_pos) {
        DEBUG_LOG("LoadPage(start_pos = %x (%d))\n", start_pos, start_pos);
        if (start_pos + page_size_ > ArchiveSize()) {
            DEBUG_LOG("page_size_ = %d, lhs = %x, archive size = %x\n",
                      page_size_, start_pos + page_size_, ArchiveSize());
            std::cerr << "ERROR: broken page starts at " << start_pos << '\n';
            throw std::exception();
        }
        FilePage* page = new FilePage(start_pos, *this);
        page->LoadMeta();
        return page;
    }

    void Archive::AddFile(const fs::path& file_path) {
        DEBUG_LOG("AddFile(file_path = %s)\n", file_path.c_str());

        std::string file_name = FileNameFromPath(file_path);
        if (FindFileByName(file_name) != kNoFile) {
            std::cerr << "WARNING: file with name " << file_name
                      << " already exists in archive " << arch_path_ << "\n";
            return;
        }

        File* file = new File(*this, file_path);
        files_.push_back(file);
    }

    size_t Archive::FindFileByName(const std::string &name) {
        for (size_t i = 0; i < files_.size(); ++i) {
            if (files_[i]->FileName() == name) {
                return i;
            }
        }
        return kNoFile;
    }

    void Archive::DeleteFiles(const std::vector<std::string>& del_files) {
        DEBUG_LOG("\nDeleteFiles(%d files)", del_files.size());
        std::vector<bool> file_remains(files_.size(), true);
        std::vector<size_t> del_pages_start;
        description_->Reopen();
        for (size_t i = 0; i < files_.size(); ++i) {
            for (size_t j = 0; j < del_files.size(); ++j) {
                if (del_files[j] == files_[i]->FileName()) {
                    file_remains[i] = false;
                    break;
                }
            }
            if (file_remains[i]) {
                files_[i]->Reopen();
                DEBUG_LOG("1 ");
            } else {
                FilePage* page = files_[i]->Head();
                while (page != nullptr) {
                    del_pages_start.push_back(page->StartPos());
                    page = page->NextPage();
                }
                DEBUG_LOG("0 ");
            }
        }
        DEBUG_LOG("\nDelete pages:");

        std::sort(del_pages_start.begin(), del_pages_start.end());
        size_t clear_pages_cnt = del_pages_start.size();
        for (size_t i = 0; i < del_pages_start.size(); ++i) {
            DEBUG_LOG("%x ", del_pages_start[i]);
        }
        DEBUG_LOG("\n\n");

        size_t tail_start = ArchiveSize() - clear_pages_cnt * page_size_;
        DEBUG_LOG("clear_pages_cnt = %d\n", clear_pages_cnt);
        DEBUG_LOG("tail_start = %x\n", tail_start);
        size_t move_from_pos = ArchiveSize() - page_size_;

        for (size_t i = 0; i < files_.size(); ++i) {
            if (file_remains[i]) { continue; }
            
            DEBUG_LOG("\nDelete file %d\n", i);
            
            FilePage* move_to = files_[i]->Head();
            while (move_to != nullptr) {
                if (move_to->StartPos() >= tail_start) {
                    move_to = move_to->NextPage();
                    continue;
                }
                while (std::binary_search(del_pages_start.begin(),
                                          del_pages_start.end(),
                                          move_from_pos)) {
                    move_from_pos -= page_size_;
                }
                DEBUG_LOG("move to %x from %x\n", move_to->StartPos(), move_from_pos);
                FilePage* move_from = LoadPage(move_from_pos);
                DEBUG_LOG("replacement:\n");
                FilePage* replacement = new FilePage(
                    move_to->StartPos(),
                    *this, move_from->PrevPage(), move_from->NextPage()
                );
                if (move_from->IsFirstPage()) {
                    for (size_t j = 0; j < files_.size(); ++j) {
                        if (files_[j]->HeadPos() == move_from->StartPos()) {
                            std::string file_name = files_[j]->FileName();
                            File* new_file = new File(
                                *this, LoadPage(replacement->StartPos()),
                                file_name,
                                files_[j]->FileSize()
                            );
                            delete files_[j];
                            files_[j] = new_file;
                        }
                    }
                }
                DEBUG_LOG("replacement = (%x->..->%x):\n", move_from->PrevPage(), move_from->NextPage());
                DEBUG_LOG("move data:\n");
                move_from->MoveDataToAnother(replacement);
                DEBUG_LOG("clear:\n");
                if (replacement->PrevPage() != nullptr) {
                    replacement->PrevPage()->SavePageChain();
                    delete replacement->PrevPage();
                } else {
                    replacement->SavePageChain();
                    delete replacement;
                }
                move_from->Isolate();
                delete move_from;
                DEBUG_LOG("\n");

                move_to = move_to->NextPage();
                move_from_pos -= page_size_;
            }
        }
        
        size_t new_file_count = 0;
        description_->Reopen();
        for (size_t i = 0; i < files_.size(); ++i) {
            if (file_remains[i]) {
                files_[i]->Reopen();
                files_[new_file_count++] = files_[i];
            }
        }
        files_.resize(new_file_count);
        page_cnt_ -= clear_pages_cnt;

        fs::resize_file(arch_path_, ArchiveSize());
    }

    void Archive::ExtractFiles(const std::vector<std::string>& extr_files) {
        DEBUG_LOG("\nExtractFiles(%d files)", extr_files.size());
        for (size_t i = 0; i < files_.size(); ++i) {
            for (size_t j = 0; j < extr_files.size(); ++j) {
                if (extr_files[j] == files_[i]->FileName()) {
                    ExtractFile(i);
                }
            }
        }

        DeleteFiles(extr_files);
    }

    void Archive::PrintFileList() {
        std::cout << "Files in archive " << arch_path_ << ":\n";
        for (size_t i = 0; i < files_.size(); ++i) {
            std::cout << " * " << files_[i]->FileName() << "("
                      << files_[i]->FileSize() << " bytes)" << '\n';
        }
        std::cout << '\n';
    }

    Archive* Archive::MergeWith(Archive& other, size_t page_size,
                                size_t enc_block_size,
                                const fs::path& arch_path) {
        Archive* result = new Archive(page_size, enc_block_size, arch_path);
        std::string file_name;
        fs::path temp_path;
        for (size_t i = 0; i < files_.size(); ++i) {
            file_name = files_[i]->FileName();
            temp_path = fs::current_path() / file_name;
            ExtractFile(i, temp_path);
            result->AddFile(temp_path);
            fs::remove(temp_path);
        }
        for (size_t i = 0; i < other.files_.size(); ++i) {
            file_name = other.files_[i]->FileName();
            temp_path = fs::current_path() / file_name;
            other.ExtractFile(i, temp_path);
            result->AddFile(temp_path);
            fs::remove(temp_path);
        }
        return result;
    }

    void Archive::ExtractFile(size_t file_idx, fs::path extract_path) {
        DEBUG_LOG("\nExtractFile(%d, %s)", file_idx, extract_path.c_str());
        std::fstream extract_to(extract_path, std::ios::out | std::ios::binary);
        if (extract_to.fail()) {
            std::cerr << "Failed to open file " << extract_path << '\n';
            return;
        }
        size_t buf_size = ham_enc::SequenceBlowup(kIoBufferSize, enc_block_size_);
        char* buf = (char*)malloc(buf_size * sizeof(char));
        size_t remaining = files_[file_idx]->FileSize();
        bool failed = false;
        while (remaining > 0) {
            DEBUG_LOG("\nnew page(remaining = %d of %d)\n", remaining,
                      files_[file_idx]->FileSize());
            if (remaining <= buf_size) { buf_size = remaining; }
            files_[file_idx]->Read(buf_size);
            std::cout << "got buf_size = " << buf_size << ", remaining = " << remaining << '\n';
            files_[file_idx]->Read(buf, buf_size);
            if (failed) {
                std::cerr << "ERROR: archive is broken\n";
                throw std::exception();
            }
            remaining -= buf_size;
            extract_to.write(buf, buf_size);
        }
        files_[file_idx]->SeekRead(0);
        free(buf);
        extract_to.close();
        std::cout << "Extracted " << extract_path << " from " << arch_path_ << '\n';
    }

    void Archive::ExtractFile(size_t file_idx)
    {
        DEBUG_LOG("\nExtractFile(%d)", file_idx);
        fs::path extract_path = arch_path_.parent_path() /
                                files_[file_idx]->FileName();
        ExtractFile(file_idx, extract_path);
    }

    void Archive::SaveArchiveMeta() {
        DEBUG_LOG("SaveArchiveMeta(page_size=%d, page_cnt=%d)\n",
                   page_size_, page_cnt_);
        arch_file_.seekp(0);
        size_t meta[] = {page_size_, page_cnt_, enc_block_size_};
        ham_enc::EncodeAndWrite(meta, sizeof(meta), arch_file_,
                                kEncodingParamForMeta);
        // arch_file_.write(reinterpret_cast<const char*>(&page_size_), sizeof(size_t));
        // arch_file_.write(reinterpret_cast<const char*>(&page_cnt_), sizeof(size_t));
        // arch_file_.write(reinterpret_cast<const char*>(&enc_block_size_), sizeof(size_t));
    }

    void Archive::LoadArchiveMeta() {
        DEBUG_LOG("LoadArchiveMeta");
        arch_file_.seekg(0);
        size_t meta[3];
        bool failed;
        if (!ham_enc::ReadAndDecode(meta, sizeof(meta), arch_file_,
                                    kEncodingParamForMeta)) {
            std::cerr << "ERROR: archive is damaged\n";
            throw std::exception();
        }
        page_size_ = meta[0];
        page_cnt_ = meta[1];
        enc_block_size_ = meta[2];
        // arch_file_.read(reinterpret_cast<char*>(&page_size_), sizeof(size_t));
        // arch_file_.read(reinterpret_cast<char*>(&page_cnt_), sizeof(size_t));
        // arch_file_.read(reinterpret_cast<char*>(&enc_block_size_), sizeof(size_t));
        DEBUG_LOG("(page_size=%d, page_cnt=%d, enc_block_size_=%d)\n",
                  page_size_, page_cnt_, enc_block_size_);
    }

    void Archive::CloseArchive() {
        DEBUG_LOG("CloseArchive(%s);\n", arch_path_.c_str());
        if (!have_problems) {
            SaveDescription();
            description_->Close();
            for (size_t i = 0; i < files_.size(); ++i) {
                files_[i]->Close();
            }
        } else {
            std::cerr << "(!) Emergency exit, don't save.\n";
        }
    }

    void Archive::SaveDescription() {
        DEBUG_LOG("\nSaveDescription()\n");
        std::string file_list;
        description_->SeekWrite(0);
        description_->Write(files_.size());
        for (size_t i = 0; i < files_.size(); ++i) {
            DEBUG_LOG("\nSave file %d of %d\n", i + 1, files_.size());
            description_->Write(files_[i]->FileName().size());
            description_->Write(files_[i]->FileName());
            description_->Write(files_[i]->FileSize());
            description_->Write(files_[i]->HeadPos());
        }
        SaveArchiveMeta();
    }

    void Archive::LoadDescription() {
        DEBUG_LOG("LoadDescription()\n");
        LoadArchiveMeta();
        DEBUG_LOG("Archive size = %d\n", ArchiveSize());
        if (arch_file_.fail()) {
            std::cerr << "ERROR: wrong archive format: " << arch_path_ << '\n';
            throw std::exception();
        }
        if (description_ != nullptr) {
            delete description_;
        }
        description_ = new File(*this, LoadPage(kArchiveMetaSize));
        size_t files_cnt;
        size_t file_name_length;
        std::string file_name;
        size_t file_size;
        size_t file_start_pos;
        char trash = '\n';

        description_->Read(files_cnt);
        DEBUG_LOG("files_cnt = %d\n", files_cnt);
        if (files_cnt > ArchiveSize()) {
            std::cerr << "ERROR: too big file count (probably wrong format)\n";
            throw std::exception();
        }
        files_.resize(files_cnt);
        for (size_t i = 0; i < files_.size(); ++i) {
            DEBUG_LOG("\nLoad file %d of %d\n", i + 1, files_.size());
            description_->Read(file_name_length);
            file_name.resize(file_name_length);
            description_->Read(file_name);
            std::cout << "name: " << file_name << '\n';
            description_->Read(file_size);
            description_->Read(file_start_pos);

            FilePage* head = LoadPage(file_start_pos);
            std::cout << "name: " << file_name << '\n';
            if (head != nullptr) {
                files_[i] = new File(*this, head, file_name, file_size);
            }
            std::cout << "name: " << files_[i]->FileName() << '\n';
        }
		std::cout << "archive loaded\n";
        PrintFileList();
    }
} // namespace ham_file