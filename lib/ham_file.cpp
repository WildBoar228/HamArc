#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include "ham_file.hpp"

namespace fs = std::filesystem;

namespace ham_file {
    // size_t FilePage::ReadData(char* buf, size_t buf_size, size_t shift) {
    //     DEBUG_LOG("ReadData(buf=%x, buf_size=%d, shift=%d)\n", buf, buf_size, shift);
    //     size_t read_cnt = buf_size;
    //     if (shift + read_cnt > archive_.GetPageDataLen()) {
    //         if (shift < archive_.GetPageDataLen()) {
    //             read_cnt = archive_.GetPageDataLen() - shift;
    //         } else {
    //             read_cnt = 0;
    //         }
    //     }
    //     archive_.GetIo().seekp(data_start + shift);
    //     archive_.GetIo().get(buf, read_cnt);

    //     if (read_cnt < buf_size && next_ != nullptr) {
    //         read_cnt += next_->ReadData(
    //             &buf[read_cnt],
    //             buf_size - read_cnt,
    //             (read_cnt ? 0 : shift - archive_.GetPageDataLen())
    //         );
    //     }

    //     return read_cnt;
    // }

    size_t FilePage::WriteData(const char* buf, size_t buf_size,
                               size_t shift) {
        DEBUG_LOG("WriteData(buf=%x, buf_size=%d, shift=%d)\n", buf, buf_size, shift);
        if (shift >= archive_.GetPageDataLen()) {
            return 0;
        }
        size_t write_cnt = buf_size;
        if (shift + write_cnt > archive_.GetPageDataLen()) {
            write_cnt = archive_.GetPageDataLen() - shift;
        }
        archive_.GetIo().seekg(data_start + shift);
        archive_.GetIo().write(buf, write_cnt);

        return write_cnt;
    }

    void FilePage::WriteMeta() {
        DEBUG_LOG("WriteMeta(seek %d, write" ")\n", start_pos_, prev_, next_);
        archive_.GetIo().seekg(start_pos_);

        archive_.GetIo().write(
            (char*)(prev_ ? &prev_->start_pos_ : &kNoFilePage),
            sizeof(prev_)
        );
        archive_.GetIo().write(
            (char*)(next_ ? &next_->start_pos_ : &kNoFilePage),
            sizeof(next_)
        );
    }
        
    void FilePage::AddNextPage(FilePage* page) {
        if (page == nullptr) { page = archive_.AllocatePage(); }
        DEBUG_LOG("FilePage(%d)->AddNextPage(FilePage(%d))\n", start_pos_, page->start_pos_);
        next_ = page;
        page->prev_ = this;
        WriteMeta();
        page->WriteMeta();
    };
    

    File::File(Archive& archive) : archive_(archive) {
        DEBUG_LOG("File(Archive& archive)\n");
        head_page_ = archive.AllocatePage();
        head_page_->WriteMeta();
    }

    File::File(Archive& archive, FilePage* page) : archive_(archive) {
        DEBUG_LOG("File(Archive&, FilePage*)\n");
        head_page_ = page;
    }

    File::File(Archive& archive,
               const fs::path& origin_path): File(archive) {
        DEBUG_LOG("File(origin_path=%s)\n", origin_path);
        std::fstream origin_file(
            origin_path,
            std::fstream::in | std::fstream::binary
        );
        if (origin_file.fail()) {
            std::cerr << "Failed to open file " << origin_path << '\n';
            return;
        }
        file_name_ = origin_path.u8string();
        size_t buf_size = archive.GetPageDataLen();
        char* buf = (char*)malloc(buf_size * sizeof(char));

        while (!origin_file.eof()) {
            DEBUG_LOG("\nnew buffer\n");
            origin_file.read(buf, buf_size);
            size_t read_cnt = origin_file.gcount();
            Write(buf, read_cnt);
        }
        free(buf);
    }

    File::~File() {
        DEBUG_LOG("~File()\n");
        if (head_page_ != nullptr) {
            FilePage* cur = head_page_;
            FilePage* nxt = head_page_->GetNextPage();
            while (nxt != nullptr) {
                delete cur;
                cur = nxt;
                nxt = cur->GetNextPage();
            }
        }
    }

