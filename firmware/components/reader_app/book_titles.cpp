#include "book_titles.h"
#include "content_job.h"

#include <algorithm>
#include <charconv>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#endif

namespace pico_page::app_detail {
namespace {

constexpr std::string_view kMagic = "PPTITLES1\n";
constexpr const char* kFile = "book-titles.v1";
constexpr std::size_t kMaxBytes = 512 * 1024, kMaxBooks = 2048, kMaxTitleBytes = 400;

bool ascii(std::string_view value) {
    return std::all_of(value.begin(), value.end(), [](unsigned char byte) { return byte < 0x80; });
}

/** Fields of one "path \t size \t modified \t title" line. */
bool fields(std::string_view line, std::string_view (&out)[4]) {
    for (int i = 0; i < 3; ++i) {
        const auto tab = line.find('\t');
        if (tab == std::string_view::npos) return false;
        out[i] = line.substr(0, tab);
        line.remove_prefix(tab + 1);
    }
    out[3] = line;
    return !out[0].empty();
}

std::string encode_utf8(char32_t scalar) {
    if (scalar < 0x80) return {static_cast<char>(scalar)};
    std::string bytes;
    const int more = scalar < 0x800 ? 1 : scalar < 0x10000 ? 2 : 3;
    bytes += static_cast<char>((0xFF00 >> (more + 1) & 0xFF) | (scalar >> 6 * more));
    for (int i = more - 1; i >= 0; --i) bytes += static_cast<char>(0x80 | (scalar >> 6 * i & 0x3F));
    return bytes;
}

std::string_view line_at(const std::string& text, std::size_t start) {
    return std::string_view(text).substr(start, text.find('\n', start) - start);
}

}

std::string usable_book_title(std::string_view title, std::string_view file_name) {
    const auto text = graphics::compose_vietnamese(graphics::decode_utf8(title));
    std::string clean;
    for (const auto scalar : text) {
        if (scalar <= U' ' || scalar == 0x7F || scalar == 0xA0) {
            if (!clean.empty() && clean.back() != ' ') clean += ' ';
            continue;
        }
        if (scalar == 0xFFFD) return {};
        const auto bytes = encode_utf8(scalar);
        if (clean.size() + bytes.size() > kMaxTitleBytes) break;
        clean += bytes;
    }
    while (!clean.empty() && clean.back() == ' ') clean.pop_back();
    if (clean == file_name || clean == "Unknown" || clean == "Untitled") return {};
    // A title typed without accents says less than a file name that has them.
    if (ascii(clean) && !ascii(file_name)) return {};
    return clean;
}

bool BookTitles::index() {
    lines_.clear();
    if (text_.compare(0, kMagic.size(), kMagic) != 0 || text_.back() != '\n') return false;
    std::string_view previous, field[4];
    for (std::size_t start = kMagic.size(); start < text_.size(); start = text_.find('\n', start) + 1) {
        if (lines_.size() >= kMaxBooks || !fields(line_at(text_, start), field) || !(previous < field[0])) return false;
        previous = field[0];
        lines_.push_back(static_cast<std::uint32_t>(start));
    }
    return true;
}

std::shared_ptr<const BookTitles> BookTitles::load(const FileStore& store) {
    auto titles = std::make_shared<BookTitles>();
    if (store.load_cache(kFile, kMaxBytes, titles->text_) != StoreStatus::Ok || !titles->index()) {
        titles->text_ = kMagic;
        titles->lines_.clear();
    }
    return titles;
}

bool BookTitles::save(const FileStore& store) const { return store.save_cache(kFile, text_) == StoreStatus::Ok; }

std::shared_ptr<const BookTitles> BookTitles::with(std::vector<Record> records) const {
    std::sort(records.begin(), records.end(), [](const auto& a, const auto& b) { return a.path < b.path; });
    auto merged = std::make_shared<BookTitles>();
    auto& text = merged->text_;
    text.reserve(text_.size() + records.size() * 160);
    text = kMagic;
    // Books that are gone stay listed until the file is full; it then starts again.
    const bool full = lines_.size() + records.size() > kMaxBooks || text_.size() + records.size() * 1024 > kMaxBytes;
    std::size_t old = full ? lines_.size() : 0;
    const auto keep_before = [&](const std::string* path) {
        std::string_view field[4];
        for (; old < lines_.size(); ++old) {
            const auto line = line_at(text_, lines_[old]);
            fields(line, field);
            if (path && field[0] >= *path) {
                if (field[0] == *path) ++old;
                return;
            }
            text.append(line).push_back('\n');
        }
    };
    const std::string* last = nullptr;
    for (const auto& record : records) {
        if (record.path.empty() || record.path.find_first_of("\t\n") != std::string::npos || (last && *last == record.path)) continue;
        last = &record.path;
        keep_before(&record.path);
        text.append(record.path).append("\t").append(std::to_string(record.size)).append("\t")
            .append(std::to_string(record.modified)).append("\t").append(record.title).append("\n");
    }
    keep_before(nullptr);
    if (!merged->index()) {
        text = kMagic;
        merged->lines_.clear();
    }
    return merged;
}

const char* BookTitles::line(std::string_view path) const {
    const auto at = std::lower_bound(lines_.begin(), lines_.end(), path, [&](std::uint32_t start, std::string_view wanted) {
        return std::string_view(text_).substr(start, text_.find('\t', start) - start) < wanted;
    });
    if (at == lines_.end() || text_.compare(*at, path.size(), path) != 0 || text_[*at + path.size()] != '\t') return nullptr;
    return text_.data() + *at;
}

std::string_view BookTitles::title(std::string_view path) const {
    const auto* found = line(path);
    std::string_view field[4];
    return found && fields(line_at(text_, found - text_.data()), field) ? field[3] : std::string_view();
}

bool BookTitles::current(std::string_view path, long long size, long long modified) const {
    const auto* found = line(path);
    std::string_view field[4];
    if (!found || !fields(line_at(text_, found - text_.data()), field)) return false;
    return field[1] == std::to_string(size) && field[2] == std::to_string(modified);
}

void BookTitleWork::run(const std::string& root, const std::function<bool()>& stop) {
    std::vector<BookTitles::Record> records;
    for (const auto& path : paths) {
        if (stop && stop()) break;
#ifdef ESP_PLATFORM
        if (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < 1024U * 1024) break;
#endif
        struct stat info{};
        if (safe_existing(root, path, &info) && S_ISREG(info.st_mode)) {
            std::string title, error;
            ContentFailureKind failure = ContentFailureKind::None;
            const bool read = EpubDocument::read_title(root + "/" + path, title, error, stop, &failure);
            if (failure == ContentFailureKind::Cancelled) break;
            // A card or memory failure is tried again next time; a damaged book keeps its file name.
            if (read || !content_failure_is_retryable(failure)) {
                const auto name = path.substr(path.rfind('/') + 1);
                records.push_back({path, info.st_size, info.st_mtime, read ? usable_book_title(title, name) : std::string()});
            }
        }
        ++finished;
    }
    if (records.empty()) return;
    titles = known->with(std::move(records));
    titles->save(FileStore(root));
}

}
