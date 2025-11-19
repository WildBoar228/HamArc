#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cstdlib>
#include "ham_file.hpp"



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

    size_t FilePage::ReadFromPage(char* buf, size_t buf_size, size_t shift) {
        DEBUG_LOG("page(%d).ReadFromPage(buf=%x, buf_size=%d, shift=%d) %d\n",
                  start_pos_, buf, buf_size, shift, data_start_ + shift);
        if (shift >= archive_.PageDataLen()) { return 0; }
        size_t read_cnt = buf_size;
        if (shift + read_cnt > archive_.PageDataLen()) {
            read_cnt = archive_.PageDataLen() - shift;
        }
        archive_.GetIo().seekg(data_start_ + shift);
        archive_.GetIo().read(buf, read_cnt);
        if (archive_.GetIo().fail()) {
            std::cerr << "FAILED to read data\n";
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

    void FilePage::WriteMeta() {
        DEBUG_LOG("WriteMeta(seek %d, write" ")\n", start_pos_, prev_, next_);
        archive_.GetIo().seekp(start_pos_);

        archive_.GetIo().write(
            reinterpret_cast<const char*>(
                prev_ ? &prev_->start_pos_ : &kNoPage
            ), sizeof(kNoPage)
        );
        archive_.GetIo().write(
            reinterpret_cast<const char*>(
                &next_page_start_
            ), sizeof(next_page_start_)
        );
    }

    void FilePage::LoadMeta() {
        DEBUG_LOG("FilePage(%x)::LoadMeta(seek %d)\n", this, start_pos_);
        char num_buf[sizeof(size_t)];
        archive_.GetIo().clear();
        archive_.GetIo().seekg(start_pos_);
        if (archive_.GetIo().fail()) {
            std::cerr << "failed to read " << start_pos_ << "\n";
        }
        
        // TODO: don't store prev_pos in meta (unused)
        size_t prev_pos;
        archive_.GetIo().read(
            reinterpret_cast<char*>(&prev_pos), sizeof(size_t)
        );
        
        size_t next_pos;
        archive_.GetIo().read(
            reinterpret_cast<char*>(&next_pos), sizeof(size_t)
        );
        DEBUG_LOG("   Linked list:  %u->..->%u\n", prev_pos, next_pos);

        next_page_start_ = next_pos;
    }

    void FilePage::AddNextPage(FilePage* page) {
        if (page == nullptr) { page = archive_.AllocatePage(); }
        DEBUG_LOG("FilePage(%d)->AddNextPage(FilePage(%d))\n", start_pos_, page->start_pos_);
        next_ = page;
        page->prev_ = this;
        next_page_start_ = next_->start_pos_;
        // WriteMeta();
        // page->WriteMeta();
    }

    void FilePage::SavePageChain() {
        FilePage* page = this;
        while (page != nullptr) {
            page->WriteMeta();
            page = page->next_;
        }
    };

    File::File(Archive& archive) : archive_(archive) {
        DEBUG_LOG("File(Archive& archive)\n");
        head_page_ = archive.AllocatePage();
        // head_page_->WriteMeta();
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
        size_t buf_size = archive.PageDataLen();
        char* buf = (char*)malloc(buf_size * sizeof(char));
        
        while (!origin_file.eof()) {
            DEBUG_LOG("\nnew page\n");
            origin_file.read(buf, buf_size);
            size_t read_cnt = origin_file.gcount();
            if (origin_file.fail() && read_cnt == 0) {
                std::cerr << "Can't read from " << origin_path << "(" << read_cnt << ")" << "!\n";
            }
            file_size_ += read_cnt;
            Write(buf, read_cnt);
        }
        free(buf);
        origin_file.close();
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
            if (cur_page->NextPage() == nullptr) {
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
            if (cur_page->PrevPage() == nullptr) {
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
        DEBUG_LOG("File::SeekWrite(pos=%d, add_next=%d), write_pos_=%d\n",
                  pos, add_next, write_pos_);
        return SeekPos(write_pos_, write_page_, pos, add_next);
    }

    bool File::SeekRead(size_t pos, bool add_next) {
        DEBUG_LOG("File::SeekRead(pos=%d, add_next=%d), read_pos_=%d\n",
                  pos, add_next, read_pos_);
        return SeekPos(read_pos_, read_page_, pos, add_next);
    }

    void File::Write(const char *buf, size_t buf_size)
    {
        while (buf_size > 0) {
            DEBUG_LOG("File::Write(buf=%x, buf_size=%d)\n", buf, buf_size);
            if (write_page_ == nullptr) {
                write_page_ = head_page_;
            }

            size_t write_cnt = write_page_->WriteToPage(
                buf, buf_size,
                write_pos_ % archive_.PageDataLen()
            );
            SeekWrite(write_pos_ + write_cnt, true);

            if (write_cnt < buf_size) { buf = &buf[write_cnt]; }
            buf_size -= write_cnt;
        }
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
        while (buf_size > 0) {
            DEBUG_LOG("File::Read(buf=%x, buf_size=%d)\n", buf, buf_size);
            if (read_page_ == nullptr) {
                read_page_ = head_page_;
            }

            size_t read_cnt = read_page_->ReadFromPage(
                buf, buf_size,
                read_pos_ % archive_.PageDataLen()
            );
            SeekRead(read_pos_ + read_cnt);

            if (read_cnt < buf_size) { buf = &buf[read_cnt]; }
            buf_size -= read_cnt;
        }
    }

    void File::Read(size_t& num) {
        Read((char*)&num, sizeof(num));
    }

    void File::Read(void* buf, size_t len) {
        Read((char*)buf, len);
    }

    void File::Read(std::string &buf) {
        if (buf.empty()) return;
        Read(&buf[0], buf.size() * sizeof(buf[0]));
    }

    void File::Close() {
        DEBUG_LOG("File(%s)::Close()\n", file_name_.c_str());
        if (head_page_ != nullptr) { head_page_->SavePageChain(); }
    }

    Archive::Archive(size_t page_size, size_t page_cnt,
                     const fs::path& arch_path)
            : page_size_(page_size),
              page_cnt_(page_cnt),
              arch_path_(arch_path),
              arch_file_(arch_path, std::ios::out | std::ios::binary) {
        DEBUG_LOG("Archive(page_size=%d, page_cnt=%d, arch_path=%s)\n",
                  page_size, page_cnt, arch_path.c_str());
        if (arch_file_.fail()) {
            std::cerr << "ERROR: can't create archive " << arch_path_ << '\n';
            have_problems = true;
            return;
        }
        std::cout << "start\n";
        // SaveArchiveMeta();
        description_ = new File(*this);
    }

    Archive::Archive(const fs::path& arch_path)
            : arch_path_(arch_path),
              arch_file_(arch_path, std::ios::in | std::ios::out | std::ios::binary) {
        DEBUG_LOG("Archive(arch_path=%s)\n", arch_path.c_str());
        if (arch_file_.fail()) {
            std::cerr << "ERROR: can't open archive " << arch_path_ << '\n';
            have_problems = true;
            return;
        }
        std::cout << "start 2\n";
        std::cout << "archive size:  " << fs::file_size(arch_path_) << '\n';
        LoadDescription();
    }

    Archive::~Archive() {
        DEBUG_LOG("~Archive()\n");
        delete description_;
        for (size_t i = 0; i < files_.size(); ++i) {
            delete files_[i];
        }
    }

    FilePage* Archive::AllocatePage() {
        DEBUG_LOG("!!! AllocatePage()\n");
        ++page_cnt_;
        char* empty_page = (char*)calloc(page_size_, sizeof(char));
        arch_file_.seekp(0, std::ios_base::end);
        arch_file_.write(empty_page, page_size_);
        free(empty_page);
        FilePage* page = new FilePage(ArchiveSize() - page_size_, *this, nullptr, nullptr);
        return page;
    }

    FilePage* Archive::LoadPage(size_t start_pos) {
        DEBUG_LOG("LoadPage(start_pos = %d)\n", start_pos);
        if (start_pos + page_size_ > ArchiveSize()) {
            std::cerr << "ERROR: broken page starts at " << start_pos << '\n';
            have_problems = true;
            return nullptr;
        }
        FilePage* page = new FilePage(start_pos, *this);
        size_t next_page_pos = kNoPage;
        page->LoadMeta();
        return page;
    }

    void Archive::AddFile(const fs::path& file_path) {
        DEBUG_LOG("AddFile(file_path = %s)\n", file_path.c_str());

        std::string file_name = FileNameFromPath(file_path);
        if (FindFileByName(file_name) != kNoFile) {
            std::cerr << "WARNING: file with name " << file_name
                      << " already exists in archive " << arch_path_ << "\n";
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

    void Archive::ExtractFile(const std::string& file_name) {
        size_t file_idx = FindFileByName(file_name);
        if (file_idx == kNoFile) {
            std::cerr << "ERROR: no file in archive: " << file_name << '\n';
        } else {
            fs::path extract_path = arch_path_.parent_path() / file_name;
            std::fstream extract_to(extract_path, std::ios::out | std::ios::binary);
            if (extract_to.fail()) {
                std::cerr << "Failed to open file " << extract_path << '\n';
                return;
            }
            size_t buf_size = PageDataLen();
            char* buf = (char*)malloc(buf_size * sizeof(char));
            size_t remaining = files_[file_idx]->FileSize();
            while (remaining > 0 ) {
                DEBUG_LOG("\nnew page\n");
                files_[file_idx]->Read(buf, buf_size);
                if (remaining < buf_size) {
                    remaining = 0;
                } else {
                    remaining -= buf_size;
                }
                extract_to.write(buf, buf_size);
            }
            free(buf);
            extract_to.close();
        }
    }

    void Archive::SaveArchiveMeta() {
        DEBUG_LOG("SaveArchiveMeta(page_size=%d, page_cnt=%d)\n",
                   page_size_, page_cnt_);
        arch_file_.seekp(0);
        arch_file_.write(reinterpret_cast<const char*>(&page_size_), sizeof(size_t));
        arch_file_.write(reinterpret_cast<const char*>(&page_cnt_), sizeof(size_t));
    }

    void Archive::LoadArchiveMeta() {
        DEBUG_LOG("LoadArchiveMeta");
        arch_file_.seekg(0);
        arch_file_.read(reinterpret_cast<char*>(&page_size_), sizeof(size_t));
        arch_file_.read(reinterpret_cast<char*>(&page_cnt_), sizeof(size_t));
        DEBUG_LOG("(page_size=%d, page_cnt=%d)\n", page_size_, page_cnt_);
    }

    void Archive::CloseArchive() {
        DEBUG_LOG("CloseArchive();\n");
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
        DEBUG_LOG("SaveDescription()\n");
        SaveArchiveMeta();
        std::string file_list;
        description_->Write(files_.size());
        for (size_t i = 0; i < files_.size(); ++i) {
            DEBUG_LOG("\nSave file %d of %d\n", i + 1, files_.size());
            description_->Write(files_[i]->FileName().size());
            description_->Write(files_[i]->FileName());
            description_->Write(files_[i]->FileSize());
            description_->Write(files_[i]->HeadPos());
        }
    }

    void Archive::LoadDescription() {
        DEBUG_LOG("LoadDescription()\n");
        LoadArchiveMeta();
        DEBUG_LOG("Archive size = %d\n", ArchiveSize());
        if (arch_file_.fail()) {
            std::cerr << "ERROR: wrong archive format: " << arch_path_ << '\n';
            have_problems = true;
            return;
        }
        description_ = new File(*this, LoadPage(kArchiveMetaSize));
        size_t files_cnt;
        size_t file_path_length;
        std::string file_path;
        size_t file_size;
        size_t file_start_pos;
        char trash = '\n';

        description_->Read(files_cnt);
        DEBUG_LOG("files_cnt = %d\n", files_cnt);
        if (files_cnt > ArchiveSize()) {
            std::cerr << "ERROR: too big file count (probably wrong format)\n";
            have_problems = true;
            return;
        }
        files_.resize(files_cnt);
        for (size_t i = 0; i < files_.size(); ++i) {
            file_path.resize(kMaxPathLength);
            DEBUG_LOG("\nLoad file %d of %d\n", i + 1, files_.size());
            description_->Read(file_path_length);
            file_path.resize(file_path_length);
            description_->Read(file_path);
            description_->Read(file_size);
            description_->Read(file_start_pos);

            FilePage* head = LoadPage(file_start_pos);
            if (head != nullptr) {
                files_[i] = new File(*this, head, file_path, file_size);
            }
        }
    }
} // namespace ham_file