#pragma once

#include "pico_page/store.h"
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace pico_page::app_detail {

/** Fork: titles declared inside the EPUB files of the library, so lists need no file names. Immutable once shared.
 *  Kept in two blocks (text and line starts), saved as one cache file and read once. */
class BookTitles {
public:
    struct Record {
        std::string path;
        long long size = 0, modified = 0;
        std::string title;  // Empty: the book has no usable title, show its file name.
    };

    static std::shared_ptr<const BookTitles> load(const FileStore& store);
    /** A copy with these records added or replaced. */
    std::shared_ptr<const BookTitles> with(std::vector<Record> records) const;
    bool save(const FileStore& store) const;

    std::size_t size() const { return lines_.size(); }
    bool contains(std::string_view path) const { return line(path) != nullptr; }
    std::string_view title(std::string_view path) const;
    bool current(std::string_view path, long long size, long long modified) const;

private:
    const char* line(std::string_view path) const;
    bool index();
    std::string text_;
    std::vector<std::uint32_t> lines_;
};

/** One background step: reads the titles of `paths` and saves the result. */
struct BookTitleWork {
    std::shared_ptr<const BookTitles> known;
    std::vector<std::string> paths;
    bool on_screen = false;                    // For books being shown: goes before their covers.
    std::shared_ptr<const BookTitles> titles;  // Null when nothing was read.
    std::size_t finished = 0;                  // Leading paths that were looked at.

    void run(const std::string& root, const std::function<bool()>& stop);
};

/** The title as shown in lists, or empty when the file name says more. */
std::string usable_book_title(std::string_view title, std::string_view file_name);

}
