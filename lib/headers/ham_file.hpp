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
    const size_t kArchiveMetaSize = sizeof(size_t) * 3 * 2;
    const char kArchiveDescrDelimiter = '\n';
    const size_t kPageMetaSize = sizeof(size_t) * 2 * 2;
    const size_t kDefaultPageSize = 4 * 1024;
    const size_t kNoPage = SIZE_MAX;
    const size_t kNoFile = SIZE_MAX;
    const size_t kIoBufferSize = kDefaultPageSize - kPageMetaSize;
    const size_t kEncodingParamForMeta = 7;

    static_assert(kDefaultPageSize > kPageMetaSize,
                  "Page size is too small (no space for user data)");

    class FilePage;
    class File;
    class Archive;

    std::string FileNameFromPath(const fs::path& file_path);

    // bytes:
    // 0..7:        prev page index
    // 8..15:       next page index
    // 16..end:     data storage
    class FilePage {
    private:
        FilePage* next_ = nullptr;
        FilePage* prev_ = nullptr;
        size_t start_pos_ = 0;
        size_t data_start_ = 0;
        size_t prev_page_start_ = kNoPage;
        size_t next_page_start_ = kNoPage;
        Archive& archive_;
    public:
        FilePage(size_t start_idx,
                 Archive& archive,
                 FilePage* prev = nullptr,
                 FilePage* next = nullptr)
            : start_pos_(start_idx),
              archive_(archive),
              data_start_(start_pos_ + kPageMetaSize),
              prev_(prev),
              next_(next) {
            DEBUG_LOG("Create FilePage(start=%x, addr=%x, %x -> .. -> %x)\n",
                      start_idx, this, prev, next);
            if (prev_ != nullptr) {
                AddPrevPage(prev_);
            }
            if (next_ != nullptr) {
                AddNextPage(next_);
            }
        }
        FilePage(const FilePage&) = delete;
        FilePage& operator=(const FilePage&) = delete;
        ~FilePage();

        size_t StartPos() { return start_pos_; }
        FilePage* NextPage();
        FilePage* PrevPage();
        bool IsFirstPage() { return prev_page_start_ == kNoPage; }
        bool IsLastPage() { return next_page_start_ == kNoPage; }

        size_t ReadFromPage(char* buf, size_t buf_size, size_t shift = 0);
        size_t WriteToPage(const char* buf, size_t buf_size, 
                           size_t shift = 0);
        void MoveDataToAnother(FilePage* other);
        
        void WriteMeta();
        void LoadMeta();
        
        void AddNextPage(FilePage* page = nullptr);
        void AddPrevPage(FilePage* page = nullptr);
        void Isolate() { next_ = nullptr; prev_ = nullptr; };

        void SavePageChain();
    };


    class File {
    private:
        FilePage* head_page_;
        std::string file_name_;
        size_t file_size_ = 0;
        Archive& archive_;

        FilePage* write_page_ = nullptr;
        FilePage* read_page_ = nullptr;
        size_t write_pos_ = 0;
        size_t read_pos_ = 0;
    public:
        File(Archive& archive);
        File(Archive& archive, FilePage* page);
        File(Archive& archive, FilePage* page,
             std::string& name, size_t file_size = 0);
        File(Archive& archive, const fs::path& origin_file);
        
        File(const File&) = delete;
        File& operator=(const File&) = delete;
        ~File();

        const std::string& FileName() { return file_name_; }
        size_t FileSize() { return file_size_; }
        size_t HeadPos() { return head_page_ ? head_page_->StartPos() : kNoPage; }
        FilePage* Head() { return head_page_; }
        void ReplaceHead(FilePage* new_head) { head_page_ = new_head; }

        bool SeekPos(size_t& cur_pos, FilePage*& cur_page,
                     size_t pos, bool add_next = false);
        bool SeekWrite(size_t pos, bool add_next = false);
        bool SeekRead(size_t pos, bool add_next = false);
        
        void Write(const char* buf, size_t buf_size);
        void Write(size_t num);
        void Write(void* buf, size_t len);
        void Write(const std::string& buf);

        void Read(char* buf, size_t buf_size);
        void Read(size_t& num);
        void Read(void* buf, size_t len);
        void Read(std::string& buf);

        void Reopen();
        void Close();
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
        File* description_ = nullptr;
        fs::path arch_path_;
        std::fstream arch_file_;
        size_t enc_block_size_ = 8;

        void ExtractFile(size_t file_idx, fs::path file_path);
        void ExtractFile(size_t file_idx);
    
    public:
        // create new archive
        Archive(size_t page_size,
                size_t encoding_block_bits,
                const fs::path& arch_path);
        
        // open existing archive
        Archive(const fs::path& arch_path);

        Archive(const Archive& other) = delete;
        Archive& operator=(const Archive& other) = delete;
        ~Archive();
        
        bool have_problems = false;

        inline size_t PageSize() { return page_size_; }
        inline size_t PageDataLen() { return page_size_ - kPageMetaSize; }
        inline size_t ArchiveSize() {
            return kArchiveMetaSize + page_size_ * page_cnt_;
        }
        inline std::fstream& GetIo() { return arch_file_; }
        inline size_t EncodingBlock() { return enc_block_size_; }

        FilePage* AllocatePage();
        FilePage* LoadPage(size_t start_pos);

        void AddFile(const fs::path&);
        size_t FindFileByName(const std::string& name);
        void DeleteFiles(const std::vector<std::string> &);
        void ExtractFiles(const std::vector<std::string>&);
        void PrintFileList();
        Archive* MergeWith(Archive& other, size_t page_size,
                           size_t enc_block_size,
                           const fs::path& arch_path);

        void SaveArchiveMeta();
        void LoadArchiveMeta();

        void SaveDescription();
        void LoadDescription();

        void CloseArchive();
    };

} // namespace ham_file