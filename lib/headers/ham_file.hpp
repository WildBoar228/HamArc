#pragma once

#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

// #define DEBUG
#ifdef DEBUG
    #define DEBUG_LOG printf
#else
    #define DEBUG_LOG
#endif

namespace fs = std::filesystem;

namespace ham_file {
    const size_t kPageMetaSize = sizeof(size_t) * 2;
    const size_t kDefaultPageSize = 4096;
    const size_t kNoFilePage = SIZE_MAX;
    const size_t kDefaultPos = SIZE_MAX;

    static_assert(kDefaultPageSize > kPageMetaSize,
                  "Page size is too small (no space for user data)");

    class FilePage;
    class File;
    class Archive;

    // bytes:
    // 0..7:        prev page index
    // 8..15:       next page index
    // 16..end:     data storage
    class FilePage {
    private:
        FilePage* next_ = nullptr;
        FilePage* prev_ = nullptr;
        size_t start_pos_ = 0;
        size_t data_start = 0;
        Archive& archive_;
    public:
        FilePage(size_t start_idx,
                 Archive& archive,
                 FilePage* prev = nullptr,
                 FilePage* next = nullptr)
            : start_pos_(start_idx),
              archive_(archive),
              data_start(start_pos_ + kPageMetaSize),
              prev_(prev),
              next_(next) {
            DEBUG_LOG("Create FilePage(%d)\n", start_idx);
        }
        FilePage(const FilePage&) = delete;
        FilePage& operator=(const FilePage&) = delete;
        ~FilePage() = default;

        size_t GetStartPos() { return start_pos_; }
        FilePage* GetNextPage() { return next_; }
        FilePage* GetPrevPage() { return prev_; }
        size_t ReadData(char* buf, size_t buf_size, size_t shift = 0);
        size_t WriteData(const char* buf, size_t buf_size, 
                         size_t shift = 0);
        void WriteMeta();
        
        void AddNextPage(FilePage* page = nullptr);
    };


    class File {
    private:
        std::string file_name_;
        FilePage* head_page_;
        Archive& archive_;

        FilePage* write_page_;
        FilePage* read_page_;
        size_t write_pos_ = 0;
        size_t read_pos_ = 0;
    public:
        File(Archive& archive);
        File(Archive& archive, FilePage* page);
        File(Archive& archive, const fs::path& origin_file);
        
        File(const File&) = delete;
        File& operator=(const File&) = delete;
        ~File();

        const std::string& GetFileName() { return file_name_; }
        size_t GetHeadPos() { return head_page_->GetStartPos(); }

        bool SeekWrite(size_t pos, bool add_next = false);
        void Write(const char* buf, size_t buf_size);
        void ReadData(const char* buf, size_t buf_size,
                      size_t pos = kDefaultPos);
    };


    //  PAGES:
    //  0th page:    
    //      * page size         (8 bytes)
    //      * page count        (8 bytes)
    //      * <filename>=<start page>
    //      ...
    //  nth page: <file pages> ...
    class Archive {
    private:
        size_t page_size_ = kDefaultPageSize;
        size_t page_cnt_ = 0;
        std::vector<File*> files_;
        File* header_;
        // FilePage* header_page_;
        fs::path arch_path_;
        std::fstream arch_file_;
    
    public:
        // create new archive
        Archive(size_t page_size,
                size_t page_cnt_,
                const fs::path& arch_path);
        
        // open existing archive
        Archive(const fs::path& arch_path);

        Archive(const Archive& other) = delete;
        Archive& operator=(const Archive& other) = delete;
        ~Archive();

        inline size_t GetPageSize() { return page_size_; }
        inline size_t GetPageDataLen() { return page_size_ - kPageMetaSize; }
        inline size_t GetArchiveSize() { return page_size_ * page_cnt_; }
        inline std::fstream& GetIo() { return arch_file_; }

        FilePage* AllocatePage();
        void AddFile(const fs::path&);
        void WriteHeaderToFile();
    };

} // namespace ham_file