    bool File::SeekWrite(size_t pos, bool add_next) {
        DEBUG_LOG("File::SeekWrite(pos=%d, add_next=%d), write_pos_=%d\n",
                  pos, add_next, write_pos_);
        size_t cur_page_num = write_pos_ / archive_.GetPageDataLen();
        size_t target_page_num = pos / archive_.GetPageDataLen();
        while (cur_page_num < target_page_num) {
            if (write_page_->GetNextPage() == nullptr) {
                if (add_next) {
                    write_page_->AddNextPage();
                } else {
                    write_page_ = head_page_;
                    write_pos_ = 0;
                    return false;
                }
            }
            write_page_ = write_page_->GetNextPage();
            ++cur_page_num;
        }
        while (cur_page_num > target_page_num) {
            if (write_page_->GetPrevPage() == nullptr) {
                write_page_ = head_page_;
                write_pos_ = 0;
                return false;
            }
            write_page_ = write_page_->GetPrevPage();
            --cur_page_num;
        }
        write_pos_ = pos;
        return true;
    }

    void File::Write(const char *buf, size_t buf_size)
    {
        while (buf_size > 0) {
            DEBUG_LOG("File::Write(buf=%x, buf_size=%d)\n", buf, buf_size);
            if (write_page_ == nullptr) {
                write_page_ = head_page_;
            }

            size_t write_cnt = write_page_->WriteData(
                buf, buf_size,
                write_pos_ % archive_.GetPageDataLen()
            );
            SeekWrite(write_pos_ + write_cnt, true);

            buf = &buf[write_cnt];
            buf_size -= write_cnt;
        }
    }

    Archive::Archive(size_t page_size, size_t page_cnt,
                     const fs::path& arch_path)
            : page_size_(page_size),
              page_cnt_(page_cnt),
              arch_path_(arch_path),
              arch_file_(arch_path, std::fstream::out | std::fstream::binary) {
        if (arch_file_.fail()) {
            std::cerr << "ERROR: can't create archive " << arch_path_ << '\n';
            return;
        }
        DEBUG_LOG("Archive(page_size=%d, page_cnt=%d, arch_path=%s)\n",
                  page_size, page_cnt, arch_path.c_str());
        header_ = new File(*this);
        // header_page_ = AllocatePage();
        // header_page_->WriteMeta();
        // header_page_->WriteData((const char*)&page_size_, sizeof(page_size_), 0);
        // header_page_->WriteData((const char*)&page_cnt_,  sizeof(page_cnt_),  8);
    }

    Archive::~Archive() {
        DEBUG_LOG("~Archive()\n");
        WriteHeaderToFile();
        // delete header_page_;
        delete header_;
        for (size_t i = 0; i < files_.size(); ++i) {
            delete files_[i];
        }
    }

    FilePage *Archive::AllocatePage() {
        FilePage* page = new FilePage(GetArchiveSize(), *this, nullptr, nullptr);
        // fs::resize_file(arch_path_, GetArchiveSize() + page_size_);
        ++page_cnt_;
        return page;
    }

    void Archive::AddFile(const fs::path& file_path) {
        DEBUG_LOG("AddFile(const fs::path& file_path)\n");
        files_.push_back(new File(*this, file_path));
    }

    void Archive::WriteHeaderToFile() {
        DEBUG_LOG("WriteHeaderToFile()\n");
        header_->Write((const char*)&page_size_, sizeof(page_size_));
        header_->Write((const char*)&page_cnt_, sizeof(page_cnt_));
        std::string file_list;
        for (size_t i = 0; i < files_.size(); ++i) {
            file_list += files_[i]->GetFileName() + "=" +
                         std::to_string(files_[i]->GetHeadPos()) + "\n";
        }
        #ifdef DEBUG
            std::cout << "(" << files_.size() << ") File list: " << file_list << '\n';
        #endif
        header_->Write(file_list.c_str(), file_list.size());
        // header_page_->WriteData(file_list.c_str(), file_list.size());
    }
} // namespace ham_file