#include "content_job.h"
#include "content_cache.h"
#include "pico_page/sync.h"
#include "pico_page/stage_timer.h"
#include <sys/stat.h>
#include <chrono>
#include "pico_page/store.h"
#include <cstring>
#include <cmath>
#include <algorithm>
#include <array>
#include <utility>
#include <map>
#include <mutex>
#include <set>
#include <unordered_map>
#ifdef ESP_PLATFORM
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#else
#include <system_error>
#endif

namespace pico_page {
namespace {
#ifdef ESP_PLATFORM
constexpr unsigned content_stack_bytes = 32768;
QueueHandle_t content_requests = nullptr;
void log_worker_memory(const char* phase, ContentJob::Kind kind) {
    constexpr auto internal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    ESP_LOGW("content_worker", "phase=%s kind=%d stack_bytes=%u internal_free=%u internal_largest=%u internal_min=%u psram_free=%u psram_largest=%u psram_min=%u",
             phase, static_cast<int>(kind), content_stack_bytes,
             static_cast<unsigned>(heap_caps_get_free_size(internal)),
             static_cast<unsigned>(heap_caps_get_largest_free_block(internal)),
             static_cast<unsigned>(heap_caps_get_minimum_free_size(internal)),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)),
             static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM)),
             static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM)));
}
#else
thread_local ContentJob::Kind failed_kind = ContentJob::Kind::MapDownload;
thread_local unsigned failed_starts = 0;
thread_local ContentJob::StartFailure injected_failure = ContentJob::StartFailure::TaskCreate;
thread_local ContentJob::Kind delayed_kind = ContentJob::Kind::LockScreen;
thread_local std::chrono::milliseconds injected_delay{};
#endif
}
#ifndef ESP_PLATFORM
void ContentJob::fail_starts_for_test(Kind kind, unsigned count, StartFailure failure) {
    failed_kind = kind; failed_starts = count; injected_failure = failure;
}
void ContentJob::delay_starts_for_test(Kind kind, std::chrono::milliseconds delay) {
    delayed_kind = kind; injected_delay = delay;
}
#endif
namespace {
std::size_t visible_offset(const Chapter& source, std::size_t start, bool author) {
    auto run = std::lower_bound(source.runs.begin(), source.runs.end(), start,
        [](const TextRun& item, std::size_t offset) { return item.end <= offset; });
    for (; run != source.runs.end(); ++run) {
        const auto& style = source.style(run->style);
        if (!author || (!style.hidden && style.display != document::css::Display::None))
            return std::max<std::size_t>(start, run->begin);
    }
    return source.text.size();
}

// ---- Fork (B3): footnotes at the page bottom ----
// Note references are short links (*, [*], (1), 12) whose target paragraph holds the note, or linked words whose
// target is named and back-linked like a note. Notes in the same chapter leave the text flow; notes in another
// file (notes.xhtml) are read once per book.
constexpr std::size_t kNoteStoreBytes = 384 * 1024;
constexpr std::size_t kNoteTextLimit = 16000;
struct NoteStore {
    std::mutex mutex;
    std::string book;
    std::map<std::string, std::string> texts;  // resource#fragment -> UTF-8 note text
    std::set<std::string> indexed;
    std::size_t bytes = 0;
};
NoteStore& note_store() { static NoteStore store; return store; }

void append_utf8(std::string& out, char32_t c) {
    if (c < 0x80) out += static_cast<char>(c);
    else if (c < 0x800) { out += static_cast<char>(0xc0 | (c >> 6)); out += static_cast<char>(0x80 | (c & 0x3f)); }
    else if (c < 0x10000) {
        out += static_cast<char>(0xe0 | (c >> 12)); out += static_cast<char>(0x80 | ((c >> 6) & 0x3f));
        out += static_cast<char>(0x80 | (c & 0x3f));
    } else {
        out += static_cast<char>(0xf0 | (c >> 18)); out += static_cast<char>(0x80 | ((c >> 12) & 0x3f));
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3f)); out += static_cast<char>(0x80 | (c & 0x3f));
    }
}
bool blank(char32_t c) { return c == U' ' || c == U'\n' || c == U'\r' || c == U'\t' || c == 0xa0 || c == 0x3000 || c == 0x200b; }
bool marker_scalar(char32_t c) {
    return (c >= U'0' && c <= U'9') || c == U'*' || c == U'[' || c == U']' || c == U'(' || c == U')' ||
        c == 0x2020 || c == 0x2021 || c == 0xa7 || c == U'#' || c == 0xb9 || c == 0xb2 || c == 0xb3 ||
        (c >= 0x2070 && c <= 0x2079) || c == U'.' || blank(c);
}
/** Symbols that books link as a note sign: "⦾", "※", "①", an emoji or an icon of the book's own font. No letters, no quotes. */
bool sign_scalar(char32_t c) {
    if (c < 0x80) return c == U'^' || c == U'+' || c == U'~' || c == U'?' || c == U'!' || c == U'@' || c == U'&' || c == U'%' || c == U'|';
    if (c < 0x100) return (c > 0xA0 && c < 0xC0 && c != 0xAA && c != 0xAB && c != 0xB5 && c != 0xBA && c != 0xBB) || c == 0xD7 || c == 0xF7;
    return c == 0x2016 || (c >= 0x2020 && c <= 0x2023) || (c >= 0x203B && c <= 0x205E) || c == 0x200D || (c >= 0x2100 && c <= 0x2BFF) ||
           (c >= 0x2E00 && c <= 0x2E7F) || (c >= 0x3200 && c <= 0x33FF) || (c >= 0xE000 && c <= 0xF8FF) || c == 0xFE0E || c == 0xFE0F ||
           c == 0xFFFD || (c >= 0x1F000 && c <= 0x1FBFF) || c >= 0xF0000;
}
bool symbol_marker(const std::u32string& marker) { return !std::all_of(marker.begin(), marker.end(), marker_scalar); }
/** An id that names a note: "fn6", "_ftn3", "note12", "n15"; not the way back to the text ("fnref6"). */
bool note_id(std::string_view id) {
    while (!id.empty() && id.front() == '_') id.remove_prefix(1);
    if (id.find("ref") != std::string_view::npos) return false;
    for (const std::string_view head : {"fn", "ftn", "note", "footnote", "endnote", "en", "n"}) {
        if (id.substr(0, head.size()) != head) continue;
        const auto rest = id.substr(head.size());
        if (std::any_of(rest.begin(), rest.end(), [](char c) { return c >= '0' && c <= '9'; }) && (head.size() > 2 || head == "fn" || (rest[0] >= '0' && rest[0] <= '9'))) return true;
    }
    return false;
}
std::u32string note_marker(const Chapter& source, const DocumentLink& link) {
    if (link.external || link.fragment.empty() || link.end <= link.begin || link.end > source.text.size() ||
        link.end - link.begin > 8) return {};
    std::u32string marker;
    for (auto i = link.begin; i < link.end; ++i) {
        const auto c = source.text[i];
        if (!marker_scalar(c) && !sign_scalar(c)) return {};
        if (!blank(c) && c != U'.') marker += c;
    }
    return marker;
}
/** The linked words of the text itself ("maser") when the target is named as a note ("fn:Maser1", "note12", "_ftn3"). */
std::u32string note_words(const Chapter& source, const DocumentLink& link) {
    constexpr std::uint32_t longest = 48;
    if (link.external || link.end <= link.begin || link.end > source.text.size() || link.end - link.begin > longest) return {};
    std::string_view id = link.fragment;
    while (!id.empty() && id.front() == '_') id.remove_prefix(1);
    const bool named = id.substr(0, 2) == "fn" || id.substr(0, 3) == "ftn" || id.substr(0, 4) == "note" ||
        id.substr(0, 8) == "footnote" || id.substr(0, 7) == "endnote";
    if (!named || id.substr(0, 5) == "fnref" || id.substr(0, 6) == "ftnref" || id.substr(0, 7) == "noteref") return {};
    std::u32string words;
    for (auto i = link.begin; i < link.end; ++i) {
        const auto c = source.text[i];
        if (!blank(c)) words += c;
        else if (!words.empty() && words.back() != U' ') words += U' ';
    }
    while (!words.empty() && words.back() == U' ') words.pop_back();
    return words;
}
/** A back-link that closes a note: an arrow or another sign, or any short link to a "...ref..." target. */
bool closing_back_link(const Chapter& source, const DocumentLink& link) {
    if (link.external || link.fragment.empty() || link.end <= link.begin || link.end > source.text.size() || link.end - link.begin > 16) return false;
    if (link.fragment.find("ref") != std::string::npos) return true;
    return std::none_of(source.text.begin() + link.begin, source.text.begin() + link.end, [](char32_t c) {
        return (c >= U'0' && c <= U'9') || (c >= U'A' && c <= U'Z') || (c >= U'a' && c <= U'z') || (((c >= 0xc0 && c < 0x2000) || c >= 0x3040) && !sign_scalar(c)); });
}
/** The way back that opens or ends a note in a list of notes; `sign`: it is drawn as a symbol, which book fonts often lack. */
bool way_back(const Chapter& source, const DocumentLink& link, bool& sign) {
    sign = false;
    if (link.external || link.fragment.empty() || link.end <= link.begin || link.end > source.text.size() || link.end - link.begin > 8) return false;
    const auto from = source.text.begin() + link.begin, to = source.text.begin() + link.end;
    sign = std::all_of(from, to, [](char32_t c) { return sign_scalar(c) || blank(c); });
    if (closing_back_link(source, link) && std::all_of(from, to, [](char32_t c) {
            return c == 0x21a9 || c == 0x21a5 || c == 0x21b5 || c == 0x2934 || c == 0xfe0e || c == 0xfe0f || blank(c); })) return true;
    if (note_id(link.fragment)) return false;
    const auto block = std::lower_bound(source.blocks.begin(), source.blocks.end(), link.begin,
        [](const TextBlock& item, std::uint32_t at) { return item.end <= at; });
    if (block == source.blocks.end() || block->begin > link.begin || (link.begin > block->begin + 1 && link.end + 1 < block->end)) return false;
    const auto fragment = std::lower_bound(source.fragments.begin(), source.fragments.end(), block->begin,
        [](const auto& item, std::uint32_t at) { return item.offset < at; });
    return fragment != source.fragments.end() && fragment->offset <= block->begin + 2 && note_id(fragment->id);
}
bool closes_note(const Chapter& source, const DocumentLink& link, std::uint32_t note) {
    if (!closing_back_link(source, link)) return false;
    if (link.resource != source.resource || link.fragment.find("ref") != std::string::npos) return true;
    return std::any_of(source.fragments.begin(), source.fragments.end(),
        [&](const auto& fragment) { return fragment.offset < note && fragment.id == link.fragment; });
}
/** The last paragraph of a note that starts in `first`: up to the paragraph its back-link closes, or up to the next
 *  numbered note. `first` itself when nothing shows that the note goes on. */
std::vector<TextBlock>::const_iterator note_end(const Chapter& source, std::vector<TextBlock>::const_iterator first,
                                                bool numbered, std::uint32_t& text_end) {
    constexpr int longest = 60;
    auto block = first;
    for (int i = 0; i < longest && ++block != source.blocks.end(); ++i) {
        if (block->kind != BlockKind::Paragraph && block->kind != BlockKind::ListItem) break;
        const auto end = std::min<std::uint32_t>(block->end, static_cast<std::uint32_t>(source.text.size()));
        const auto link = std::lower_bound(source.links.begin(), source.links.end(), block->begin,
            [](const DocumentLink& item, std::uint32_t at) { return item.begin < at; });
        const auto fragment = std::lower_bound(source.fragments.begin(), source.fragments.end(), block->begin,
            [](const auto& item, std::uint32_t at) { return item.offset < at; });
        const bool named = fragment != source.fragments.end() && fragment->offset <= block->begin + 2;
        const bool next_note = link != source.links.end() && link->begin <= block->begin + 1 && link->end <= end && closes_note(source, *link, first->begin);
        if (named || next_note) {
            if (!numbered || !next_note) break;
            const auto last = std::prev(block);
            text_end = last->end;
            return last;
        }
        if (numbered) continue;
        auto last_scalar = end;
        while (last_scalar > block->begin && blank(source.text[last_scalar - 1])) --last_scalar;
        const auto after = std::lower_bound(link, source.links.end(), last_scalar,
            [](const DocumentLink& item, std::uint32_t at) { return item.begin < at; });
        if (after == source.links.begin()) continue;
        const auto& closing = *std::prev(after);
        if (closing.begin > block->begin && closing.end >= last_scalar && closes_note(source, closing, first->begin)) {
            text_end = closing.begin;
            return block;
        }
    }
    return first;
}
/** Text of the note that a fragment starts, without the back-link before or after it. Empty when it is no note. */
std::u32string note_body(const Chapter& source, std::uint32_t offset, std::uint32_t& block_begin,
                         std::uint32_t& block_end, bool& back_link) {
    back_link = false;
    const auto block = std::lower_bound(source.blocks.begin(), source.blocks.end(), offset,
        [](const TextBlock& item, std::uint32_t at) { return item.end <= at; });
    if (block == source.blocks.end() || block->begin > offset || offset - block->begin > 2 ||
        (block->kind != BlockKind::Paragraph && block->kind != BlockKind::ListItem)) return {};
    block_begin = block->begin;
    block_end = std::min<std::uint32_t>(block->end, static_cast<std::uint32_t>(source.text.size()));
    std::uint32_t begin = block_begin;
    while (begin < block_end && blank(source.text[begin])) ++begin;
    const auto link = std::lower_bound(source.links.begin(), source.links.end(), begin,
        [](const DocumentLink& item, std::uint32_t at) { return item.begin < at; });
    if (link != source.links.end() && link->begin == begin && link->end <= block_end && link->end - link->begin <= 8) {
        back_link = true;
        begin = link->end;
    }
    auto text_end = block_end;
    while (text_end > begin && blank(source.text[text_end - 1])) --text_end;
    const auto after = std::lower_bound(link, source.links.end(), text_end,
        [](const DocumentLink& item, std::uint32_t at) { return item.begin < at; });
    bool closed = false;
    if (after != source.links.begin()) {
        const auto& last = *std::prev(after);
        if (last.begin > begin && last.end >= text_end && closing_back_link(source, last)) { back_link = closed = true; text_end = last.begin; }
    }
    auto last = block;
    if (!closed) {
        auto whole_end = text_end;
        last = note_end(source, block, back_link, whole_end);
        if (last != block) {
            back_link = true;
            text_end = std::min<std::uint32_t>(whole_end, static_cast<std::uint32_t>(source.text.size()));
            block_end = std::min<std::uint32_t>(last->end, static_cast<std::uint32_t>(source.text.size()));
        }
    }
    std::u32string text;
    const auto trim = [&] { while (!text.empty() && blank(text.back())) text.pop_back(); };
    for (auto paragraph = block; ; ++paragraph) {
        const auto stop_at = std::min(text_end, paragraph->end);
        if (!text.empty()) { trim(); text += U'\n'; }
        for (auto i = std::max(begin, paragraph->begin); i < stop_at && text.size() < kNoteTextLimit; ++i) {
            const auto c = source.text[i];
            if (c == 0xfffc) continue;
            if (blank(c)) { if (!text.empty() && !blank(text.back())) text += U' '; }
            else text += c;
        }
        if (paragraph == last) break;
    }
    trim();
    return text;
}
std::u32string compose_note(const std::u32string& marker, std::u32string body) {
    const auto digit = [&](std::size_t at) { return at < body.size() && body[at] >= U'0' && body[at] <= U'9'; };
    if (body.compare(0, marker.size(), marker) == 0 && !(digit(marker.size()) && digit(marker.size() - 1))) body.erase(0, marker.size());
    std::size_t lead = 0;
    while (lead < body.size() && (body[lead] == U' ' || body[lead] == U'.')) ++lead;
    body.erase(0, lead);
    if (body.empty()) return {};
    return marker + U' ' + body;
}
/** The words that a sign or a number stands for, looked for after the sign before it (`previous_end`). */
app_detail::NoteTerm sign_term(const Chapter& source, const DocumentLink& link, const std::u32string& marker, const std::u32string& note,
                               std::uint32_t previous_end) {
    if (note.size() <= marker.size() + 1) return {};
    const auto block = std::lower_bound(source.blocks.begin(), source.blocks.end(), link.begin,
        [](const TextBlock& item, std::uint32_t at) { return item.end <= at; });
    if (block == source.blocks.end() || block->begin > link.begin ||
        (block->kind != BlockKind::Paragraph && block->kind != BlockKind::ListItem)) return {};
    return app_detail::note_term(source.text, std::max(block->begin, previous_end), link.begin, std::u32string_view(note).substr(marker.size() + 1));
}
/** What the page leaves out for a sign: also the blank before it when a blank or a closing mark follows. */
std::pair<std::uint32_t, std::uint32_t> hidden_sign(const Chapter& source, const DocumentLink& link, std::uint32_t floor) {
    const auto next = link.end < source.text.size() ? source.text[link.end] : U'\n';
    auto begin = link.begin;
    if (blank(next) || std::u32string_view(U".,;:!?)\"”’…").find(next) != std::u32string_view::npos)
        while (begin > floor && blank(source.text[begin - 1])) --begin;
    return {begin, link.end};
}
/** "2. Note" or "[2] Note" without its number, when `marker` holds the same number. */
void drop_note_number(const std::u32string& marker, std::u32string& note) {
    const auto digit = [](char32_t c) { return c >= U'0' && c <= U'9'; };
    std::u32string number;
    std::copy_if(marker.begin(), marker.end(), std::back_inserter(number), digit);
    const std::size_t begin = !note.empty() && (note[0] == U'[' || note[0] == U'(') ? 1 : 0;
    auto at = begin + number.size();
    if (number.empty() || note.compare(begin, number.size(), number) != 0) return;
    const auto mark = at;
    while (at < note.size() && (note[at] == U'.' || note[at] == U')' || note[at] == U']' || note[at] == U':')) ++at;
    if (at == mark || at >= note.size() || !blank(note[at])) return;
    note.erase(0, at + 1);
}
char32_t base_latin(char32_t c);
std::u32string compose_word_note(const std::u32string& words, const std::u32string& body) {
    const bool repeated = body.size() >= words.size() && std::equal(words.begin(), words.end(), body.begin(),
        [](char32_t a, char32_t b) { return a == b || base_latin(a) == base_latin(b); });
    return repeated ? body : words + U": " + body;
}
void index_note_resource(NoteStore& store, EpubDocument& document, const std::string& resource,
                         const std::function<bool()>& stop) {
    std::size_t index = 0;
    if (!document.chapter_index_for(resource, index)) return;
    for (std::uint32_t part = 0; part < 64; ++part) {
        Chapter notes;
        std::string error;
        if (!document.load_chapter(index, notes, error, ChapterLoad::Reading, part, stop)) return;
        for (const auto& fragment : notes.fragments) {
            std::uint32_t begin = 0, end = 0;
            bool back_link = false;
            const auto body = note_body(notes, fragment.offset, begin, end, back_link);
            if (body.empty() || (!back_link && !note_id(fragment.id))) continue;
            std::string utf8;
            for (const auto c : body) append_utf8(utf8, c);
            const auto key = resource + (back_link ? "#" : "#?") + fragment.id;  // "?": only its name shows that it is a note.
            if (store.bytes + key.size() + utf8.size() > kNoteStoreBytes) return;
            store.bytes += key.size() + utf8.size();
            store.texts.emplace(key, std::move(utf8));
        }
        if (notes.last_part) return;
    }
}
}

// Fork: when one XHTML file holds several chapters, each table-of-contents target at the file's top TOC level
// starts a new page, as a chapter does in a printed book.
void prepare_chapter_breaks(EpubDocument& document, const Chapter& chapter) {
    chapter.toc_breaks.clear();
    if (chapter.resource.empty() || chapter.resource == "text") return;
    const auto& toc = document.toc();
    // Chapter level: the deepest TOC level that starts a file (parts and chapters), so sub-sections inside a
    // chapter stay inline. A book whose every entry points into a file uses its shallowest level.
    unsigned file_level = 0, shallowest = ~0U;
    bool file_starts = false;
    for (const auto& entry : toc) {
        shallowest = std::min(shallowest, entry.depth);
        if (entry.fragment.empty()) { file_level = std::max(file_level, entry.depth); file_starts = true; }
    }
    const unsigned chapter_level = file_starts ? file_level : shallowest;
    for (const auto& entry : toc) {
        if (entry.resource != chapter.resource || entry.depth > chapter_level || entry.fragment.empty()) continue;
        std::uint32_t offset = 0;
        if (chapter.fragment_offset(entry.fragment, offset) && offset > 0) chapter.toc_breaks.push_back(offset);
        if (chapter.toc_breaks.size() >= 512) break;
    }
    std::sort(chapter.toc_breaks.begin(), chapter.toc_breaks.end());
    chapter.toc_breaks.erase(std::unique(chapter.toc_breaks.begin(), chapter.toc_breaks.end()), chapter.toc_breaks.end());
    // A target only a few lines after the file start or the previous chapter is a subtitle of that title
    // (e.g. a part title followed by a place and date); breaking there would leave a page with one heading.
    constexpr std::uint32_t kMinimumChapterText = 200;
    std::uint32_t previous = 0;
    std::vector<std::uint32_t> kept;
    for (const auto offset : chapter.toc_breaks)
        if (offset - previous >= kMinimumChapterText) { kept.push_back(offset); previous = offset; }
    chapter.toc_breaks = std::move(kept);
}
void prepare_page_notes(EpubDocument& document, const Chapter& chapter, const std::function<bool()>& stop) {
    prepare_chapter_breaks(document, chapter);
    std::vector<std::string> wanted;
    bool sign = false;
    for (const auto& link : chapter.links)
        if (link.resource != chapter.resource && !way_back(chapter, link, sign) && (!note_marker(chapter, link).empty() || !note_words(chapter, link).empty()) &&
            std::find(wanted.begin(), wanted.end(), link.resource) == wanted.end()) wanted.push_back(link.resource);
    auto& store = note_store();
    const std::lock_guard<std::mutex> lock(store.mutex);
    const auto& book = document.metadata().book_id;
    if (store.book != book) { store.texts.clear(); store.indexed.clear(); store.bytes = 0; store.book = book; }
    for (const auto& resource : wanted) {
        if (store.indexed.count(resource)) continue;
        const auto before = store.texts.size();
        index_note_resource(store, document, resource, stop);
        if (stop && stop()) {
            // Cancelled: forget the partial index so that every reader sees the same notes later.
            const auto prefix = resource + "#";
            for (auto it = store.texts.lower_bound(prefix); it != store.texts.end() && it->first.compare(0, prefix.size(), prefix) == 0;) {
                store.bytes -= it->first.size() + it->second.size();
                it = store.texts.erase(it);
            }
            (void)before;
            return;
        }
        store.indexed.insert(resource);
    }
}

const ChapterNoteMarks& chapter_notes(const Chapter& source, bool enabled) {
    auto& marks = source.notes;
    if (marks.ready && marks.enabled == enabled) return marks;
    marks = {};
    marks.ready = true;
    marks.enabled = enabled;
    if (!enabled || source.links.empty()) return marks;
    std::unordered_map<std::string_view, std::uint32_t> fragments;
    std::vector<std::uint32_t> refs;
    std::vector<std::u32string> texts;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> terms;
    std::uint32_t sign_end = 0;
    for (std::uint32_t i = 0; i < source.links.size(); ++i) {
        const auto& link = source.links[i];
        bool return_sign = false;
        if (way_back(source, link, return_sign)) {
            if (return_sign) marks.hidden.emplace_back(link.begin, link.end);
            continue;
        }
        const auto marker = note_marker(source, link);
        const auto words = marker.empty() ? note_words(source, link) : std::u32string{};
        if (marker.empty() && words.empty()) continue;
        const bool symbol = symbol_marker(marker);
        std::u32string body;
        bool named = true;  // Something shows that the target is a note, not only a place in the text.
        if (link.resource == source.resource) {
            if (fragments.empty()) {
                fragments.reserve(source.fragments.size());
                for (const auto& fragment : source.fragments) fragments.emplace(fragment.id, fragment.offset);
            }
            const auto target = fragments.find(link.fragment);
            if (target == fragments.end() || target->second < link.end) continue;
            std::uint32_t begin = 0, end = 0;
            bool back_link = false;
            body = note_body(source, target->second, begin, end, back_link);
            if (body.empty() || (begin <= link.begin && link.begin < end) || (marker.empty() && !back_link) ||
                (symbol && !back_link && !note_id(link.fragment))) continue;
            marks.bodies.emplace_back(begin, end);
            named = back_link || symbol || note_id(link.fragment) || std::any_of(marker.begin(), marker.end(), [](char32_t c) { return c == U'*' || c == 0x2020 || c == 0x2021; });
        } else {
            auto& store = note_store();
            const std::lock_guard<std::mutex> lock(store.mutex);
            auto found = store.texts.find(link.resource + "#" + link.fragment);
            if (found == store.texts.end() && !marker.empty()) found = store.texts.find(link.resource + "#?" + link.fragment);
            if (found == store.texts.end()) continue;
            body = graphics::decode_utf8(found->second);
        }
        auto term = std::make_pair(link.begin, link.end);
        std::u32string text;
        if (marker.empty()) {
            while (term.first < term.second && blank(source.text[term.first])) ++term.first;
            while (term.second > term.first && blank(source.text[term.second - 1])) --term.second;
            text = compose_word_note(words, body);
        } else {
            text = compose_note(marker, std::move(body));
            const auto found = named ? sign_term(source, link, marker, text, sign_end) : app_detail::NoteTerm{};
            sign_end = link.end;
            if (found.end) {
                term = {static_cast<std::uint32_t>(found.begin), static_cast<std::uint32_t>(found.end)};
                text.erase(0, marker.size() + 1);
                drop_note_number(marker, text);
                if (!found.in_note) text = source.text.substr(found.begin, found.end - found.begin) + U": " + text;
            } else if (symbol) text.erase(0, std::min(text.size(), marker.size() + 1));
        }
        if (text.empty()) continue;
        terms.push_back(term);
        refs.push_back(i);
        texts.push_back(std::move(text));
    }
    auto& bodies = marks.bodies;
    std::sort(bodies.begin(), bodies.end());
    std::vector<std::pair<std::uint32_t, std::uint32_t>> merged;
    for (const auto& body : bodies) {
        if (!merged.empty() && body.first <= merged.back().second) merged.back().second = std::max(merged.back().second, body.second);
        else merged.push_back(body);
    }
    bodies = std::move(merged);
    for (std::size_t i = 0; i < refs.size(); ++i) {
        const auto at = source.links[refs[i]].begin;
        const auto body = std::upper_bound(bodies.begin(), bodies.end(), std::make_pair(at, UINT32_MAX));
        if (body != bodies.begin() && at < std::prev(body)->second) continue;  // A reference inside a note.
        const auto& link = source.links[refs[i]];
        marks.refs.push_back(refs[i]);
        marks.texts.push_back(std::move(texts[i]));
        marks.terms.push_back(terms[i]);
        const auto marker = note_marker(source, link);
        const bool sign = !marker.empty();
        if (sign && terms[i].first == link.begin) {
            if (symbol_marker(marker)) marks.hidden.emplace_back(link.begin, link.end);
            continue;
        }
        marks.bold.push_back(terms[i]);
        if (sign) marks.hidden.push_back(hidden_sign(source, link, terms[i].second));
    }
    std::sort(marks.hidden.begin(), marks.hidden.end());
    return marks;
}

std::size_t readable_offset(const Chapter& source, std::size_t start, bool author) {
    auto offset = visible_offset(source, start, author);
    const auto& marks = source.notes;
    if (!marks.ready || !marks.enabled || marks.bodies.empty()) return offset;
    for (;;) {
        const auto body = std::upper_bound(marks.bodies.begin(), marks.bodies.end(),
            std::make_pair(static_cast<std::uint32_t>(std::min<std::size_t>(offset, UINT32_MAX)), UINT32_MAX));
        if (body == marks.bodies.begin() || offset >= std::prev(body)->second) return offset;
        offset = visible_offset(source, std::prev(body)->second, author);
    }
}
std::size_t restore_readable_offset(const Chapter& source, std::size_t start) {
    const auto next = readable_offset(source, start, true);
    if (next < source.text.size() || start >= source.text.size()) return next;
    for (auto run = source.runs.rbegin(); run != source.runs.rend(); ++run) {
        const auto& style = source.style(run->style);
        if (!style.hidden && style.display != document::css::Display::None) return run->begin;
    }
    return next;
}

const DocumentImage* image_at(const Chapter& source, std::size_t start) {
    for (const auto& image : source.images)
        if (image.begin <= start && start < image.end && image.end <= source.text.size()) return &image;
    return nullptr;
}
namespace {
// Fork: carries a section's last body line into the page (widow/orphan control).
void take_tail(graphics::Page& page, const graphics::Page& section, bool body) {
    page.tail_start = section.tail_start;
    page.tail_top = body ? section.tail_top : -1;
    page.tail_height = section.tail_height;
    page.tail_paragraph_lines = section.tail_paragraph_lines;
    page.tail_paragraph_start = section.tail_paragraph_start;
    page.tail_paragraph_end = section.tail_paragraph_end;
}
const std::vector<std::uint32_t>& flush_paragraphs(const Chapter& source);
bool chapter_opening(const Chapter& source, std::vector<TextBlock>::const_iterator block, std::size_t cursor);
bool flush_at(const std::vector<std::uint32_t>& flush, std::size_t offset) {
    const auto at = std::upper_bound(flush.begin(), flush.end(), static_cast<std::uint32_t>(offset));
    return at != flush.begin() && offset - *std::prev(at) <= 4;
}
// Fork: true when a table-of-contents target falls inside this block, so the block starts a chapter.
bool toc_break(const Chapter& source, const TextBlock& block) {
    const auto& breaks = source.toc_breaks;
    const auto at = std::lower_bound(breaks.begin(), breaks.end(), block.begin);
    return at != breaks.end() && *at < block.end;
}
// Fork (B1): a chapter's opening title starts about a fifth of the text area down, as in a printed book.
int chapter_drop(const graphics::LayoutSpec& spec) { return std::min(spec.opening_drop ? spec.opening_drop : spec.height / 5, spec.height / 2); }
int css_pixels(float value, float scale, int lower, int upper) {
    return static_cast<int>(std::lround(std::clamp(value * scale, static_cast<float>(lower), static_cast<float>(upper))));
}

graphics::Page plan_author_content(graphics::Font& font, const Chapter& source, std::size_t start,
                                   const graphics::LayoutSpec& spec, bool collect, const std::function<bool()>& stop,
                                   const graphics::AuthorFonts* fonts) {
    namespace css = document::css;
    graphics::Page page;
    page.start = page.end = start;
    page.font_px = spec.font_px;
    const auto bottom = spec.top + spec.height;
    const float scale = spec.font_px / 16.f;
    int top = spec.top;
    auto cursor = start;
    while (cursor < source.text.size() && top < bottom) {
        if (stop && stop()) { page.error = "Layout cancelled"; break; }
        const auto block = std::lower_bound(source.blocks.begin(), source.blocks.end(), cursor,
            [](const TextBlock& item, std::size_t offset) { return item.end <= offset; });
        if (block == source.blocks.end()) break;
        const auto& style = source.style(block->style);
        const bool page_started = page.end > page.start;
        const auto block_start = readable_offset(source, block->begin, true);
        const bool first_line = cursor == block_start;
        if (first_line && page_started && (style.break_before == css::Break::Always || toc_break(source, *block))) break;
        const auto length = [&](float value, unsigned bit, int width) {
            return value * (style.box_percentages & bit ? width / 100.f : scale);
        };
        const auto side = [&](std::size_t i, int limit) {
            return css_pixels(length(style.margin_px[i], css::ComputedStyle::margin_percent << i, spec.width) +
                              length(style.padding_px[i], css::ComputedStyle::padding_percent << i, spec.width), 1, 0, limit);
        };
        int before = first_line ? side(0, spec.height / 6) : 0;
        if (first_line && !page_started && top == spec.top && block->kind == BlockKind::Heading &&
            chapter_opening(source, block, cursor))
            before = std::max(before, chapter_drop(spec));
        const int after = side(2, spec.height / 6);
        graphics::LayoutSpec part = spec;
        const int left = side(3, spec.width / 4), right = side(1, spec.width / 4);
        part.left += left;
        part.width -= left + right;
        part.top = top + before;
        part.height = bottom - part.top;
        if (part.height <= 0) break;
        const auto* image = image_at(source, cursor);
        if (image) {
            const bool image_only = source.blocks.size() == 1;
            const int screen_width = 2 * spec.left + spec.width;
            const int box_left = style.bleed & (1U << 3) ? 0 : part.left;
            const int box_width = (style.bleed & (1U << 1) ? screen_width : part.left + part.width) - box_left;
            const int box_top = !page_started && top == spec.top && spec.bleed_to_screen_top && (style.bleed & 1U) ? 0 : part.top;
            const int box_height = bottom - box_top;
            const auto minimum_width = std::min(32, box_width);
            int width = box_width;
            if (style.width_px >= 0) width = css_pixels(length(style.width_px, css::ComputedStyle::width_percent, box_width), 1, minimum_width, width);
            if (style.max_width_px >= 0) width = css_pixels(length(style.max_width_px, css::ComputedStyle::max_width_percent, box_width), 1, minimum_width, width);
            const bool auto_left = style.margin_auto & (1U << 3), auto_right = style.margin_auto & (1U << 1);
            int x = box_left;
            if ((auto_left && auto_right) || style.align == css::Align::Center) x += (box_width - width) / 2;
            else if (auto_left || style.align == css::Align::Right) x += box_width - width;
            int height;
            if (!image_only && image->width && image->height) {
                height = static_cast<int>(std::max<std::int64_t>(1, std::int64_t{width} * image->height / image->width));
            } else {
                const int full_height = image_only ? std::max(1, spec.height - before - after) : std::min(spec.height / 2, 480);
                height = std::max(32, full_height * width / box_width);
            }
            if (height > box_height && page_started) break;
            if (collect) page.images.push_back({image->begin, x, box_top, width,
                                               std::min(height, box_height), image->resource});
            page.end = image->end;
            page.tail_top = -1;
            top = box_top + std::min(height, box_height);
        } else {
            const auto maximum_font = std::min(part.width / 2, 128);
            part.font_px = css_pixels(style.font_px, scale, 8, maximum_font);
            part.line_height = css_pixels(style.line_height_px, scale, 1, 320);
            part.paragraph_gap = 0;
            part.limit_english_justification = style.language != css::TextLanguage::Other &&
                block->kind != BlockKind::Preformatted;
            const auto run_at = [&](std::size_t i) {
                return std::lower_bound(source.runs.begin(), source.runs.end(), i,
                    [](const TextRun& item, std::size_t offset) { return item.end <= offset; });
            };
            auto run = run_at(cursor);
            const css::ComputedStyle* cached_style = nullptr;
            graphics::GlyphStyle cached_glyph_style{};
            const bool english_prose = block->kind == BlockKind::Paragraph &&
                (style.language == css::TextLanguage::EnglishUS || style.language == css::TextLanguage::EnglishGB);
            // Fork: chapter headings are always centred (unless the book asks for right alignment), without indent.
            const bool centred_heading = block->kind == BlockKind::Heading && style.align != css::Align::Right;
            const auto alignment = centred_heading ? graphics::TextAlign::Center :
                english_prose && !style.align_declared ?
                graphics::TextAlign::Justify : static_cast<graphics::TextAlign>(style.align);
            const bool flush = block->kind == BlockKind::Paragraph && flush_at(flush_paragraphs(source), block->begin);
            const std::uint16_t heading_families = block->kind == BlockKind::Heading && fonts ? fonts->heading_slot : 0;
            const graphics::StyledLayout format{block_start,
                centred_heading || flush ? 0 :
                css_pixels(length(style.indent_px, css::ComputedStyle::indent_percent, part.width), 1, -left, part.width / 3),
                alignment, [&](std::size_t i) {
                    if (run == source.runs.end() || i >= run->end || i < run->begin) run = run_at(i);
                    const auto& selected = run != source.runs.end() && run->begin <= i ? source.style(run->style) : style;
                    if (cached_style == &selected) return cached_glyph_style;
                    const auto english = selected.language == css::TextLanguage::EnglishGB ? graphics::EnglishHyphenation::Gb :
                        selected.language == css::TextLanguage::EnglishUS ? graphics::EnglishHyphenation::Us : graphics::EnglishHyphenation::None;
                    const auto hyphens = selected.hyphens == css::Hyphens::Auto ? graphics::Hyphenation::Auto :
                        selected.hyphens == css::Hyphens::None ? graphics::Hyphenation::None : graphics::Hyphenation::Manual;
                    cached_glyph_style = {
                        css_pixels(selected.font_px, scale, 8, maximum_font),
                        css_pixels(selected.line_height_px, scale, 1, 320),
                        selected.bold, selected.italic, selected.underline,
                        selected.hidden, selected.display == css::Display::None,
                        selected.font_families ? selected.font_families : heading_families, hyphens, english};
                    cached_style = &selected;
                    return cached_glyph_style;
                }};
            auto section = graphics::layout_page(font, std::u32string_view(source.text).substr(0, block->end),
                                                 cursor, part, collect, stop, &format, fonts);
            if (!section.error.empty()) { page.error = std::move(section.error); break; }
            if (section.end <= cursor) break;
            const bool complete = section.end == block->end;
            const bool keep_with_next = block->kind == BlockKind::Heading || style.break_after == css::Break::Avoid;
            if (page_started && first_line &&
                ((!complete && (keep_with_next || style.break_inside == css::Break::Avoid)) ||
                 (complete && keep_with_next && std::next(block) != source.blocks.end() &&
                  section.next_top + after + spec.line_height > bottom))) break;
            page.lines.insert(page.lines.end(), section.lines.begin(), section.lines.end());
            page.glyphs.insert(page.glyphs.end(), section.glyphs.begin(), section.glyphs.end());
            page.end = section.end;
            take_tail(page, section, block->kind == BlockKind::Paragraph || block->kind == BlockKind::ListItem);
            top = section.next_top;
            if (!complete) break;
        }
        top += after;
        if (style.break_after == css::Break::Always) break;
        cursor = readable_offset(source, page.end, true);
    }
    page.next_top = top;
    return page;
}
void spread_bottom_slack(graphics::Page& page, const graphics::LayoutSpec& spec) {
    if (page.lines.size() < 2) return;
    int tallest_line = 0, content_bottom = 0;
    std::vector<int> row_tops;
    row_tops.reserve(page.lines.size() + page.images.size());
    for (const auto& line : page.lines) {
        tallest_line = std::max(tallest_line, line.bottom - line.top);
        content_bottom = std::max(content_bottom, line.bottom);
        row_tops.push_back(line.top);
    }
    for (const auto& image : page.images) {
        content_bottom = std::max(content_bottom, image.y + image.height);
        row_tops.push_back(image.y);
    }
    const int slack = spec.top + spec.height - content_bottom;
    std::sort(row_tops.begin(), row_tops.end());
    row_tops.erase(std::unique(row_tops.begin(), row_tops.end()), row_tops.end());
    // Fork: up to two lines of slack (widow/orphan moves, footnotes) are spread so that page bottoms line up.
    if (slack <= 0 || slack >= 2 * tallest_line + tallest_line / 2 || row_tops.size() < 2) return;
    const auto shift = [&](int top) {
        const auto row = std::lower_bound(row_tops.begin(), row_tops.end(), top) - row_tops.begin();
        return static_cast<int>(slack * row / static_cast<std::ptrdiff_t>(row_tops.size() - 1));
    };
    for (auto& glyph : page.glyphs) {
        const auto line = std::upper_bound(page.lines.begin(), page.lines.end(), glyph.index,
            [](std::size_t index, const graphics::TextLine& item) { return index < item.start; });
        if (line == page.lines.begin()) continue;
        // Fork: a drop cap belongs to its first row but stands on the last row beside it.
        const auto own = std::prev(line);
        const bool initial = page.initial_rows > 1 && glyph.index == page.initial_start && page.lines.end() - own >= page.initial_rows;
        glyph.baseline += shift((initial ? own + (page.initial_rows - 1) : own)->top);
    }
    for (auto& line : page.lines) {
        const int offset = shift(line.top);
        line.top += offset; line.baseline += offset; line.bottom += offset;
    }
    for (auto& image : page.images) image.y += shift(image.y);
    page.next_top = content_bottom + slack;
}
// Fork: simplified layout ignores author CSS, so chapter titles written as short paragraphs
// (e.g. <p class="title">) would look like body text. A chapter's leading run of short,
// non-sentence paragraphs is treated as its title group.
enum class TitleRole { None, Main, Sub, Verse };
bool short_title_text(const std::u32string& text, const TextBlock& block) {
    std::size_t begin = block.begin, end = std::min<std::size_t>(block.end, text.size());
    const auto blank = [](char32_t c) { return c == U' ' || c == U'\t' || c == U'\n' || c == U'\r' || c == 0xA0 || c == 0x3000; };
    while (begin < end && blank(text[begin])) ++begin;
    while (end > begin && blank(text[end - 1])) --end;
    const auto length = end - begin;
    if (length == 0 || length > 60) return false;
    const char32_t first = text[begin], last = text[end - 1];
    if (first == U'-' || first == 0x2013 || first == 0x2014 || first == U'"' || first == 0x201C ||
        first == U'\'' || first == 0x2018 || first == 0xAB) return false;  // dialogue
    if (last == U',' || last == U';' || last == U':') return false;
    if (last == U'.' && length > 14) return false;  // a sentence rather than "Chương I."
    // Only Latin-script titles (Vietnamese, English); CJK books keep upstream behaviour.
    bool latin = false, digit = false, other = false;
    for (auto i = begin; i < end && !latin; ++i) {
        const char32_t c = text[i];
        latin = (c >= U'A' && c <= U'Z') || (c >= U'a' && c <= U'z') || (c >= 0xC0 && c <= 0x24F) || (c >= 0x1E00 && c <= 0x1EFF);
        digit = digit || (c >= U'0' && c <= U'9');
        other = other || c >= 0x2E80;
    }
    // Fork: a date line such as "(1-4.6.1666)" or "480 Tr.CN" under a title belongs to the title group.
    return latin || (digit && !other && length <= 32);
}
// Fork: "Chương 12: ..." names a chapter even when it is long or ends like a sentence.
bool labelled_title_text(const std::u32string& text, const TextBlock& block);
bool label_text_only(const std::u32string& text, const TextBlock& block);
/** One line of a verse or of a list: short, and not a line of dialogue when it opens the run. */
bool short_line(const std::u32string& text, const TextBlock& block, bool first) {
    constexpr std::size_t longest = 90;
    std::size_t begin = block.begin, end = std::min<std::size_t>(block.end, text.size());
    while (begin < end && blank(text[begin])) ++begin;
    while (end > begin && blank(text[end - 1])) --end;
    if (block.kind != BlockKind::Paragraph || begin == end || end - begin > longest) return false;
    if (first && (text[begin] == U'-' || text[begin] == 0x2013 || text[begin] == 0x2014)) return false;
    return std::all_of(text.begin() + static_cast<std::ptrdiff_t>(begin), text.begin() + static_cast<std::ptrdiff_t>(end), [](char32_t c) { return c < 0x2E80; });
}
/** The run of short lines below the title that starts at `title`. A verse is written in other markup than the paragraphs
 *  after it; a longer run in the markup of the text is text, so that no part of it is taken for a title. */
void find_opening_lines(const Chapter& source, std::vector<TextBlock>::const_iterator title) {
    constexpr std::size_t most_lines = 40, most_closing_lines = 8;
    const auto& blocks = source.blocks;
    auto it = title;
    while (it != blocks.end() && (it->kind == BlockKind::Image || it->kind == BlockKind::Heading)) ++it;
    if (it == blocks.end()) return;
    if (it == title || std::prev(it)->kind == BlockKind::Image) {
        if (!short_title_text(source.text, *it) && !labelled_title_text(source.text, *it)) return;
        ++it;
    }
    const auto same_as_next = [&](auto line) { return std::next(line) != blocks.end() && std::next(line)->markup == line->markup; };
    if (it != blocks.end() && label_text_only(source.text, *std::prev(it)) && short_title_text(source.text, *it) && !same_as_next(it)) ++it;
    const auto first = it;
    while (it != blocks.end() && static_cast<std::size_t>(it - first) <= most_lines && short_line(source.text, *it, it == first)) ++it;
    std::size_t lines = static_cast<std::size_t>(it - first);
    if (lines < 2 || lines > most_lines) return;
    const auto body = std::find_if(it, blocks.end(), [](const TextBlock& block) { return block.kind == BlockKind::Paragraph; });
    const auto body_markup = body == blocks.end() ? 0 : body->markup;
    const auto text_at = std::find_if(first, it, [&](const TextBlock& block) { return block.markup == body_markup; });
    const auto verse = static_cast<std::size_t>(text_at - first);
    if (verse >= 2 && (body != blocks.end() || text_at != it || verse <= most_closing_lines)) {
        bool alike = false, misread = false;
        for (auto line = first; line != text_at; ++line) {
            alike = alike || (std::next(line) != text_at && std::next(line)->markup == line->markup);
            misread = misread || !short_title_text(source.text, *line);
        }
        if (alike || misread) { source.opening_lines.push_back({first->begin, std::prev(text_at)->end, true}); return; }
    }
    if (lines >= 4 && std::all_of(first, it, [&](const TextBlock& block) { return block.markup == first->markup; }))
        source.opening_lines.push_back({first->begin, std::prev(it)->end, false});
}
const std::vector<Chapter::OpeningLines>& opening_lines(const Chapter& source) {
    if (source.opening_lines_ready >= 0) return source.opening_lines;
    source.opening_lines.clear();
    if (source.part == 0 && !source.starts_in_paragraph) find_opening_lines(source, source.blocks.begin());
    for (const auto offset : source.toc_breaks) {
        const auto title = std::lower_bound(source.blocks.begin(), source.blocks.end(), offset,
            [](const TextBlock& block, std::uint32_t at) { return block.end <= at; });
        if (title != source.blocks.end() && (source.opening_lines.empty() || title->begin >= source.opening_lines.back().end))
            find_opening_lines(source, title);
    }
    source.opening_lines_ready = 1;
    return source.opening_lines;
}
TitleRole title_role(const Chapter& source, std::vector<TextBlock>::const_iterator target) {
    // EPUB only: TXT chapters have no resource and use their own heading detection.
    if (source.resource.empty() || source.resource == "text" || target->kind != BlockKind::Paragraph) return TitleRole::None;
    for (const auto& lines : opening_lines(source))
        if (target->begin >= lines.begin && target->begin < lines.end) return lines.verse ? TitleRole::Verse : TitleRole::None;
    // A chapter that starts inside a file: its title paragraph, then the name when the title is only a label.
    if (target != source.blocks.begin() && !source.toc_breaks.empty()) {
        if (toc_break(source, *target)) return short_title_text(source.text, *target) || labelled_title_text(source.text, *target) ? TitleRole::Main : TitleRole::None;
        const auto above = std::prev(target);
        if (above->kind == BlockKind::Paragraph && toc_break(source, *above) && label_text_only(source.text, *above) &&
            short_title_text(source.text, *target)) return TitleRole::Sub;
    }
    if (source.part != 0 || source.starts_in_paragraph) return TitleRole::None;
    bool main_taken = false;
    unsigned text_blocks = 0, visited = 0;
    for (auto it = source.blocks.begin(); it != source.blocks.end() && text_blocks < 4 && visited < 16; ++it, ++visited) {
        if (it->kind == BlockKind::Image) continue;
        if (it->kind == BlockKind::Heading) { main_taken = true; ++text_blocks; continue; }
        if (it->kind != BlockKind::Paragraph || !(short_title_text(source.text, *it) || (!main_taken && labelled_title_text(source.text, *it)))) return TitleRole::None;
        if (it == target) return main_taken ? TitleRole::Sub : TitleRole::Main;
        main_taken = true;
        ++text_blocks;
    }
    return TitleRole::None;
}
// Fork (B2): a scene break is a short paragraph made only of ornaments such as "* * *", "***", "⁂" or "- - -".
bool scene_break_text(const std::u32string& text, const TextBlock& block) {
    const auto end = std::min<std::size_t>(block.end, text.size());
    if (block.begin >= end || end - block.begin > 16) return false;
    unsigned marks = 0, dashes = 0;
    for (auto i = block.begin; i < end; ++i) {
        const char32_t c = text[i];
        if (c == U' ' || c == U'\t' || c == U'\n' || c == U'\r' || c == 0xA0 || c == 0x2009 || c == 0x3000) continue;
        if (c == U'*' || c == U'#' || c == U'~' || c == 0x2042 || c == 0x2217 || c == 0x2022 || c == 0xB7 ||
            (c >= 0x25C6 && c <= 0x25CF) || (c >= 0x2605 && c <= 0x2606) || (c >= 0x2726 && c <= 0x2756)) ++marks;
        else if (c == U'-' || c == U'_' || c == U'=' || c == 0x2013 || c == 0x2014) ++dashes;
        else return false;
    }
    return marks > 0 || dashes >= 3;
}
// Fork (B2): Chinese typesetting indents every paragraph, so only Latin-script paragraphs start flush.
bool latin_paragraph(const std::u32string& text, const TextBlock& block) {
    const auto end = std::min<std::size_t>({block.end, text.size(), static_cast<std::size_t>(block.begin) + 16});
    for (auto i = static_cast<std::size_t>(block.begin); i < end; ++i) {
        const char32_t c = text[i];
        if ((c >= U'A' && c <= U'Z') || (c >= U'a' && c <= U'z') || (c >= 0xC0 && c <= 0x24F) || (c >= 0x1E00 && c <= 0x1EFF))
            return true;
        if (c >= 0x2E80) return false;
    }
    return false;
}
// Fork (B2): paragraphs that follow a chapter title or a scene break start flush left, as in printed books.
const std::vector<std::uint32_t>& flush_paragraphs(const Chapter& source) {
    if (source.flush_ready >= 0) return source.flush_paragraphs;
    source.flush_paragraphs.clear();
    bool pending = false;
    for (auto it = source.blocks.begin(); it != source.blocks.end(); ++it) {
        if (it->kind == BlockKind::Image) continue;
        if (it->kind == BlockKind::Heading || title_role(source, it) != TitleRole::None ||
            (it->kind == BlockKind::Paragraph && scene_break_text(source.text, *it))) { pending = true; continue; }
        if (pending && it->kind == BlockKind::Paragraph && latin_paragraph(source.text, *it))
            source.flush_paragraphs.push_back(static_cast<std::uint32_t>(it->begin));
        pending = false;
    }
    source.flush_ready = 1;
    return source.flush_paragraphs;
}
// Fork (B1): true when block is the chapter's first text block and the page starts at it.
bool chapter_opening(const Chapter& source, std::vector<TextBlock>::const_iterator block, std::size_t cursor) {
    if (cursor > block->begin + 4) return false;
    if (toc_break(source, *block)) return true;
    if (source.part != 0 || source.starts_in_paragraph) return false;
    for (auto it = source.blocks.begin(); it != block; ++it)
        if (it->kind != BlockKind::Image) return false;
    return true;
}
// Fork: scene breaks are centred in EPUB text; plain text keeps its own line structure.
bool centred_break(const Chapter& source, const TextBlock& block) {
    return !source.resource.empty() && source.resource != "text" && block.kind == BlockKind::Paragraph &&
           scene_break_text(source.text, block);
}
bool has_scene_break(const Chapter& source) {
    if (source.scene_break_ready < 0)
        source.scene_break_ready = std::any_of(source.blocks.begin(), source.blocks.end(),
            [&](const TextBlock& block) { return centred_break(source, block); });
    return source.scene_break_ready > 0;
}
char32_t upper_latin(char32_t c) {
    if ((c >= U'a' && c <= U'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7)) return c - 32;
    if ((c >= 0x100 && c <= 0x137) || (c >= 0x14A && c <= 0x177) || c == 0x1A1 || (c >= 0x1EA0 && c <= 0x1EF9))
        return c == 0x131 ? U'I' : c == 0x1A1 ? 0x1A0 : c & ~char32_t{1};
    return c == 0x1B0 ? 0x1AF : c;
}
bool capital_latin(char32_t c) {
    return (c >= U'A' && c <= U'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7) || c == 0x102 || c == 0x110 || c == 0x128 ||
           c == 0x168 || c == 0x1A0 || c == 0x1AF || (c >= 0x1EA0 && c <= 0x1EF9 && !(c & 1));
}
char32_t base_latin(char32_t c) {
    c = c >= U'A' && c <= U'Z' ? c + 32 : c;
    if (c < 0xC0) return c;
    const auto within = [c](char32_t first, char32_t last) { return c >= first && c <= last; };
    if (within(0xC0, 0xC5) || within(0xE0, 0xE5) || within(0x102, 0x103) || within(0x1EA0, 0x1EB7)) return U'a';
    if (within(0xC8, 0xCB) || within(0xE8, 0xEB) || within(0x1EB8, 0x1EC7)) return U'e';
    if (within(0xCC, 0xCF) || within(0xEC, 0xEF) || within(0x128, 0x129) || within(0x1EC8, 0x1ECB)) return U'i';
    if (within(0xD2, 0xD6) || within(0xF2, 0xF6) || within(0x1A0, 0x1A1) || within(0x1ECC, 0x1EE3)) return U'o';
    if (within(0xD9, 0xDC) || within(0xF9, 0xFC) || within(0x168, 0x169) || within(0x1AF, 0x1B0) || within(0x1EE4, 0x1EF1)) return U'u';
    if (c == 0xDD || c == 0xFD || within(0x1EF2, 0x1EF9)) return U'y';
    return within(0x110, 0x111) ? U'd' : c;
}
bool title_space(char32_t c) { return c == U' ' || c == 0xA0 || c == U'\t' || c == U'\n' || c == U'\r' || c == 0x3000 || (c >= 0x2000 && c <= 0x200B); }
bool title_separator(char32_t c) {
    return c == U':' || c == U'.' || c == U'-' || c == U')' || c == U'|' || c == U'~' || c == U'/' || c == 0xB7 || c == 0x2022 ||
           (c >= 0x2010 && c <= 0x2015) || c == 0x2026 || c == 0x3001 || c == 0xFF0E || c == 0xFF1A;
}
/** Fork: a chapter label such as "Chương 1", "Quyển 2 Chương 5" or a bare "3" at the start of a title. */
struct ChapterLabel {
    std::size_t end = 0;    // where the label stops; 0 when the block has none
    std::size_t title = 0;  // where the name begins; 0 when the block holds nothing but the label
    bool bare = false;
};
/** Bare numbers ("3: Tên", "IV. Tên") are accepted only on request: inside a chapter they are list items or sub-sections. */
ChapterLabel chapter_label(const std::u32string& text, const TextBlock& block, bool allow_bare) {
    constexpr std::size_t kWordScalars = 14;
    static constexpr std::u32string_view words[] = {U"chuong", U"chapter", U"chap", U"phan", U"hoi", U"quyen", U"cuon", U"tap", U"part",
        U"book", U"volume", U"ky", U"bai", U"thien", U"tiet", U"man", U"ngoai truyen", U"phien ngoai"};
    static constexpr std::u32string_view numerals[] = {U"mot", U"hai", U"ba", U"bon", U"tu", U"nam", U"lam", U"sau", U"bay", U"tam", U"chin",
        U"muoi", U"tram", U"linh", U"le", U"nhat", U"nhi", U"thu", U"one", U"two", U"three", U"four", U"five", U"six", U"seven", U"eight",
        U"nine", U"ten", U"eleven", U"twelve"};
    const auto end = std::min<std::size_t>(block.end, text.size());
    const auto digit = [](char32_t c) { return c >= U'0' && c <= U'9'; };
    const auto letter = [](char32_t c) { return (c >= U'a' && c <= U'z') || (c >= U'A' && c <= U'Z') || c >= 0xC0; };
    const auto combining = [](char32_t c) { return c >= 0x300 && c <= 0x36F; };
    const auto skip_space = [&](std::size_t i) { while (i < end && title_space(text[i])) ++i; return i; };
    // Reads one word without its accents; decomposed accents are skipped.
    const auto fold_word = [&](std::size_t i, std::u32string& folded) {
        folded.clear();
        for (; i < end && (letter(text[i]) || combining(text[i])) && folded.size() <= kWordScalars; ++i)
            if (!combining(text[i])) folded += base_latin(text[i]);
        return i;
    };
    const auto roman = [&](std::size_t from, std::size_t to, std::u32string_view symbols) {
        for (auto i = from; i < to; ++i) if (symbols.find(text[i]) == std::u32string_view::npos) return false;
        return to > from && to - from <= 8;
    };
    std::u32string word, second;
    // A number: "12", "3.1", "1-2", "5B", "XIV" or, after a label word, "Hai Mươi Mốt".
    const auto number_end = [&](std::size_t i, bool bare, bool& spelled) -> std::size_t {
        spelled = false;
        if (i >= end) return 0;
        if (digit(text[i])) {
            const auto from = i;
            while (i < end && (digit(text[i]) || (!bare && i + 1 < end && digit(text[i + 1]) &&
                   (text[i] == U'.' || text[i] == U'-' || text[i] == U'/' || text[i] == 0x2013)))) ++i;
            if (!bare && i < end && letter(text[i]) && (i + 1 >= end || !(letter(text[i + 1]) || combining(text[i + 1])))) ++i;
            return i - from <= (bare ? 4U : 12U) ? i : 0;
        }
        auto stop = i;
        while (stop < end && letter(text[stop])) ++stop;
        if ((stop >= end || !combining(text[stop])) && roman(i, stop, bare ? U"IVXL" : U"IVXLCDM")) return stop;
        if (bare) return 0;
        std::size_t found = 0;
        for (unsigned tokens = 0; tokens < 5; ++tokens) {
            stop = fold_word(i, word);
            if (std::find(std::begin(numerals), std::end(numerals), word) == std::end(numerals)) break;
            found = stop; spelled = true;
            i = skip_space(stop);
        }
        return found;
    };
    ChapterLabel label;
    bool spelled = false;
    auto i = skip_space(block.begin);
    for (unsigned level = 0; level < 3; ++level) {
        auto after = fold_word(i, word);
        if (word == U"ngoai" || word == U"phien") {
            const auto next = fold_word(skip_space(after), second);
            word += U' '; word += second; after = next;
        }
        if (std::find(std::begin(words), std::end(words), word) == std::end(words)) break;
        const auto number = number_end(skip_space(after), false, spelled);
        if (!number) break;
        label.end = number;
        i = number;
        while (i < end && (title_space(text[i]) || title_separator(text[i]) || text[i] == U',')) ++i;
    }
    if (!label.end) {
        if (!allow_bare) return {};
        // Fork: a title that is nothing but a number in words, "Bảy" or "Mười Hai". Accents count: "Thư" is no number.
        static constexpr std::u32string_view spelt[] = {U"MỘT", U"HAI", U"BA", U"BỐN", U"NĂM", U"SÁU", U"BẢY", U"TÁM", U"CHÍN", U"MƯỜI", U"MƯƠI",
            U"MỐT", U"TƯ", U"LĂM", U"ONE", U"TWO", U"THREE", U"FOUR", U"FIVE", U"SIX", U"SEVEN", U"EIGHT", U"NINE", U"TEN", U"ELEVEN", U"TWELVE"};
        std::size_t last = 0;
        for (auto at = i; at < end;) {
            std::u32string upper;
            auto stop = at;
            for (; stop < end && letter(text[stop]) && upper.size() <= kWordScalars; ++stop) upper += upper_latin(text[stop]);
            if (std::find(std::begin(spelt), std::end(spelt), upper) == std::end(spelt)) { last = 0; break; }
            last = at = stop;
            while (at < end && (title_space(text[at]) || title_separator(text[at]))) ++at;
        }
        if (last) { label.end = last; return label; }
        label.end = number_end(i, true, spelled);
        label.bare = true;
        if (!label.end) return {};
    }
    i = label.end;
    bool separated = false, spaced = false;
    for (; i < end && (title_space(text[i]) || title_separator(text[i])); ++i) {
        if (title_separator(text[i])) { separated = true; spaced = false; }
        else { spaced = true; separated = separated || text[i] == U'\n'; }
    }
    if (i >= end) return label;
    // "3.5 triệu", "10:30", "1-4", "X-Men" and "V.I.P" are not a number and a name.
    if (label.bare && (!separated || (!spaced && (digit(text[i]) || !digit(text[label.end - 1]))))) return {};
    const char32_t first = text[i];
    const bool named = capital_latin(first) || first == U'"' || first == 0x201C || first == 0x2018 || first == 0xAB;
    if (!separated && (spelled || !spaced || !named)) return {};
    if (end - i < 2) return {};
    label.title = i;
    return label;
}
bool labelled_title_text(const std::u32string& text, const TextBlock& block) {
    return block.end - block.begin <= 120 && chapter_label(text, block, false).title != 0;
}
bool label_text_only(const std::u32string& text, const TextBlock& block) {
    const auto label = block.end - block.begin <= 40 ? chapter_label(text, block, true) : ChapterLabel{};
    return label.end && !label.title;
}
constexpr int kInitialRows = 3, kInitialMaxPx = 210;  // the glyph bitmap must stay well inside the face's 48 KB cache
/**
 * Fork: a drop cap over the first three lines of a chapter's opening paragraph. Returns false, leaving
 * the paragraph to the ordinary path, for dialogue, short paragraphs, very large text or no room.
 */
bool plan_initial(graphics::Font& font, const std::u32string& text, const TextBlock& block, std::size_t cursor, int top, int bottom,
                  const graphics::LayoutSpec& spec, const std::function<bool()>& stop, const graphics::AuthorFonts* fonts,
                  graphics::Page& section) {
    const auto end = std::min<std::size_t>(block.end, text.size());
    const auto blank = [](char32_t c) { return c == U' ' || c == 0xA0 || c == U'\t' || c == U'\n' || c == U'\r'; };
    while (cursor < end && blank(text[cursor])) ++cursor;
    const std::uint8_t slot = fonts ? fonts->heading_slot : 0;
    if (cursor + 40 > end || !slot || !capital_latin(text[cursor]) || (text[cursor + 1] >= 0x300 && text[cursor + 1] <= 0x36F) ||
        bottom - top < kInitialRows * spec.line_height) return false;
    auto& face = graphics::font_for_slot(font, fonts, slot);
    int body_cap = 0, rows = 0;
    constexpr int probe = 100;
    // The face's capital height never changes, so it is measured once instead of at every chapter.
    static thread_local std::pair<std::string, int> measured;
    if (&face != &font && (measured.second <= 0 || measured.first != fonts->heading_key)) {
        int height = 0;
        if (!face.set_pixel_size(probe) || !face.ink_rows(U'H', height, rows)) return false;
        measured = {fonts->heading_key, height};
    }
    const int face_cap = measured.second;
    if (&face == &font || !face.contains(text[cursor]) || !font.set_pixel_size(spec.font_px) || !font.ink_rows(U'H', body_cap, rows) ||
        face_cap < probe / 3) return false;
    const int px = (((kInitialRows - 1) * spec.line_height + body_cap) * probe + face_cap / 2) / face_cap;
    if (px > kInitialMaxPx || !face.set_pixel_size(px)) return false;
    const int advance = face.advance(text[cursor]);
    const int room = advance + std::max(3, spec.font_px / 6);
    if (advance <= 0 || room > spec.width / 3) return false;
    auto from = cursor + 1;
    while (from < end && blank(text[from])) ++from;
    graphics::LayoutSpec part = spec;
    part.top = top; part.height = kInitialRows * spec.line_height;
    part.left += room; part.width -= room;
    part.indent_chars = 0; part.flush_paragraphs = nullptr; part.starts_in_paragraph = true;
    section = graphics::layout_page(font, std::u32string_view(text).substr(0, end), from, part, true, stop);
    if (!section.error.empty() || section.lines.size() != kInitialRows) return false;
    section.start = section.lines.front().start = cursor;
    graphics::PositionedGlyph initial{text[cursor], cursor, spec.left - px / 40, section.lines.back().baseline, px, advance};
    initial.font_slot = slot;
    section.glyphs.insert(section.glyphs.begin(), initial);
    return true;
}
graphics::Page plan_page_rows(graphics::Font& font, const Chapter& source, std::size_t start,
                              graphics::LayoutSpec spec, bool collect, const std::function<bool()>& stop,
                              const graphics::AuthorFonts* fonts) {
    if (spec.original_epub && !source.author_styles.empty()) {
        const graphics::AuthorFontIo input{fonts};
        return plan_author_content(font, source, start, spec, collect, stop, fonts);
    }
    spec.starts_in_paragraph = source.starts_in_paragraph;
    if (const auto& flush = flush_paragraphs(source); !flush.empty()) spec.flush_paragraphs = &flush;
    const bool breaks_scenes = has_scene_break(source);
    const bool styled = breaks_scenes || !source.toc_breaks.empty() || !source.images.empty() || (source.notes.enabled && !source.notes.bodies.empty()) || std::any_of(source.blocks.begin(), source.blocks.end(),
        [](const TextBlock& block) { return block.kind == BlockKind::Heading; }) ||
        (!source.blocks.empty() && title_role(source, source.blocks.begin()) != TitleRole::None);
    const auto* soft_breaks = spec.txt_reflow && !source.txt_soft_breaks.empty() ? &source.txt_soft_breaks : nullptr;
    if (!styled) return graphics::layout_page(font, source.text, start, spec, collect, stop, nullptr, nullptr, soft_breaks);
    graphics::Page page;
    page.start = page.end = start;
    page.font_px = spec.font_px;
    int top = spec.top;
    const int bottom = spec.top + spec.height;
    std::size_t cursor = start;
    bool opened_chapter = false, opening_group = false, named = false, labelled = false, initial_due = false;
    // Without a chosen title font, the built-in title face is for chapter openings only.
    const std::uint8_t heading_slot = fonts && spec.heading_font != kBuiltinTitleFont ? fonts->heading_slot : 0;
    // Fork: the page as it was before a chapter label, restored when the title below the label does not fit.
    struct BeforeLabel { bool set = false, active = false; std::size_t lines = 0, glyphs = 0; graphics::Page tail; int top = 0; } before_label;
    std::size_t labelled_title = 0;
    const auto title_moved = [&](std::size_t at) {
        if (!before_label.active || at != labelled_title) return;
        page.lines.resize(before_label.lines);
        page.glyphs.resize(before_label.glyphs);
        page.end = before_label.tail.end;
        take_tail(page, before_label.tail, true);
        top = before_label.top;
    };
    while (cursor < source.text.size() && top < bottom) {
        if (stop && stop()) { page.error = "Layout cancelled"; break; }
        const auto block = std::lower_bound(source.blocks.begin(), source.blocks.end(), cursor,
            [](const TextBlock& item, std::size_t offset) { return item.end <= offset; });
        if (block == source.blocks.end()) break;
        cursor = std::max<std::size_t>(cursor, block->begin);
        if (const auto* image = image_at(source, cursor)) {
            const bool image_only = source.blocks.size() == 1 && source.images.size() == 1;
            const int height = image_only ? spec.height : std::min(spec.height / 2, 480);
            const int gap = image_only ? 0 : std::min(16, spec.font_px / 3);
            if (top + height + (top > spec.top ? gap : 0) > bottom && page.end > page.start) break;
            if (top > spec.top) top += gap;
            if (collect) page.images.push_back({image->begin, spec.left, top, spec.width,
                                                 std::min(height, bottom - top), image->resource});
            top += std::min(height, bottom - top) + gap;
            page.end = image->end;
            page.tail_top = -1;
            cursor = readable_offset(source, image->end);
            continue;
        }
        const bool below_label = before_label.set && cursor == labelled_title;
        if (page.end > page.start && cursor <= block->begin + 4 && !below_label && toc_break(source, *block)) break;
        const auto title = title_role(source, block);
        const bool heading = block->kind == BlockKind::Heading || title == TitleRole::Main;
        const bool scene = breaks_scenes && title == TitleRole::None && centred_break(source, *block);
        const bool centered = block->kind == BlockKind::Heading || title != TitleRole::None || scene;
        const bool verse = title == TitleRole::Verse;
        const bool in_verse = verse && block != source.blocks.begin() && title_role(source, std::prev(block)) == TitleRole::Verse;
        const bool verse_goes_on = verse && std::next(block) != source.blocks.end() && title_role(source, std::next(block)) == TitleRole::Verse;
        if (scene) initial_due = false;
        if (initial_due && !centered) {
            initial_due = false;
            graphics::Page section;
            if (latin_paragraph(source.text, *block) &&
                plan_initial(font, source.text, *block, cursor, top, bottom, spec, stop, fonts, section)) {
                page.initial_rows = kInitialRows; page.initial_start = section.start;
                page.lines.insert(page.lines.end(), section.lines.begin(), section.lines.end());
                page.glyphs.insert(page.glyphs.end(), section.glyphs.begin(), section.glyphs.end());
                page.end = section.end;
                page.tail_top = -1;
                top = section.next_top;
                if (section.end >= block->end) { top += spec.paragraph_gap; cursor = readable_offset(source, section.end); }
                else cursor = section.end;
                continue;
            }
        }
        graphics::LayoutSpec part = spec;
        if (heading) {
            part.font_px = std::min(96, std::max(spec.font_px + 2, (spec.font_px * 23 + 10) / 20));
            part.line_height = (spec.line_height * part.font_px + spec.font_px - 1) / spec.font_px;
        }
        if (centered) {
            part.indent_chars = 0;
            part.paragraph_gap = 0;
            part.justify = false;
        }
        const bool opening = centered && !scene && top == spec.top && chapter_opening(source, block, cursor);
        if (opening) { top += chapter_drop(spec); opened_chapter = opening_group = page.opening = true; }
        const bool followed = centered && std::next(block) != source.blocks.end() &&
            (std::next(block)->kind == BlockKind::Heading || title_role(source, std::next(block)) != TitleRole::None);
        const auto parsed = centered && !scene && !verse ? chapter_label(source.text, *block, opening_group) : ChapterLabel{};
        // Fork: book-style openings set "CHƯƠNG 4" small and the name large and light, in the title face.
        enum class Light { None, Label, Name } light = Light::None;
        if (spec.book_opening && opening_group && !scene && !verse) {
            if (parsed.end && !parsed.title && followed) light = Light::Label;
            else if (!named && (heading || labelled)) light = Light::Name;
        }
        const int before = in_verse ? 0 : verse && top > spec.top ? spec.font_px : centered && top > spec.top && !opening ? (light != Light::None ? spec.font_px / 5 : spec.font_px / 2) : 0;
        if (light == Light::Name) {
            const auto length = std::min<std::size_t>(block->end, source.text.size()) - cursor;
            part.font_px = std::min(96, spec.font_px * (length > 90 ? 26 : length > 45 ? 31 : 37) / 20);
            part.line_height = part.font_px * 32 / 25;
        }
        if (top + before + part.line_height > bottom && page.end > page.start) { title_moved(cursor); break; }
        part.top = top + before;
        part.height = bottom - part.top;
        // Fork: a "Chương 1:" label goes on its own smaller line above the chapter name.
        std::size_t section_end = block->end;
        const std::size_t title_start = parsed.title;
        bool label = false;
        if (heading && parsed.title) {
            const auto split = parsed.end;
            if (cursor < split && cursor <= block->begin + 4) {
                section_end = split; label = true;
                if (light != Light::None) light = Light::Label;
                part.font_px = spec.font_px; part.line_height = spec.line_height;
            } else if (cursor >= split && cursor < title_start) cursor = title_start;  // never show the separator
        }
        // Fork: centre heading lines.
        if (light == Light::Label) {
            // A number standing alone is set larger than "CHƯƠNG 4", or it would read as a footnote mark.
            part.font_px = parsed.bare ? spec.font_px * 6 / 5 : std::max(14, spec.font_px * 4 / 5);
            part.line_height = part.font_px * 17 / 10;
        }
        graphics::GlyphStyle title_style{part.font_px, part.line_height, heading && !label && light == Light::None};
        title_style.font_families = light != Light::None && fonts ? fonts->heading_slot :
            scene ? 0 : heading_slot;  // Fork: reader-chosen chapter-title font.
        const graphics::StyledLayout heading_format{light == Light::Label ? 0 : block->begin, 0, graphics::TextAlign::Center,
            [&](std::size_t) { return title_style; }};
        graphics::Page section;
        if (light == Light::Label) {
            // Capitals keep one scalar each, so the copy maps back to the source by a fixed offset.
            std::u32string capitals(source.text, cursor, section_end - cursor);
            for (auto& scalar : capitals) scalar = upper_latin(scalar);
            part.hidden_text = part.bold_text = nullptr;
            section = graphics::layout_page(font, capitals, 0, part, collect, stop, &heading_format, fonts);
            section.start += cursor; section.end += cursor;
            for (auto& line : section.lines) { line.start += cursor; line.end += cursor; }
            for (auto& glyph : section.glyphs) glyph.index += cursor;
        } else section = graphics::layout_page(font, std::u32string_view(source.text).substr(0, section_end),
                                               cursor, part, collect, stop, centered ? &heading_format : nullptr,
                                               centered ? fonts : nullptr, soft_breaks);
        if (!section.error.empty()) { page.error = section.error; break; }
        if (section.end <= cursor) {
            if (page.end == page.start) page.error = "A text line does not fit the page";
            break;
        }
        // Fork: a chapter number on a line of its own stands between two dashes, whatever its form: "4", "IV", "CHƯƠNG 4".
        const auto digit_at = [&](std::size_t at) { return source.text[at] >= U'0' && source.text[at] <= U'9'; };
        const bool year = parsed.bare && parsed.end >= block->begin + 4 && digit_at(parsed.end - 1) && digit_at(parsed.end - 4);  // "1984"
        if (light != Light::None && parsed.end && !year && (light == Light::Label || !parsed.title) && section.lines.size() == 1) {
            auto& glyphs = section.glyphs;
            int dropped = 0;
            while (glyphs.size() > 1 && (title_separator(glyphs.back().scalar) || title_space(glyphs.back().scalar))) {
                dropped += glyphs.back().advance;
                glyphs.pop_back();
            }
            for (auto& glyph : glyphs) glyph.x += dropped / 2;
            if (!glyphs.empty()) {
                const int px = std::min(part.font_px, spec.font_px * 6 / 5), room = px * 11 / 10;
                const int left = glyphs.front().x, right = glyphs.back().x + glyphs.back().advance;
                if (left - room >= spec.left && right + room <= spec.left + spec.width)
                    page.number_dashes = {left, right, glyphs.front().baseline, px, part.font_px};
            }
        }
        const bool complete = section.end == section_end;
        // Fork: more air below the whole title group than between its lines.
        const bool group_end = centered && !scene && !label && !followed;
        const int after = verse ? (verse_goes_on ? 0 : spec.line_height) : scene ? spec.paragraph_gap + spec.font_px / 2 :
            centered ? (group_end ? (opened_chapter ? spec.line_height : spec.font_px * 2 / 3) : spec.font_px / 4)
                     : spec.paragraph_gap;
        if (centered && !scene && page.end > page.start &&
            (!complete || (std::next(block) != source.blocks.end() &&
                           section.next_top + after + spec.line_height > bottom))) { title_moved(cursor); break; }
        if (label) {
            before_label.set = true;
            before_label.active = page.end > page.start;
            before_label.lines = page.lines.size(); before_label.glyphs = page.glyphs.size();
            before_label.tail.end = page.end; before_label.top = top;
            take_tail(before_label.tail, page, true);
            labelled_title = title_start;
        }
        if (heading && !label && light == Light::None) for (auto& glyph : section.glyphs) glyph.bold = true;
        page.lines.insert(page.lines.end(), section.lines.begin(), section.lines.end());
        page.glyphs.insert(page.glyphs.end(), section.glyphs.begin(), section.glyphs.end());
        page.end = section.end;
        take_tail(page, section, !centered);
        top = section.next_top;
        if (!complete) break;
        top += after;
        named = named || light == Light::Name;
        labelled = labelled || light == Light::Label;
        if (group_end && opening_group) { opening_group = false; initial_due = spec.book_opening; }
        cursor = label ? title_start : readable_offset(source, section.end);
    }
    page.next_top = top;
    return page;
}
}

std::string dotted_label(const std::string& title) {
    const auto text = graphics::decode_utf8(title);
    TextBlock block;
    block.begin = 0; block.end = static_cast<std::uint32_t>(text.size());
    const auto label = chapter_label(text, block, true);
    if (!label.title) return title;
    const auto colon = std::find_if(text.begin() + static_cast<std::ptrdiff_t>(label.end), text.begin() + static_cast<std::ptrdiff_t>(label.title),
        [](char32_t c) { return c == U':' || c == 0xff1a; });
    if (colon == text.begin() + static_cast<std::ptrdiff_t>(label.title)) return title;
    std::string dotted;
    for (std::size_t i = 0; i < label.end; ++i) append_utf8(dotted, text[i]);
    dotted += ". ";
    for (std::size_t i = label.title; i < text.size(); ++i) append_utf8(dotted, text[i]);
    return dotted;
}
namespace {
bool images_between(const Chapter& source, std::size_t begin, std::size_t end) {
    for (const auto& image : source.images)
        if (image.begin < end && image.end > begin) return true;
    return false;
}
std::size_t paragraph_end(const Chapter& source, std::size_t offset) {
    std::size_t end = source.text.size();
    const auto block = std::lower_bound(source.blocks.begin(), source.blocks.end(), offset,
        [](const TextBlock& item, std::size_t at) { return item.end <= at; });
    if (block != source.blocks.end() && block->begin <= offset) end = std::min<std::size_t>(end, block->end);
    for (auto i = offset; i < end && i < offset + 4096; ++i)
        if (source.text[i] == U'\n' || source.text[i] == U'\r') return i;
    return end;
}
// Fork (D2): widow/orphan control. Returns the y at which the page should stop instead, or 0.
// Orphan: a paragraph's first line alone at the page bottom moves to the next page.
// Widow: when only a paragraph's last line would start the next page, one more line goes with it.
int widow_orphan_cut(graphics::Font& font, const Chapter& source, const graphics::Page& page,
                     const graphics::LayoutSpec& spec, const std::function<bool()>& stop,
                     const graphics::AuthorFonts* fonts) {
    if (page.tail_top <= spec.top || page.tail_paragraph_end || page.tail_start <= page.start) return 0;
    if (images_between(source, page.start, page.end)) return 0;
    if (page.tail_paragraph_lines == 1 && page.tail_paragraph_start) return page.tail_top;
    if (page.tail_paragraph_lines < 3) return 0;
    const auto finish = paragraph_end(source, page.end);
    if (finish <= page.end) return 0;
    auto one_line = spec;
    one_line.height = page.tail_height;
    const auto next = plan_page_rows(font, source, readable_offset(source, page.end, spec.original_epub),
                                     one_line, false, stop, fonts);
    if (!next.error.empty() || next.end < finish) return 0;
    return page.tail_top;
}
}
namespace {
graphics::Page plan_body(graphics::Font& font, const Chapter& source, std::size_t start,
                         const graphics::LayoutSpec& spec, bool collect, const std::function<bool()>& stop,
                         const graphics::AuthorFonts* fonts) {
    auto page = plan_page_rows(font, source, start, spec, collect, stop, fonts);
    if (page.error.empty() && page.end < source.text.size()) {
        if (const auto cut = widow_orphan_cut(font, source, page, spec, stop, fonts)) {
            auto shorter = spec;
            shorter.height = cut - spec.top;
            auto kept = plan_page_rows(font, source, start, shorter, collect, stop, fonts);
            // The shorter page must end exactly where the moved line began (separators between blocks aside).
            if (kept.error.empty() && kept.end > start && kept.end <= page.tail_start &&
                readable_offset(source, kept.end, spec.original_epub) >= page.tail_start) page = std::move(kept);
        }
    }
    return page;
}
struct NoteGeometry {
    int font_px, line, rule_gap, gap, cap;
    explicit NoteGeometry(const graphics::LayoutSpec& spec) :
        font_px(std::max(16, spec.font_px * 3 / 4)), line(font_px * 27 / 20), rule_gap(font_px), gap(font_px / 3),
        cap(spec.height / 3) {}
};
graphics::Page layout_note(graphics::Font& font, const std::u32string& text, const graphics::LayoutSpec& spec,
                           const NoteGeometry& geometry, int top, int height, bool collect) {
    graphics::LayoutSpec part = spec;
    part.top = top;
    part.height = height;
    part.font_px = geometry.font_px;
    part.line_height = geometry.line;
    part.indent_chars = 0;
    part.paragraph_gap = 0;
    part.txt_reflow = false;
    part.starts_in_paragraph = false;
    part.hidden_text = part.bold_text = nullptr;
    const graphics::StyledLayout italic{0, 0, spec.justify ? graphics::TextAlign::Justify : graphics::TextAlign::Start,
        [&](std::size_t) { return graphics::GlyphStyle{geometry.font_px, geometry.line, false, true}; }};
    return graphics::layout_page(font, text, 0, part, collect, {}, &italic);
}
std::pair<std::size_t, std::size_t> notes_between(const Chapter& source, const ChapterNoteMarks& marks,
                                                  std::size_t begin, std::size_t end) {
    const auto at = [&](std::size_t offset) {
        return static_cast<std::size_t>(std::lower_bound(marks.refs.begin(), marks.refs.end(), offset,
            [&](std::uint32_t link, std::size_t value) { return source.links[link].begin < value; }) - marks.refs.begin());
    };
    return {at(begin), at(end)};
}
/** Height of the note area for references in [begin,end): rule, notes and gaps, at most a third of the page. */
int note_area(graphics::Font& font, const Chapter& source, const ChapterNoteMarks& marks, std::size_t begin,
              std::size_t end, const graphics::LayoutSpec& spec) {
    const auto [first, last] = notes_between(source, marks, begin, end);
    if (first == last) return 0;
    const NoteGeometry geometry(spec);
    // Note heights depend only on the note font, width and alignment: measure each note once.
    auto& cache = const_cast<ChapterNoteMarks&>(marks);
    const auto key = (std::uint64_t{static_cast<std::uint32_t>(geometry.font_px)} << 40) ^
        (std::uint64_t{static_cast<std::uint32_t>(spec.width)} << 20) ^
        (std::uint64_t{static_cast<std::uint32_t>(geometry.cap)} << 1) ^ (spec.justify ? 1U : 0U);
    if (cache.height_key != key || cache.heights.size() != marks.texts.size()) {
        cache.heights.assign(marks.texts.size(), 0);
        cache.height_key = key;
    }
    int total = geometry.rule_gap;
    for (auto i = first; i < last && total < geometry.cap; ++i) {
        if (!cache.heights[i]) {
            const auto note = layout_note(font, marks.texts[i], spec, geometry, 0, geometry.cap, false);
            if (!note.error.empty()) return 0;
            cache.heights[i] = std::max(1, note.next_top);
        }
        total += cache.heights[i] + geometry.gap;
    }
    return std::min(total, geometry.cap);
}
void place_notes(graphics::Font& font, const Chapter& source, const ChapterNoteMarks& marks, graphics::Page& page,
                 const graphics::LayoutSpec& spec, int area) {
    const auto [first, last] = notes_between(source, marks, page.start, page.end);
    const NoteGeometry geometry(spec);
    const int bottom = spec.top + spec.height;
    int y = bottom - area;
    page.note_rule = y + geometry.rule_gap / 2;
    y += geometry.rule_gap;
    for (auto i = first; i < last && y + geometry.line <= bottom; ++i) {
        graphics::Page::Note box;
        box.top = y;
        box.link = marks.refs[i];
        auto note = layout_note(font, marks.texts[i], spec, geometry, y, bottom - y, true);
        if (note.end < marks.texts[i].size()) {
            // Cut: keep one line for the "tap to read on" label.
            note = bottom - y >= 2 * geometry.line ?
                layout_note(font, marks.texts[i], spec, geometry, y, bottom - y - geometry.line, true) : graphics::Page{};
            box.label_top = note.lines.empty() ? y : note.next_top;
            box.label_px = geometry.font_px;
            box.bottom = box.label_top + geometry.line;
        } else {
            box.bottom = note.next_top;
        }
        page.note_glyphs.insert(page.note_glyphs.end(), note.glyphs.begin(), note.glyphs.end());
        page.notes.push_back(box);
        y = box.bottom + geometry.gap;
        if (box.label_top >= 0) break;
    }
}
}
graphics::Page plan_content(graphics::Font& font, const Chapter& source, std::size_t start,
                            const graphics::LayoutSpec& requested, bool collect, const std::function<bool()>& stop,
                            const graphics::AuthorFonts* fonts) {
    const auto& marks = chapter_notes(source, requested.page_notes);
    auto spec = requested;
    if (!marks.hidden.empty()) spec.hidden_text = &marks.hidden;
    if (!marks.bold.empty()) spec.bold_text = &marks.bold;
    start = readable_offset(source, start, spec.original_epub);
    auto page = plan_body(font, source, start, spec, collect, stop, fonts);
    auto body_spec = spec;
    if (page.error.empty() && !marks.refs.empty()) {
        if (const int area = note_area(font, source, marks, page.start, page.end, spec)) {
            const auto shrink = [&](int reserve, graphics::Page& out) {
                auto shorter = spec;
                shorter.height -= reserve;
                out = plan_body(font, source, start, shorter, collect, stop, fonts);
                return out.error.empty() && out.end > start;
            };
            graphics::Page again;
            if (shrink(area, again)) {
                int final_area = note_area(font, source, marks, again.start, again.end, spec);
                const NoteGeometry geometry(spec);
                const int minimal = geometry.rule_gap + 2 * geometry.line;
                graphics::Page candidate;
                if (!final_area && minimal < area && shrink(minimal, candidate)) {
                    // A long note pushed its own reference off the page: keep one cut line of it instead.
                    if (const int cut = note_area(font, source, marks, candidate.start, candidate.end, spec)) {
                        again = std::move(candidate);
                        final_area = std::min(minimal, cut);
                    }
                }
                if (!final_area) {
                    // The reference only fits with no room for its note: it moves on, and the text fills
                    // the page down to the line before it instead of leaving the note area blank.
                    const int step = std::max(1, spec.line_height / 2);
                    for (int reserve = std::min(area, minimal) - step; reserve > 0; reserve -= step) {
                        if (!shrink(reserve, candidate) || note_area(font, source, marks, candidate.start, candidate.end, spec))
                            break;
                        again = std::move(candidate);
                    }
                }
                page = std::move(again);
                body_spec.height = spec.height - final_area;
                if (collect && final_area) place_notes(font, source, marks, page, spec, final_area);
            }
        }
    }
    if (spec.original_epub) page.weight_adjustment = spec.original_weight_adjustment;
    if (collect && page.error.empty() && readable_offset(source, page.end, spec.original_epub) < source.text.size())
        spread_bottom_slack(page, body_spec);
    return page;
}
namespace {
// Fork: the reader's chapter-title font. File bytes are read once into PSRAM and shared by every face.
struct HeadingFontSource {
    std::mutex mutex;
    std::string path, previous_path;
    std::shared_ptr<const std::vector<unsigned char>> bytes, previous_bytes;  // previous: cheap preview toggling
    bool failed = false;
};
HeadingFontSource& heading_font_source() { static HeadingFontSource source; return source; }
constexpr std::size_t kHeadingFontLimit = 4U * 1024 * 1024;
void attach_heading_face(graphics::AuthorFonts& fonts) {
    auto& source = heading_font_source();
    std::string path;
    std::shared_ptr<const std::vector<unsigned char>> bytes;
    {
        std::lock_guard<std::mutex> lock(source.mutex);
        if (source.failed) { fonts.heading_key = source.path; return; }
        path = source.path; bytes = source.bytes;
    }
    fonts.heading_key = path;
    if (path.empty() || fonts.faces.size() >= 15) return;
    const unsigned char* data = nullptr;
    std::size_t size = 0;
    if (path == kBuiltinHeadingFont) data = builtin_serif_font(size);
    else if (path == kBuiltinTitleFont) data = builtin_title_font(size);
    else if (is_bundled_reading_font(path)) data = bundled_reading_font(size);
    else {
        if (!bytes) {
            struct stat info{};
            bool okay = ::stat(path.c_str(), &info) == 0 && info.st_size > 0 &&
                static_cast<std::size_t>(info.st_size) <= kHeadingFontLimit &&
                chapter_memory_available(static_cast<std::size_t>(info.st_size) + 512U * 1024);
            std::shared_ptr<std::vector<unsigned char>> loaded;
            if (okay) {
                loaded = std::make_shared<std::vector<unsigned char>>();
                FILE* file = std::fopen(path.c_str(), "rb");
                okay = file != nullptr;
                if (okay) {
                    loaded->resize(static_cast<std::size_t>(info.st_size));
                    okay = std::fread(loaded->data(), 1, loaded->size(), file) == loaded->size();
                    std::fclose(file);
                }
            }
            std::lock_guard<std::mutex> lock(source.mutex);
            if (source.path != path) return;
            if (!okay) { source.failed = true; return; }
            source.bytes = bytes = std::move(loaded);
        }
        data = bytes->data(); size = bytes->size();
    }
    if (!data || !size) return;
    auto face = std::unique_ptr<graphics::Font>(new (std::nothrow) graphics::Font(48U * 1024, 256));
    if (!face || !face->open_memory(data, size)) return;
    fonts.faces.push_back(std::move(face));
    fonts.heading_slot = static_cast<std::uint8_t>(fonts.faces.size());
    fonts.keep = bytes;
}
graphics::AuthorFonts prepare_author_faces(const FileStore& store, EpubDocument& document, const Chapter& chapter,
    bool& stable, const std::function<bool()>& stop, PaginationFontCache* pagination_cache);
graphics::AuthorFonts prepare_embedded_fonts_with_cache(const FileStore& store, EpubDocument& document, const Chapter& chapter,
    bool& stable, const std::function<bool()>& stop, PaginationFontCache* pagination_cache) {
    auto fonts = prepare_author_faces(store, document, chapter, stable, stop, pagination_cache);
    attach_heading_face(fonts);
    return fonts;
}
graphics::AuthorFonts prepare_author_faces(const FileStore& store, EpubDocument& document, const Chapter& chapter,
    bool& stable, const std::function<bool()>& stop, PaginationFontCache* pagination_cache) {
    stable = true;
    // Fork (B3): every chapter load prepares its fonts here; footnote files are read at the same point.
    prepare_page_notes(document, chapter, stop);
    if (chapter.author_fonts.empty()) return {};
    const StageTimer timer{"epub_font_prepare", 0};
    unsigned used = 0;
    for (const auto& run : chapter.runs) {
        const auto& style = chapter.style(run.style);
        if (style.hidden || style.display == document::css::Display::None || run.element_reference) continue;
        for (auto families = style.font_families; families; families >>= 4) used |= 1U << (families & 15);
    }
    if (!used) return {};
    if (!chapter_memory_available(128U * 1024)) { stable = false; return {}; }
    using BlockChecksums = CacheReader::BlockChecksums;
    struct Input {
        using Window = std::array<char, BlockChecksums::block_bytes>;
        explicit Input(const FileStore& file_store, bool verify_blocks)
            : store(file_store), window(verify_blocks ? new (std::nothrow) Window : nullptr) {}

        bool read(const std::string& name, std::size_t size, std::size_t face_slot, const BlockChecksums* checksums,
                  std::size_t offset, char* bytes, std::size_t count) {
            if (slot != face_slot) {
                slot = face_slot;
                reader.reset();
                window_block.reset();
            }
            const auto open = [&] {
                if (reader) return true;
                if (store.open_cache(name, size, reader) == StoreStatus::Ok && reader->size() == size) return true;
                reader.reset();
                return false;
            };
            if (!checksums) return open() && reader->read_at(offset, bytes, count);
            if (offset > size || count > size - offset) return false;
            while (count) {
                const auto index = offset / BlockChecksums::block_bytes;
                const auto within = offset % BlockChecksums::block_bytes;
                if (window_block != index) {
                    window_block.reset();
                    if (!open() || !reader->read_verified_block(index, window->data(), *checksums)) return false;
                    window_block = index;
                }
                const auto length = std::min(count, BlockChecksums::block_bytes - within);
                std::memcpy(bytes, window->data() + within, length);
                offset += length;
                bytes += length;
                count -= length;
            }
            return true;
        }

        FileStore store;
        std::unique_ptr<CacheReader> reader;
        std::unique_ptr<Window> window;
        std::optional<std::size_t> window_block;
        std::size_t slot = 0;
        bool failed = false;
    };
    auto source = std::make_shared<Input>(store, pagination_cache != nullptr);
    const bool use_block_checksums = pagination_cache && source->window;
    graphics::AuthorFonts fonts;
    fonts.faces.resize(chapter.author_fonts.size());
    fonts.close_input = [source] { source->reader.reset(); };
    unsigned loaded = 0, hits = 0, bytes = 0;
    for (std::size_t i = 0; i < fonts.faces.size(); ++i) {
        if (!(used & (1U << (i + 1)))) continue;
        if (stop && stop()) return {};
        const auto& font = chapter.author_fonts[i];
        const auto name = "epub-fonts-v1/" + document.metadata().book_id + "-" + md5_hex(font.resource);
        auto& reader = source->reader;
        reader.reset();
        BlockChecksums verified_blocks;
        std::shared_ptr<const BlockChecksums> checksums;
        if (use_block_checksums) {
            const auto& entries = pagination_cache->entries;
            const auto found = std::find_if(entries.begin(), entries.end(), [&](const auto& entry) {
                return entry.checksums && entry.font.bytes == font.bytes && entry.font.crc32 == font.crc32 &&
                    entry.font.resource == font.resource;
            });
            if (found != entries.end()) checksums = found->checksums;
        }
        if (store.open_cache(name, font.bytes, reader) == StoreStatus::Ok &&
            reader->size() == font.bytes && (checksums || reader->matches_crc32(font.crc32, stop,
                use_block_checksums ? &verified_blocks : nullptr))) {
            ++hits;
        } else {
            reader.reset();
            std::unique_ptr<CacheWriter> writer;
            if ((stop && stop()) || store.begin_cache(name, font.bytes, writer) != StoreStatus::Ok ||
                !document.read_font(font, [&](std::size_t offset, std::string_view data) {
                    return writer->write(offset, data);
                }, stop) || !writer->commit(font.bytes) ||
                store.open_cache(name, font.bytes, reader) != StoreStatus::Ok || reader->size() != font.bytes) {
                stable = false;
                continue;
            }
            if (use_block_checksums && !checksums && !reader->matches_crc32(font.crc32, stop, &verified_blocks)) {
                stable = false;
                continue;
            }
        }
        if (verified_blocks.valid()) {
            checksums = std::make_shared<const BlockChecksums>(std::move(verified_blocks));
            auto& entries = pagination_cache->entries;
            for (std::size_t n = 0; n < entries.size(); ++n) {
                const auto index = (pagination_cache->next_entry + n) % entries.size();
                if (entries[index].checksums.use_count() > 1) continue;
                entries[index] = {font, checksums};
                pagination_cache->next_entry = (index + 1) % entries.size();
                break;
            }
        }
        auto face = std::unique_ptr<graphics::Font>(new (std::nothrow) graphics::Font(64U * 1024, 512));
        source->slot = i;
        source->window_block.reset();
        source->failed = false;
        if (!face || !face->open_stream(font.bytes, [source, i, name, size = font.bytes, checksums, pagination_cache]
            (std::size_t offset, char* data, std::size_t count) {
                const auto read = source->read(name, size, i, checksums.get(), offset, data, count);
                source->failed |= !read;
                if (!read && pagination_cache) pagination_cache->read_failed = true;
                return read;
            })) {
            stable &= face && !source->failed && face->error().find("memory") == std::string::npos &&
                      face->error().find("allocate") == std::string::npos && face->error().find("initialization") == std::string::npos;
            continue;
        }
        fonts.faces[i] = std::move(face);
        ++loaded;
        bytes += font.bytes;
    }
#if defined(ESP_PLATFORM) && defined(CONFIG_PICO_PAGE_DIAGNOSTIC_CONSOLE)
    ESP_LOGI("epub_font", "used_mask=%u loaded=%u cache_hits=%u bytes=%u stable=%d psram_free=%u psram_largest=%u psram_min=%u internal_min=%u stack_free=%u",
        used, loaded, hits, bytes, stable, static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)),
        static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM)),
        static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM)),
        static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
        static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
#else
    static_cast<void>(loaded); static_cast<void>(hits); static_cast<void>(bytes);
#endif
    fonts.release_io();
    return fonts;
}
}

void refresh_heading_face(graphics::AuthorFonts& fonts) {
    if (fonts.heading_slot && fonts.heading_slot == fonts.faces.size()) fonts.faces.pop_back();
    fonts.heading_slot = 0; fonts.keep.reset(); fonts.heading_key.clear();
    attach_heading_face(fonts);
}
const std::string& current_heading_font() {
    static thread_local std::string copy;
    auto& source = heading_font_source();
    std::lock_guard<std::mutex> lock(source.mutex);
    copy = source.path;
    return copy;
}
void set_heading_font(const std::string& path) {
    auto& source = heading_font_source();
    std::lock_guard<std::mutex> lock(source.mutex);
    if (source.path == path) return;
    std::swap(source.previous_path, source.path); std::swap(source.previous_bytes, source.bytes);
    if (source.path != path) { source.path = path; source.bytes.reset(); }
    source.failed = false;
}
graphics::AuthorFonts prepare_embedded_fonts(const FileStore& store, EpubDocument& document, const Chapter& chapter,
    bool& stable, const std::function<bool()>& stop) {
    return prepare_embedded_fonts_with_cache(store, document, chapter, stable, stop, nullptr);
}

ContentJob::ContentJob(Request value) : request(std::move(value)) {}
ContentJob::~ContentJob() { cancel(); wait(); }
#ifdef ESP_PLATFORM
ContentJob::StartFailure ContentJob::prepare_worker() {
    if (content_requests) return StartFailure::None;
    auto queue = xQueueCreate(1, sizeof(ContentJob*));
    if (!queue) return StartFailure::InternalMemory;
    const auto created = xTaskCreate([](void* opaque) {
        const auto requests = static_cast<QueueHandle_t>(opaque);
        for (;;) {
            ContentJob* job = nullptr;
            if (xQueueReceive(requests, &job, portMAX_DELAY) != pdTRUE) continue;
            job->run();
            job->done_.store(true, std::memory_order_release);
        }
    }, "content_worker", content_stack_bytes, queue, 1, nullptr);
    if (created != pdPASS) {
        vQueueDelete(queue);
        return heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) < content_stack_bytes
            ? StartFailure::InternalMemory : StartFailure::TaskCreate;
    }
    content_requests = queue;
    return StartFailure::None;
}
#endif
bool ContentJob::start() {
    if (started_) return false;
#ifdef CONFIG_PICO_PAGE_LEGACY_PERF_LOG
    ESP_LOGI("reader_perf", "content_request job=%p kind=%u generation=%llu chapter=%u part=%u target=%u prefetch=%d",
        static_cast<void*>(this), static_cast<unsigned>(request.kind), static_cast<unsigned long long>(request.generation),
        static_cast<unsigned>(request.chapter), request.part, static_cast<unsigned>(request.target), request.chapter_prefetch);
#endif
    PP_DIAGNOSTIC(
        measurement_ = diagnostics::begin(diagnostics::Kind::Content,
            {request.diagnostic_session, request.diagnostic_layout, 0, request.generation,
             static_cast<std::uint32_t>(request.kind)});
        struct StartGuard {
            ContentJob& job;
            ~StartGuard() {
                if (!job.started_) diagnostics::end(job.measurement_, diagnostics::Outcome::Failure);
            }
        } guard{*this};
    )
    start_failure_ = StartFailure::None;
#ifdef ESP_PLATFORM
    const auto required_internal = 32U * 1024 + (content_requests ? 0 : content_stack_bytes);
    if ((request.kind == Kind::Pagination || request.kind == Kind::FontIdentity || request.kind == Kind::LibraryCovers ||
         request.kind == Kind::PageCacheRead || request.kind == Kind::PageCacheWrite || request.kind == Kind::ContentCacheWrite ||
         request.kind == Kind::SleepCover || request.kind == Kind::LockScreen || request.kind == Kind::LockScreenPreview ||
         request.kind == Kind::LibraryScan || request.kind == Kind::ReadingStatistics || dictionary_kind(request.kind) || request.chapter_prefetch) &&
        heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) < required_internal) {
        start_failure_ = StartFailure::InternalMemory;
        return false;
    }
    start_failure_ = prepare_worker();
    if (start_failure_ == StartFailure::None) {
        auto* job = this;
        started_ = xQueueSend(content_requests, &job, 0) == pdTRUE;
        if (!started_) start_failure_ = StartFailure::TaskCreate;
    }
    if (!started_) {
        log_worker_memory("create_failed", request.kind);
    }
#else
    if (failed_starts && request.kind == failed_kind) {
        --failed_starts; start_failure_ = injected_failure; return false;
    }
    try {
        const auto delay = request.kind == delayed_kind ? injected_delay : std::chrono::milliseconds{};
        thread_ = std::thread([this, delay] {
            const auto until = std::chrono::steady_clock::now() + delay;
            while (!checkpoint() && std::chrono::steady_clock::now() < until)
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            run(); done_.store(true, std::memory_order_release);
        });
    } catch (const std::system_error&) {
        start_failure_ = StartFailure::TaskCreate; return false;
    }
    started_ = true;
#endif
    return started_;
}
void ContentJob::wait() {
    if (!started_) return;
#ifdef ESP_PLATFORM
    while (!done()) vTaskDelay(1);
#else
    if (thread_.joinable()) thread_.join();
#endif
}
#if defined(CONFIG_PICO_PAGE_PERF_METRICS) || defined(CONFIG_PICO_PAGE_LEGACY_PERF_LOG)
diagnostics::Outcome ContentJob::measurement_outcome() const {
    using diagnostics::Outcome;
    if (request.kind == Kind::ContentCacheWrite ||
        (request.statistics && request.statistics->kind == StatisticsWork::Kind::Commit)) {
        const auto status = request.statistics ? request.statistics->status : result.cache_status;
        if (status == StoreStatus::Cancelled) return Outcome::Cancelled;
        return status == StoreStatus::Ok ? Outcome::Success : Outcome::Failure;
    }
    if (cancellation_requested()) return Outcome::Cancelled;
    if (!result.error.empty() || !result.failed_images.empty() ||
        (request.kind == Kind::SaveProgress && result.progress.status != StoreStatus::Ok) ||
        (request.kind == Kind::SaveBookmarks && result.bookmark_status != StoreStatus::Ok) ||
        (request.statistics && request.statistics->status != StoreStatus::Ok) ||
        (request.kind == Kind::ClearCache && result.cache_status != StoreStatus::Ok)) return Outcome::Failure;
    if (request.kind == Kind::LibraryCovers && result.failure_kind == ContentFailureKind::NoCover) return Outcome::NoCover;
    return Outcome::Success;
}
#endif
#ifdef CONFIG_PICO_PAGE_PERF_METRICS
void ContentJob::run() {
    execute();
    diagnostics::end(measurement_, measurement_outcome());
}
void ContentJob::execute() {
#else
void ContentJob::run() {
#endif
#ifdef CONFIG_PICO_PAGE_LEGACY_PERF_LOG
    struct WorkerMeasurement {
        ContentJob& job;
        std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();
        ~WorkerMeasurement() {
            const auto us = std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - started).count();
            const auto outcome = job.measurement_outcome();
            ESP_LOGI("reader_perf", "stage=content_worker us=%lld min_us=0 job=%p kind=%u generation=%llu outcome=%s chapter=%u part=%u scalars=%u retained_hit=%d cache_committed=%d",
                static_cast<long long>(us), static_cast<void*>(&job), static_cast<unsigned>(job.request.kind),
                static_cast<unsigned long long>(job.request.generation),
                outcome == diagnostics::Outcome::Cancelled ? "cancelled" : outcome == diagnostics::Outcome::Failure ? "failed" : "complete",
                static_cast<unsigned>(job.result.chapter_index), job.result.chapter.part,
                static_cast<unsigned>(job.result.chapter.text.size()), job.result.retained_cache_hit, job.result.cache_finished);
        }
    } measurement{*this};
#endif
    const auto& chapter_session = request.chapter_session;
    const bool borrowed_epub = request.kind == Kind::Chapter && request.chapter_prefetch && chapter_session &&
        chapter_session->path == request.path && chapter_session->document.has_open_epub() &&
        chapter_session->document.metadata().book_id == request.identity.book_id &&
        chapter_session->document.metadata().partial_md5 == request.identity.partial_md5;
    struct FinishChapterSession {
        ContentJob& job;
        bool borrowed_epub;
        ~FinishChapterSession() {
            if (!job.request.chapter_session) return;
            const bool cancelled = job.cancelled_.load(std::memory_order_relaxed);
            if (cancelled && job.request.chapter_prefetch && job.result.error.empty())
                job.result.error = kChapterCancelled;
            auto& document = job.request.chapter_session->document;
            if (borrowed_epub && cancelled && job.result.error == kChapterCancelled)
                document.discard_cancelled_chapter();
            else if (!job.result.error.empty() || cancelled)
                document.close();
            job.result.chapter_stream_bytes = document.metadata().book_id.empty() ? 0 : document.retained_bytes();
        }
    } finish{*this, borrowed_epub};
    result.offset = request.offset;
    const auto stop = [this] { return checkpoint(); };
    if (request.kind == Kind::LibraryScan) {
        auto& work = *request.library_scan;
        FileStore store(request.root);
        work.settings = store.load_settings().settings;
        if (stop()) return;
        if (work.reuse_listing)
            work.history = app_detail::load_library_history(store, work.settings);
        else
        {
            work.listing = app_detail::scan_library_directory(store, request.root, work.settings,
                request.relative_path, work.resume, stop);
            filter_library_listing(store, request.root, work.settings.language, work.filter, work.listing, stop);
        }
        return;
    }
    if (request.kind == Kind::ReadingStatistics) {
        request.statistics->run(FileStore(request.root), stop);
        return;
    }
    if (request.kind == Kind::StorageScan || request.kind == Kind::ClearCache) {
        FileStore store(request.root);
        if (request.kind == Kind::ClearCache) {
            const StageTimer timer{"cache_clear"};
            result.cache_status = store.clear_cache(stop);
        }
        if (!stop()) {
            const StageTimer timer{"storage_scan"};
            result.storage = store.storage_usage(stop);
        }
        return;
    }
    if (request.kind == Kind::ContentCacheWrite) {
        result.cache_status = request.content_cache ? save_content_cache(FileStore(request.root), *request.content_cache, stop)
                                                    : StoreStatus::Invalid;
        result.cache_finished = result.cache_status == StoreStatus::Ok;
        return;
    }
    if (request.kind == Kind::SaveProgress) {
        const StageTimer timer{"progress_commit", 0};
        FileStore store(request.root);
        if (request.record) result.progress = store.save_progress(request.relative_path, *request.record, request.progress_save_policy);
        if (request.save_last_book && result.progress.status == StoreStatus::Ok)
            result.last_book_saved = store.save_last_book(request.relative_path, result.error) == StoreStatus::Ok;
        return;
    }
    if (request.kind == Kind::SaveBookmarks) {
        const StageTimer timer{"bookmark_commit"};
        FileStore store(request.root);
        if (!request.bookmark_base) { result.bookmark_status = StoreStatus::Invalid; return; }
        result.bookmark_status = store.save_bookmarks(request.relative_path, request.identity.book_id, request.content_revision,
                                                      *request.bookmark_base, request.bookmarks, request.bookmark_next, result.bookmarks);
        if (result.bookmark_status == StoreStatus::ExternalChange)
            result.bookmarks = store.load_bookmarks(request.relative_path, request.identity.book_id, request.content_revision);
        return;
    }
    if (dictionary_kind(request.kind)) { read_dictionary(); return; }
    if (stop()) {
        result.failure_kind = ContentFailureKind::Cancelled;
        if (request.kind == Kind::Chapter) result.error = kChapterCancelled;
        return;
    }
    if (request.kind == Kind::PageCacheRead || request.kind == Kind::PageCacheWrite) {
        FileStore store(request.root);
        const bool reading = request.kind == Kind::PageCacheRead;
        if (reading) {
            result.page_cache = read_page_cache(store, request.cache_name, request.cache_header, request.page_linear, stop);
            result.cache_finished = !stop();
        } else {
            result.cache_finished = request.page_cache && write_page_cache(store, request.cache_name, request.cache_header,
                request.page_cache->pages, request.page_cache->counted, stop);
            if (!result.cache_finished) {
                if (stop()) result.failure_kind = ContentFailureKind::Cancelled;
                else result.error = "Page index cache write failed";
            }
        }
#if defined(ESP_PLATFORM) && defined(CONFIG_PICO_PAGE_DIAGNOSTIC_CONSOLE)
        ESP_LOGI("page_index_cache", "read=%d hit=%d write=%d original=%d", reading,
            result.page_cache.has_value(), !reading && result.cache_finished, request.cache_name.rfind("pages-original/", 0) == 0);
#endif
        return;
    }
    if (request.kind == ContentJob::Kind::FontIdentity) {
        if (!request.cache_name.empty()) {
            std::unique_ptr<CacheReader> reader;
            std::array<char, sizeof(kPageIndexSignature) - 1> signature;
            result.page_index_candidate =
                FileStore(request.root).open_cache(request.cache_name, 2 * kPageIndexBytes, reader) == StoreStatus::Ok &&
                reader->read(signature.data(), signature.size()) &&
                std::memcmp(signature.data(), kPageIndexSignature, signature.size()) == 0;
        }
        if (request.font_scan && request.font_scan->step(64U * 1024, stop)) {
            result.font_identity = request.font_scan->digest();
            if (result.font_identity.empty()) result.error = "Font identity read failed";
        } else if (stop()) {
            result.failure_kind = ContentFailureKind::Cancelled;
        }
        return;
    }
    if (request.kind == Kind::MapUpload || request.kind == Kind::MapDownload) { map_position(); return; }
    if (request.kind == Kind::SleepCover) { prepare_cover(); return; }
    if (request.kind == Kind::LockScreenList || request.kind == Kind::LockScreen || request.kind == Kind::LockScreenPreview) { prepare_lock_screen(); return; }
    if (request.kind == Kind::LibraryCovers) { library_covers(); return; }
    if (request.kind == Kind::Chapter) {
        load_chapter();
        return;
    }
    if (request.kind == Kind::Open || request.kind == Kind::Inspect) { open_book(); return; }
    if (request.kind == Kind::Image || request.kind == Kind::ImageViewer) { render_image(); return; }
    const auto session = request.session ? request.session : std::make_shared<PaginationSession>();
    const auto& identity = request.pagination_identity ? *request.pagination_identity : request.identity;
    auto& document = session->document;
    auto& font = session->font;
    auto& source = session->chapter;
    if (session->path != request.path || (session->opened && document.metadata().book_id != identity.book_id)) {
        release(source);
        session->author_fonts.clear();
        session->font_cache = {};
        session->opened = session->loaded = false; session->path = request.path;
    }
    if (session->font_path != request.font) { session->font_opened = false; session->font_path = request.font; }
    if (!session->opened) {
        session->opened = document.open_verified(request.path, identity, result.error, stop, request.book_index);
        if (!session->opened) {
            if (stop()) result.error.clear();
            return;
        }
        if (request.layout.original_epub) document.enable_pagination_style_cache();
    }
    if (stop()) return;
    if (!session->font_opened) {
        session->font_opened = open_reading_font(font, request.font);
        if (!session->font_opened) { result.error = font.error(); return; }
        session->metrics_cached = session->allow_metric_cache && font.cache_horizontal_metrics(chapter_memory_available, stop);
    }
    if (stop()) return;
    if (!font.valid()) { result.error = "Font glyph metrics failed"; return; }
    const auto retry_font_read = [&] {
        const auto part = std::make_pair(request.chapter, request.part);
        const bool retried = session->font_cache.retried_part == part;
        const bool cancelled = stop();
        session->author_fonts.clear();
        session->font_cache = {};
        if (retried || !cancelled) session->font_cache.retried_part = part;
        session->loaded = false;
        result.starts.clear();
        result.offset = request.offset;
        if (retried && !cancelled) result.error = "Embedded fonts temporarily unavailable for page counting";
    };
    if (!session->loaded || session->chapter_index != request.chapter || session->part != request.part) {
        release(source);
        session->author_fonts.clear();
        session->loaded = false;
        ContentCacheEntry loaded;
        if (!load_content(FileStore(request.root), document, request.chapter, source, result.error,
                          request.layout.original_epub ? ChapterLoad::OriginalLayout : ChapterLoad::Layout, request.part, stop,
                          request.layout.original_epub ? &loaded : nullptr)) {
            if (result.error == kChapterCancelled) result.error.clear();
            else result.chapter_unreadable = true;
            return;
        }
        session->chapter_from_cache = loaded.from_disk;
        loaded = {};
        if (source.author_style_fallback) {
            result.pagination_style_unavailable = true;
            result.error = "Original layout unavailable for page counting";
            return;
        }
        session->author_fonts = prepare_embedded_fonts_with_cache(FileStore(request.root), document, source,
            result.author_fonts_stable, stop, &session->font_cache);
        if (session->font_cache.read_failed) { retry_font_read(); return; }
        if (stop()) return;
        if (!result.author_fonts_stable) { result.error = "Embedded fonts temporarily unavailable for page counting"; return; }
        session->loaded = true; session->chapter_index = request.chapter; session->part = request.part;
    }
    // Fork: a kept session may still hold the previous chapter-title font.
    if (session->author_fonts.heading_key != request.layout.heading_font) refresh_heading_face(session->author_fonts);
    while (!stop()) {
        const auto start = readable_offset(source, result.offset, request.layout.original_epub);
        if (start >= source.text.size()) {
            session->font_cache.retried_part.reset();
            result.part_done = true; result.last_part = source.last_part;
            if (request.cache_counted_chapter && request.layout.original_epub && !session->chapter_from_cache)
                result.content_cache = prepare_counted_chapter_cache(document, request.chapter, source, stop);
            return;
        }
        const auto page = plan_content(font, source, start, request.layout, false, stop, &session->author_fonts);
        if (session->font_cache.read_failed) { retry_font_read(); return; }
        if (page.error == "Layout cancelled") return;
        if (!page.error.empty() || page.end <= page.start) {
            result.error = page.error.empty() ? "Pagination made no progress" : page.error; return;
        }
        result.starts.push_back(static_cast<std::uint32_t>(page.start));
        result.offset = page.end;
        if (result.starts.size() >= 8) return;
#ifdef ESP_PLATFORM
        vTaskDelay(1);
#endif
        if (checkpoint()) return;
    }
}
std::string image_cache_key(const std::string& book_id, const std::string& resource, const graphics::LayoutSpec& spec) {
    return "images/gray-v1/" + book_id + "/" + md5_hex(resource + ":" + std::to_string(spec.left) + ":" +
        std::to_string(spec.top) + ":" + std::to_string(spec.width) + ":" + std::to_string(spec.height));
}
std::string page_image_cache_key(const std::string& book_id, const graphics::Page& page, const graphics::LayoutSpec& spec) {
    if (page.images.size() != 1 || page.images.front().resource.empty()) return {};
    const auto& box = page.images.front();
    if (spec.original_epub) {
        return "images/author-gray-v1/" + book_id + "/" + md5_hex(box.resource + ":" + std::to_string(box.x) + ":" +
            std::to_string(box.y) + ":" + std::to_string(box.width) + ":" + std::to_string(box.height));
    }
    return page.glyphs.empty() && box.height == spec.height ? image_cache_key(book_id, box.resource, spec) : std::string{};
}
bool read_body_image_cache(CacheReader& reader, graphics::Canvas& image, const std::function<bool()>& stop) {
    const auto size = image.pixels().size();
    if (image.width() != 684 || image.height() != 1216 || reader.size() != size + 32) return false;
    Md5Digest digest;
    for (std::size_t at = 0; at < size;) {
        const auto count = std::min<std::size_t>(16 * 1024, size - at);
        auto* bytes = reinterpret_cast<char*>(image.data() + at);
        if ((stop && stop()) || !reader.read(bytes, count) || !digest.update({bytes, count})) return false;
        at += count;
    }
    std::array<char, 32> expected;
    return (!stop || !stop()) && reader.read(expected.data(), expected.size()) &&
           digest.finish() == std::string_view(expected.data(), expected.size()) && (!stop || !stop());
}

bool write_body_image_cache(const FileStore& store, const std::string& name, const graphics::Canvas& image,
                            const std::function<bool()>& stop) {
    if (image.width() != 684 || image.height() != 1216 || (stop && stop())) return false;
    const auto size = image.pixels().size();
    std::unique_ptr<CacheWriter> writer;
    if (store.begin_cache(name, size + 32, writer) != StoreStatus::Ok) return false;
    Md5Digest digest;
    for (std::size_t at = 0; at < size;) {
        const auto count = std::min<std::size_t>(16 * 1024, size - at);
        const std::string_view bytes(reinterpret_cast<const char*>(image.data() + at), count);
        if ((stop && stop()) || !digest.update(bytes) || !writer->write(at, bytes)) return false;
        at += count;
    }
    const auto checksum = digest.finish();
    if (checksum.size() != 32 || (stop && stop()) || !writer->write(size, checksum)) return false;
    const StageTimer commit_timer{"image_cache_commit", 0};
    return (!stop || !stop()) && writer->commit(size + checksum.size());
}

void ContentJob::render_image() {
    const StageTimer timer{"image_worker", 0};
    const auto stop = [this] { return cancelled_.load(std::memory_order_relaxed); };
    if (stop()) return;
    FileStore store(request.root);
    const bool cacheable = request.kind == Kind::Image && !request.cache_name.empty();
    constexpr std::size_t size = 684U * 1216U / 2;
    if (cacheable && request.warm_image_only) {
        std::unique_ptr<CacheReader> reader;
        if (store.open_cache(request.cache_name, size + 32, reader) == StoreStatus::Ok && reader->size() == size + 32) return;
    } else if (cacheable) {
        const StageTimer cache_timer{"image_cache_read", 0};
#ifdef ESP_PLATFORM
        if (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < size + 256U * 1024 ||
            heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) < size) {
            result.error = "Image preparation memory unavailable"; return;
        }
#endif
        std::unique_ptr<CacheReader> reader;
        if (store.open_cache(request.cache_name, size + 32, reader) == StoreStatus::Ok && reader->size() == size + 32) {
            result.image = std::make_unique<graphics::Canvas>();
            if (read_body_image_cache(*reader, *result.image, stop)) {
#if defined(ESP_PLATFORM) && defined(CONFIG_PICO_PAGE_DIAGNOSTIC_CONSOLE)
                ESP_LOGI("page_image_cache", "read=hit original=%d", request.layout.original_epub);
#endif
                return;
            }
            result.image.reset();
        }
    }
    if (stop()) return;
#ifdef ESP_PLATFORM
    if (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < cold_image_memory_required_bytes ||
        heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) < size) {
        result.error = "Image preparation memory unavailable"; return;
    }
#endif
    result.image = std::make_unique<graphics::Canvas>();
    EpubDocument document;
    std::vector<std::uint8_t> bytes;
    if (!document.open_verified(request.path, request.identity, result.error, stop, request.book_index) || stop()) return;
    for (const auto& box : request.page.images) {
        std::string detail;
        bytes.clear();
        if (box.resource.empty() || !document.read_image(box.resource, bytes, detail, stop) ||
            !graphics::render_image(*result.image, bytes, box.x, box.y, box.width, box.height, detail, false, stop)) {
            if (stop()) { result.error = graphics::kImageCancelled; return; }
#ifdef ESP_PLATFORM
            ESP_LOGW("content_worker", "Image resource unavailable: resource=%s error=%s",
                     box.resource.c_str(), box.resource.empty() ? "Empty image resource" : detail.c_str());
#endif
            result.failed_images.push_back(box.begin);
        } else {
            PP_DIAGNOSTIC(++result.decoded_images;)
        }
    }
    std::vector<std::uint8_t>().swap(bytes);
    if (stop()) return;
    if (cacheable && result.failed_images.empty()) {
        const StageTimer cache_timer{"image_cache_write", 0};
        write_body_image_cache(store, request.cache_name, *result.image, stop);
    }
    if (request.warm_image_only) result.image.reset();
}
void ContentJob::map_position() {
    const StageTimer timer{"position_mapping"};
    const auto stop = [this] { return cancelled_.load(std::memory_order_relaxed); };
    EpubDocument document;
    if (!document.open_verified(request.path, request.identity, result.error, stop)) return;
    if (request.kind == Kind::MapDownload) {
        sync::from_xpointer(document, request.xpointer, request.dom_version, result.mapped_anchor, result.error, stop,
                            &result.mapped_place);
        return;
    }
    if (!request.record) { result.error = "Saved record unavailable"; return; }
    sync::map_upload_position(document, request.record->anchor, request.dom_version,
                              result.xpointer, result.progress_fraction, result.error, stop);
}
bool read_lock_screen_cache(CacheReader& reader, const std::string& header, graphics::Canvas* image,
                            bool& alpha, const std::function<bool()>& stop) {
    if ((stop && stop()) || (image && (image->width() != 684 || image->height() != 1216)) ||
        !reader.rewind()) return false;
    std::string prefix(header.size() + 1, '\0');
    if (!reader.read(prefix.data(), prefix.size()) || prefix.compare(0, header.size(), header) != 0) return false;
    const char format = prefix.back();
    if (format != 'A' && format != 'G') return false;
    const std::size_t stride = format == 'A' ? 684 * 2 : 342;
    if (reader.size() != prefix.size() + stride * 1216 + 32) return false;
    alpha = format == 'A';
    Md5Digest digest;
    std::array<char, 684 * 2> row;
    for (int y = 0; y < 1216; ++y) {
        if ((stop && stop()) || !reader.read(row.data(), stride)) return false;
        const std::string_view bytes(row.data(), stride);
        if (!digest.update(bytes)) return false;
        if (image) {
            if (alpha) graphics::composite_image_rows(*image, bytes, y, 1);
            else std::memcpy(image->data() + std::size_t(y) * stride, row.data(), stride);
        }
    }
    std::array<char, 32> expected;
    return (!stop || !stop()) && reader.read(expected.data(), expected.size()) &&
           digest.finish() == std::string_view(expected.data(), expected.size()) && reader.rewind();
}

namespace {
bool stream_lock_png(FileStore& store, std::unique_ptr<CacheReader>& source, const std::string& header,
                     graphics::Canvas* image, bool& alpha, bool& cached, std::string& error, ContentFailureKind& failure_kind,
                     const std::function<bool()>& stop, const std::function<ContentFailureKind()>& source_failure) {
    constexpr std::size_t stride = 684 * 2, height = 1216;
    std::unique_ptr<CacheWriter> writer;
    store.begin_cache("lockscreens/current", header.size() + 1 + stride * height + 32, writer);
    const auto base = header.size() + 1;
    if (writer && !writer->write(0, header + 'A')) writer.reset();
    std::array<char, stride> row{};
    std::array<bool, height> written{};
    int row_y = -1, row_height = 0, painted_y = -1;
    const auto flush = [&] {
        if (!writer || row_y < 0) return;
        for (int y = row_y; y < row_y + row_height; ++y) {
            if (stop() || !writer->write(base + std::size_t(y) * stride, {row.data(), row.size()})) {
                writer.reset(); return;
            }
            written[y] = true;
        }
    };
    graphics::ImageBox bounds{};
    const bool decoded = graphics::decode_png_stream(source->size(),
        [&](std::size_t offset, char* bytes, std::size_t size) { return source->read_at(offset, bytes, size); },
        684, 1216,
        [&](int x, int y, int w, int h, std::uint8_t gray, std::uint8_t coverage) {
            if (painted_y != y && stop()) return;
            painted_y = y;
            if (writer) {
                if (row_y != y) {
                    flush();
                    row_y = y; row_height = h; row.fill(0);
                    if (writer && written[y] && !writer->read(base + std::size_t(y) * stride, row.data(), row.size()))
                        writer.reset();
                }
                for (int col = x; col < x + w; ++col) {
                    row[col * 2] = static_cast<char>(gray);
                    row[col * 2 + 1] = static_cast<char>(coverage);
                }
            }
            if (image && coverage) {
                for (int py = y; py < y + h; ++py) for (int px = x; px < x + w; ++px) {
                    const unsigned mixed = (gray * coverage + image->pixel(px, py) * 17U * (255U - coverage) + 127U) / 255U;
                    image->pixel(px, py, static_cast<std::uint8_t>((mixed * 15U + 127U) / 255U));
                }
            }
        }, bounds, alpha, error, stop, &failure_kind);
    if (!decoded) return false;
    flush();
    source.reset();
    if (stop()) { failure_kind = ContentFailureKind::Cancelled; error = "休眠图片准备已取消或超时"; return false; }
    failure_kind = source_failure();
    if (failure_kind != ContentFailureKind::None) {
        error = "图片已改变或无法校验，请重试"; return false;
    }
    if (image && !alpha) {
        image->fill_rect(0, 0, 684, bounds.y, 15);
        image->fill_rect(0, bounds.y + bounds.height, 684, 1216 - bounds.y - bounds.height, 15);
        image->fill_rect(0, bounds.y, bounds.x, bounds.height, 15);
        image->fill_rect(bounds.x + bounds.width, bounds.y, 684 - bounds.x - bounds.width, bounds.height, 15);
    }
    Md5Digest digest;
    constexpr std::size_t gray_stride = 342;
    const bool use_canvas = !alpha && image;
    if (use_canvas) {
        const auto size = image->pixels().size();
        for (std::size_t offset = 0; writer && offset < size; offset += 16U * 1024) {
            if (stop()) { failure_kind = ContentFailureKind::Cancelled; error = "休眠图片准备已取消或超时"; return false; }
            const std::string_view bytes(reinterpret_cast<const char*>(image->data()) + offset,
                                          std::min<std::size_t>(16U * 1024, size - offset));
            if (!digest.update(bytes) || !writer->write(base + offset, bytes)) writer.reset();
        }
    }
    constexpr std::size_t batch_rows = 8;
    std::unique_ptr<char[]> batch;
    if (writer && !use_canvas) {
        batch.reset(new (std::nothrow) char[stride * batch_rows]);
        if (!batch) { failure_kind = ContentFailureKind::OutOfMemory; writer.reset(); }
    }
    for (std::size_t y = 0; writer && !use_canvas && y < height; y += batch_rows) {
        if (stop()) { failure_kind = ContentFailureKind::Cancelled; error = "休眠图片准备已取消或超时"; return false; }
        const auto rows = std::min(batch_rows, height - y);
        std::memset(batch.get(), 0, rows * stride);
        for (std::size_t first = 0; writer && first < rows;) {
            const bool present = written[y + first];
            auto end = first + 1;
            while (end < rows && written[y + end] == present) ++end;
            if (present) {
                if (!writer->read(base + (y + first) * stride, batch.get() + first * stride, (end - first) * stride))
                    writer.reset();
            } else if (alpha && !writer->write(base + (y + first) * stride,
                                               {batch.get() + first * stride, (end - first) * stride})) writer.reset();
            first = end;
        }
        if (!writer) break;
        if (!alpha) {
            for (std::size_t x = 0; x < 684 * rows; x += 2) {
                const auto quantize = [&](std::size_t col) {
                    const unsigned g = static_cast<unsigned char>(batch[col * 2]);
                    const unsigned a = static_cast<unsigned char>(batch[col * 2 + 1]);
                    const unsigned mixed = (g * a + 255U * (255U - a) + 127U) / 255U;
                    return (mixed * 15U + 127U) / 255U;
                };
                batch[x / 2] = static_cast<char>(quantize(x) | (quantize(x + 1) << 4));
            }
        }
        const auto output_stride = alpha ? stride : gray_stride;
        const std::string_view bytes(batch.get(), rows * output_stride);
        if (!digest.update(bytes) ||
            (!alpha && !writer->write(base + y * output_stride, bytes))) writer.reset();
    }
    const auto payload = (alpha ? stride : gray_stride) * height;
    const auto sum = digest.finish();
    cached = writer && sum.size() == 32 && !stop() && writer->write(0, header + (alpha ? 'A' : 'G')) &&
             writer->write(base + payload, sum) && writer->commit(base + payload + sum.size());
    if (stop()) { failure_kind = ContentFailureKind::Cancelled; error = "休眠图片准备已取消或超时"; return false; }
    if (cached) failure_kind = ContentFailureKind::None;
    else if (failure_kind != ContentFailureKind::OutOfMemory) failure_kind = ContentFailureKind::IoError;
    error = cached ? "" : "休眠图片缓存未保存，下次将重新准备";
    return true;
}
}

void ContentJob::prepare_lock_screen() {
    const StageTimer timer{"lock_screen_prepare"};
    const auto deadline = request.lock_screen_deadline == std::chrono::steady_clock::time_point{} ?
        std::chrono::steady_clock::now() + kLockScreenPrepareBudget : request.lock_screen_deadline;
    const auto stop = [this, deadline] {
        const bool stopped = cancelled_.load(std::memory_order_relaxed) || std::chrono::steady_clock::now() >= deadline;
        if (stopped) result.failure_kind = cancelled_.load(std::memory_order_relaxed) ?
            ContentFailureKind::Cancelled : ContentFailureKind::TimedOut;
        return stopped;
    };
    FileStore store(request.root);
    if (!request.lock_screen_shown.empty()) {
        result.cursor_saved = store.save_lock_screen(request.lock_screen_shown) == StoreStatus::Ok;
#ifdef ESP_PLATFORM
        if (!result.cursor_saved) ESP_LOGW("content_worker", "Lock screen rotation cursor was not saved");
#endif
    }
    const auto status = store.lock_screen_files(result.lock_screens, stop);
    if (status != StoreStatus::Ok && status != StoreStatus::Missing) {
        if (!stop()) result.failure_kind = status == StoreStatus::Invalid || status == StoreStatus::UnsafePath ?
            ContentFailureKind::InvalidFormat : ContentFailureKind::IoError;
        result.error = status == StoreStatus::Invalid ? "LockScreens/ 中的文件过多，最多支持 256 张图片"
                     : status == StoreStatus::UnsafePath ? "LockScreens 不是普通文件夹" : "无法读取 LockScreens/ 目录";
        return;
    }
    if (request.kind == Kind::LockScreenList) return;
    if (result.lock_screens.empty()) { result.failure_kind = ContentFailureKind::MissingResource; result.error = "LockScreens 中没有可用图片"; return; }
    std::size_t index = 0;
    if (!request.sleep_image.empty()) {
        const auto it = std::find(result.lock_screens.begin(), result.lock_screens.end(), request.sleep_image);
        if (it == result.lock_screens.end()) { result.failure_kind = ContentFailureKind::MissingResource; result.error = "指定图片已不存在"; return; }
        index = static_cast<std::size_t>(it - result.lock_screens.begin());
    } else {
        const auto last = request.lock_screen_shown.empty() ? store.last_lock_screen() : request.lock_screen_shown;
        const auto it = std::upper_bound(result.lock_screens.begin(), result.lock_screens.end(), last);
        if (it != result.lock_screens.end()) index = static_cast<std::size_t>(it - result.lock_screens.begin());
    }
    const auto attempts = request.sleep_image.empty() ? result.lock_screens.size() : 1;
    for (std::size_t attempt = 0; attempt < attempts; ++attempt) {
        if (stop()) { result.error = "休眠图片准备已取消或超时"; return; }
        result.failure_kind = ContentFailureKind::None;
        result.lock_screen = result.lock_screens[(index + attempt) % result.lock_screens.size()];
        const auto path = request.root + "/LockScreens/" + result.lock_screen;
        struct stat before{}, after{};
        if (stat(path.c_str(), &before)) {
            result.error = "图片不可读"; result.failure_kind = ContentFailureKind::IoError; return;
        }
        if (!S_ISREG(before.st_mode) || before.st_size < 8 || before.st_size > 2 * 1024 * 1024) {
            result.failure_kind = ContentFailureKind::InvalidFormat; result.error = "图片不完整或超过 2 MiB"; continue;
        }
        const auto identity = sha256_file(path, stop);
        if (identity.empty() || stop()) {
            if (!stop()) result.failure_kind = ContentFailureKind::IoError;
            result.error = "图片读取失败或已取消"; return;
        }
        const auto source_failure = [&] {
            if (stop()) return result.failure_kind;
            if (stat(path.c_str(), &after)) return ContentFailureKind::IoError;
            if (before.st_size != after.st_size || before.st_mtime != after.st_mtime)
                return ContentFailureKind::SourceChanged;
            const auto current_identity = sha256_file(path, stop);
            if (stop()) return result.failure_kind;
            if (current_identity.empty()) return ContentFailureKind::IoError;
            return current_identity == identity ? ContentFailureKind::None : ContentFailureKind::SourceChanged;
        };
        const std::string cache = "lockscreens/current";
        const auto header = "PPLOCK4\n" + identity + "\n" + result.lock_screen + "\n" + std::to_string(before.st_size) + "\n" +
                            std::to_string(before.st_mtime) + "\n684x1216-fit\n";
        constexpr std::size_t count = 342 * 1216;
        const auto canvas_available = [&] {
#ifdef ESP_PLATFORM
            const bool available = heap_caps_get_free_size(MALLOC_CAP_SPIRAM) >= count + 256U * 1024 &&
                                   heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) >= count;
#else
            const bool available = !request.lock_canvas_limit_for_test || count <= request.lock_canvas_limit_for_test;
#endif
            if (!available) { result.failure_kind = ContentFailureKind::OutOfMemory; result.error = "图片准备内存不足"; }
            return available;
        };
        const auto prepare_canvas = [&](bool preserve_background = false) {
            const bool reuse = request.sleep_overlay && request.lock_background;
            if ((!reuse || preserve_background) && !canvas_available()) return false;
            if (!reuse) result.image = std::make_unique<graphics::Canvas>();
            else if (preserve_background) result.image = std::make_unique<graphics::Canvas>(*request.lock_background);
            else result.image = std::make_unique<graphics::Canvas>(std::move(*request.lock_background));
            return true;
        };
        std::string pixels;
        bool alpha = false;
        bool cache_available = true;
#ifndef ESP_PLATFORM
        cache_available = !request.lock_cache_limit_for_test || request.lock_cache_limit_for_test >= 684 * 2;
#endif
        const auto cache_started = std::chrono::steady_clock::now();
        std::unique_ptr<CacheReader> reader;
        if (cache_available && store.open_cache(cache, header.size() + 4 * count + 33, reader) == StoreStatus::Ok) {
            result.cache_finished = read_lock_screen_cache(*reader, header, nullptr, alpha, stop);
        }
        const bool cached = result.cache_finished;
        if (cached && !request.lock_screen_prepare) {
#ifndef ESP_PLATFORM
            if (request.lock_cache_validated_for_test) request.lock_cache_validated_for_test();
#endif
            if (!prepare_canvas()) return;
            if (!read_lock_screen_cache(*reader, header, result.image.get(), alpha, stop)) {
                result.image.reset(); result.cache_finished = false; result.failure_kind = ContentFailureKind::IoError;
                result.error = stop() ? "图片准备已取消" : "休眠图片缓存读取失败，请重试";
                return;
            }
        }
        reader.reset();
        [[maybe_unused]] const auto cache_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - cache_started).count();
        if (!cached) {
            if (stop()) { result.error = "休眠图片准备已取消或超时"; return; }
            alpha = false;
            std::unique_ptr<CacheReader> source;
            std::array<char, 8> signature{};
            if (store.open_lock_screen(result.lock_screen, source) != StoreStatus::Ok ||
                source->size() != static_cast<std::size_t>(before.st_size) ||
                !source->read(signature.data(), signature.size())) {
                result.failure_kind = ContentFailureKind::IoError; result.error = "图片读取失败或已改变"; return;
            }
            if (!std::memcmp(signature.data(), "\x89PNG\r\n\x1a\n", 8)) {
                const bool preserve_background = attempts > 1 && request.sleep_overlay && request.lock_background;
#ifdef ESP_PLATFORM
                const auto output_bytes = request.lock_screen_prepare ||
                    (request.sleep_overlay && request.lock_background && !preserve_background) ? 0U : count;
                if (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < output_bytes + 768U * 1024 ||
                    heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) < 128U * 1024) {
                    result.failure_kind = ContentFailureKind::OutOfMemory; result.error = "图片准备内存不足"; return;
                }
#endif
                if (!request.lock_screen_prepare && !prepare_canvas(preserve_background)) return;
                const bool rendered = stream_lock_png(store, source, header, result.image.get(), alpha,
                                                       result.cache_finished, result.error, result.failure_kind, stop, source_failure);
                if (!rendered) {
                    result.image.reset();
                    if (stop()) return;
                    if (result.failure_kind == ContentFailureKind::OutOfMemory) {
                        result.error = "图片准备内存不足"; return;
                    }
                    if (result.retryable_failure()) return;
                    result.error = "图片损坏、不支持或像素超限"; continue;
                }
#ifdef ESP_PLATFORM
                ESP_LOGI("content_worker", "Lock screen ready: source=stream alpha=%d cached=%d prepare=%d overlay=%d free=%u largest=%u stack_free=%u",
                    alpha, result.cache_finished, request.lock_screen_prepare, request.sleep_overlay,
                    static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)),
                    static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM)),
                    static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
#endif
                return;
            }
            source.reset();
#ifdef ESP_PLATFORM
            const auto encoded_size = static_cast<std::size_t>(before.st_size);
            if (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < encoded_size + 2 * count + 768U * 1024 ||
                heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) < std::max(encoded_size, count)) {
                result.failure_kind = ContentFailureKind::OutOfMemory; result.error = "图片准备内存不足"; return;
            }
#endif
            std::vector<std::uint8_t> encoded;
            if (stop() || store.read_lock_screen(result.lock_screen, encoded, stop) != StoreStatus::Ok) {
                if (!stop()) result.failure_kind = ContentFailureKind::IoError;
                result.error = "图片读取失败或已取消"; return;
            }
            bool rendered;
            {
                graphics::Canvas image;
                rendered = graphics::render_image(image, encoded, 0, 0, 684, 1216, result.error, false, stop, &result.failure_kind);
                if (rendered) pixels.assign(reinterpret_cast<const char*>(image.data()), count);
            }
            std::vector<std::uint8_t>().swap(encoded);
            if (stop()) { result.error = "休眠图片准备已取消或超时"; return; }
            if (!rendered) {
                if (result.failure_kind == ContentFailureKind::OutOfMemory) {
                    result.error = "图片准备内存不足"; return;
                }
                if (result.retryable_failure()) return;
                result.error = "图片损坏、不支持或像素超限"; continue;
            }
            result.failure_kind = source_failure();
            if (result.failure_kind != ContentFailureKind::None) {
                result.error = "图片已改变，请重试"; return;
            }
            const auto digest = md5_hex(pixels);
            result.cache_finished = store.save_cache(cache, pixels, header + (alpha ? 'A' : 'G'), digest) == StoreStatus::Ok;
            if (!result.cache_finished) {
                result.failure_kind = ContentFailureKind::IoError; result.error = "休眠图片缓存未保存，下次将重新准备";
#ifdef ESP_PLATFORM
                ESP_LOGW("content_worker", "Lock screen cache was not saved");
#endif
                if (request.lock_screen_prepare) return;
            } else result.error.clear();
        } else result.error.clear();
        if (!cached && !request.lock_screen_prepare) {
            if (!prepare_canvas()) return;
            std::memcpy(result.image->data(), pixels.data(), count);
        }
        if (stop()) { result.image.reset(); result.error = "图片准备已取消"; return; }
#ifdef ESP_PLATFORM
        ESP_LOGI("content_worker", "Lock screen ready: source=%s alpha=%d cached=%d prepare=%d overlay=%d payload=%u cache_ms=%lld free=%u largest=%u stack_free=%u",
            cached ? "cache" : "decode", alpha, result.cache_finished, request.lock_screen_prepare, request.sleep_overlay,
            static_cast<unsigned>(alpha ? 4 * count : count), static_cast<long long>(cache_ms),
            static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)),
            static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM)),
            static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
#endif
        return;
    }
    if (request.sleep_image.empty()) result.error = "轮播图片均不可用：" + result.error;
    result.lock_screen.clear();
}

static bool relative_path(const std::string &value) {
    if (value.empty() || value.front() == '/' || value.find('\\') != std::string::npos ||
        value.find('\0') != std::string::npos)
        return false;
    std::size_t p = 0;
    while (p < value.size()) {
        const auto e = value.find('/', p);
        const auto s = std::string_view(value).substr(p, e == std::string::npos ? e : e - p);
        if (s.empty() || s == "." || s == "..")
            return false;
        if (e == std::string::npos)
            return true;
        p = e + 1;
    }
    return false;
}
bool safe_existing(const std::string &root, const std::string &relative, struct stat* info) {
    if (!relative_path(relative))
        return false;
    struct stat st{};
#ifdef ESP_PLATFORM
    if (stat((root + "/" + relative).c_str(), &st) != 0) return false;
#else
    std::size_t end = 0;
    do {
        end = relative.find('/', end);
        if (lstat((root + "/" + relative.substr(0, end)).c_str(), &st) != 0 || S_ISLNK(st.st_mode))
            return false;
        if (end != std::string::npos) ++end;
    } while (end != std::string::npos);
#endif
    if (info) *info = st;
    return true;
}

unsigned long long path_hash(const std::string &relative) {
    std::uint64_t hash = 1469598103934665603ULL;
    for (const unsigned char c : relative) hash = (hash ^ c) * 1099511628211ULL;
    return hash;
}

CoverEntry cover_entry(const std::string &relative, const struct stat &info, int width, int height, bool crop) {
    char name[64];
    std::snprintf(name, sizeof(name), "covers/%016llx-%dx%d%s", path_hash(relative),
                  width, height, crop ? "c" : "");
    return {name, "PPCOVER4\n" + relative + "\n" + std::to_string(info.st_size) + " " +
                      std::to_string(static_cast<long long>(info.st_mtime)) + "\n",
            static_cast<std::size_t>((width + 1) / 2) * height};
}

void read_library_labels(const FileStore& store, const std::string& root, const std::string& path,
                         i18n::Language language, bool status, bool position, bool recently_opened,
                         LibraryItemDetails& item) {
    const auto recalled = store.recalled_position(path, language);
    if (position && !recalled.second.empty()) item.position = recalled.first + " · " + recalled.second;
    if (!status) return;
    item.status = recalled.second;
    if (!item.status.empty()) return;
    char record[512] = {};
    std::size_t length = 0;
    bool unreadable = false;
    for (const auto* suffix : {"/progress.json", "/progress.json.bak"}) {
        if (auto* file = std::fopen((root + "/" + path + ".picopage" + suffix).c_str(), "rb")) {
            length = std::fread(record, 1, sizeof(record) - 1, file);
            unreadable = unreadable || std::ferror(file);
            std::fclose(file);
            if (length) break;
        } else if (errno != ENOENT) unreadable = true;
    }
    item.status = i18n::text(language, unreadable ? "位置未知" : length && !std::strstr(record, "\"cleared\"") ?
                             "在读" : recently_opened ? "已打开" : "未读");
}

void filter_library_listing(const FileStore& store, const std::string& root, i18n::Language language,
                            LibraryFilter filter, app_detail::LibraryListing& listing,
                            const std::function<bool()>& stop) {
    if (filter == LibraryFilter::All) return;
    const auto state_of = [&](const app_detail::Entry& entry) {
        const auto percent = store.recalled_position(entry.path, language).second;
        if (!percent.empty()) {
            int value = 0;
            std::size_t digits = 0;
            while (digits < percent.size() && percent[digits] >= '0' && percent[digits] <= '9')
                value = value * 10 + (percent[digits++] - '0');
            if (digits && digits <= 3 && digits < percent.size() && (percent[digits] == '%' || percent[digits] == '.'))
                return value >= 99 ? LibraryFilter::Finished : LibraryFilter::Reading;
            return LibraryFilter::Reading;
        }
        char record[512] = {};
        std::size_t length = 0;
        for (const auto* suffix : {"/progress.json", "/progress.json.bak"}) {
            if (auto* file = std::fopen((root + "/" + entry.path + ".picopage" + suffix).c_str(), "rb")) {
                length = std::fread(record, 1, sizeof(record) - 1, file);
                std::fclose(file);
                if (length) break;
            }
        }
        if (length && !std::strstr(record, "\"cleared\"")) return LibraryFilter::Reading;
        return entry.opened_at > 0 ? LibraryFilter::Reading : LibraryFilter::Unread;
    };
    auto& entries = listing.entries;
    std::size_t kept_folders = 0;
    std::vector<app_detail::Entry> kept;
    kept.reserve(entries.size());
    for (auto& entry : entries) {
        if (stop && stop()) return;
        if (entry.directory) { kept.push_back(std::move(entry)); ++kept_folders; continue; }
        if (state_of(entry) == filter) kept.push_back(std::move(entry));
    }
    entries = std::move(kept);
    listing.folder_count = kept_folders;
    listing.omitted_entry.reset();
}

std::string cover_failure_payload(const std::string& identity, ContentFailureKind kind) {
    if (identity.size() != 64 || !content_failure_is_permanent(kind)) return {};
    return std::string("NEG4\n") + (kind == ContentFailureKind::NoCover ? "N\n" :
        kind == ContentFailureKind::MissingResource ? "M\n" : "I\n") + identity;
}
static ContentFailureKind cover_failure_kind(std::string_view payload) {
    if (payload.size() != kCoverFailureBytes || payload[6] != '\n')
        return ContentFailureKind::None;
    const auto version = payload.substr(0, 5);
    if (version != "NEG2\n" && version != "NEG3\n" && version != "NEG4\n") return ContentFailureKind::None;
    if (payload[5] == 'M') return ContentFailureKind::MissingResource;
    if (payload[5] == 'N') return ContentFailureKind::NoCover;
    // Fork: decoding failures recorded before 0.16.0 are retried once; the fork reads more EPUBs and images.
    if (payload[5] == 'I' && version == "NEG4\n") return ContentFailureKind::InvalidFormat;
    return ContentFailureKind::None;
}

ContentFailureKind cached_cover_failure(std::string_view payload, const std::string& identity) {
    return payload.size() == kCoverFailureBytes && identity.size() == 64 && payload.substr(7) == identity
        ? cover_failure_kind(payload) : ContentFailureKind::None;
}

static bool cacheable_cover_error(ContentFailureKind failure) {
    return failure == ContentFailureKind::MissingResource || failure == ContentFailureKind::InvalidFormat;
}

static ContentFailureKind verified_cached_cover_error(std::string_view payload, const std::string& path,
                                                      std::string& identity, const std::function<bool()>& stop) {
    if (!cacheable_cover_error(cover_failure_kind(payload))) return ContentFailureKind::None;
    identity = sha256_file(path, stop);
    if (identity.empty()) return ContentFailureKind::IoError;
    return cached_cover_failure(payload, identity);
}

static bool load_cover_image(const std::string& path, graphics::Canvas& canvas, bool crop,
                            ContentFailureKind& failure, std::string& error, const std::function<bool()>& stop) {
    std::vector<std::uint8_t> encoded;
    return EpubDocument::read_cover(path, encoded, error, stop, &failure) &&
           graphics::render_image(canvas, encoded, 0, 0, canvas.width(), canvas.height(), error, crop, stop, &failure);
}

static bool confirm_cover_error(const std::string& path, graphics::Canvas& canvas, bool crop,
                               ContentFailureKind& failure, std::string& error, std::string& identity,
                               const std::function<bool()>& stop) {
    const auto failed = [&](ContentFailureKind kind, const char* detail) {
        failure = kind;
        error = detail;
        return false;
    };
    if (identity.empty()) {
        identity = sha256_file(path, stop);
        if (stop()) return false;
        if (identity.empty()) return failed(ContentFailureKind::IoError, "Cannot verify book for cover");
        const auto observed = failure;
        const bool loaded = load_cover_image(path, canvas, crop, failure, error, stop);
        if (stop()) return false;
        if (content_failure_is_retryable(failure)) return false;
        if (loaded || failure != observed) return failed(ContentFailureKind::SourceChanged, "Cover source changed");
    }
    const auto current_identity = sha256_file(path, stop);
    if (stop()) return false;
    if (current_identity.empty()) return failed(ContentFailureKind::IoError, "Cannot verify book for cover");
    if (current_identity != identity) return failed(ContentFailureKind::SourceChanged, "Cover source changed");
    return true;
}

void ContentJob::prepare_cover() {
    const auto stop = [this] {
        if (!cancelled_.load(std::memory_order_relaxed)) return false;
        result.failure_kind = ContentFailureKind::Cancelled; return true;
    };
    FileStore store(request.root);
    const auto width = request.layout.width, height = request.layout.height;
    const auto count = static_cast<std::size_t>((width + 1) / 2) * height;
    if (stop()) return;
    std::string identity;
    {
        std::unique_ptr<CacheReader> reader;
        std::string header(request.cache_header.size(), '\0');
        if (store.open_cache(request.cache_name, header.size() + std::max(count, kCoverFailureBytes), reader) == StoreStatus::Ok &&
            reader->read(header.data(), header.size()) && header == request.cache_header) {
            if (reader->size() == header.size() + kCoverFailureBytes) {
                std::array<char, kCoverFailureBytes> payload;
                if (reader->read(payload.data(), payload.size())) {
                    reader.reset();
                    result.failure_kind = verified_cached_cover_error({payload.data(), payload.size()}, request.path, identity, stop);
                    if (stop()) return;
                    if (content_failure_is_permanent(result.failure_kind)) { result.cache_finished = true; return; }
                    if (result.failure_kind == ContentFailureKind::IoError) {
                        if (request.kind == Kind::SleepCover) result.error = "Cannot verify cached cover";
                        return;
                    }
                }
            }
            if (reader && reader->size() == header.size() + count) {
#ifdef ESP_PLATFORM
                if (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < count + 256U * 1024 ||
                    heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) < count) {
                    result.failure_kind = ContentFailureKind::OutOfMemory;
                    if (request.kind == Kind::SleepCover) result.error = "Cover cache memory unavailable";
                    return;
                }
#endif
                auto image = std::make_unique<graphics::Canvas>(width, height);
                std::size_t at = 0;
                while (at < count && !stop()) {
                    const auto size = std::min<std::size_t>(16 * 1024, count - at);
                    if (!reader->read(reinterpret_cast<char*>(image->data() + at), size)) break;
                    at += size;
                }
                if (at == count && !stop()) {
                    result.image = std::move(image);
                    result.cache_finished = true;
                    return;
                }
            }
        }
    }
    if (stop()) return;
#ifdef ESP_PLATFORM
    if (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < cold_image_memory_required_bytes ||
        heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) < count) {
        result.failure_kind = ContentFailureKind::OutOfMemory;
        if (request.kind == Kind::SleepCover) result.error = "Cover preparation memory unavailable";
        return;
    }
#endif
    std::string error;
    auto image = std::make_unique<graphics::Canvas>(width, height);
    const bool loaded = load_cover_image(request.path, *image, request.cover_crop, result.failure_kind, error, stop);
    if (stop()) return;
    if (loaded) {
        std::string bytes = request.cache_header;
        bytes.append(reinterpret_cast<const char*>(image->data()), image->pixels().size());
        result.cache_finished = store.save_cache(request.cache_name, bytes) == StoreStatus::Ok;
        result.image = std::move(image);
        return;
    }
    if (result.failure_kind == ContentFailureKind::NoCover) {
        if (!identity.empty()) store.save_cache(request.cache_name, request.cache_header + cover_failure_payload(identity, result.failure_kind));
        return;
    }
    if (cacheable_cover_error(result.failure_kind) &&
        confirm_cover_error(request.path, *image, request.cover_crop, result.failure_kind, error, identity, stop))
        result.cache_finished = store.save_cache(request.cache_name, request.cache_header + cover_failure_payload(identity, result.failure_kind)) == StoreStatus::Ok;
    if (!stop() && request.kind == Kind::SleepCover) result.error = std::move(error);
}
void ContentJob::open_book() {
    const StageTimer timer{"book_open_worker", 0};
    const auto stop = [this] { return cancelled_.load(std::memory_order_relaxed); };
    struct stat before{}, after{};
    if (stat(request.path.c_str(), &before) != 0) { result.error = "Book file unavailable"; return; }
    auto* parked_reader = request.chapter_session && request.chapter_session->document.read_stats().stream_active
        ? &request.chapter_session->document : nullptr;
    const auto drop_parked_stream = [&] {
        if (!parked_reader) return;
        parked_reader->reset_chapter_stream();
        parked_reader = nullptr;
    };
    result.document = std::make_unique<EpubDocument>();
    auto& document = *result.document;
    const auto verify_source = [&] {
        return request.identity.book_id.empty() ? document.open(request.path, result.error, stop, request.book_index) :
            document.open_verified(request.path, request.identity, result.error, stop, request.book_index);
    };
    if (!verify_source()) {
        if (!parked_reader || stop()) return;
        drop_parked_stream();
        if (!verify_source()) return;
    }
    if (stop()) return;
    const bool inspect = request.kind == Kind::Inspect;
    FileStore store(request.root);
    if (!inspect) result.configuration = store.load_settings(request.relative_path);
    const auto detail = result.configuration.settings.original_epub ? ChapterLoad::Original : ChapterLoad::Reading;
    if (parked_reader && (detail != ChapterLoad::Original || request.chapter_session->path != request.path ||
        parked_reader->metadata().book_id != document.metadata().book_id)) drop_parked_stream();
    const auto revision = document.metadata().txt_encoding == TxtEncoding::Utf8 ? request.content_revision :
        txt_content_revision(document.metadata().txt_encoding);
    result.progress = store.load_progress(request.relative_path, document.metadata().book_id, revision);
    if (request.kind == Kind::Open && !stop())
        result.bookmarks = store.load_bookmarks(request.relative_path, document.metadata().book_id, revision);
    if (!inspect && result.progress.status != StoreStatus::Ok && result.progress.status != StoreStatus::Missing &&
        result.progress.status != StoreStatus::Cleared) {
        result.error = "Reading progress cannot be read; original record preserved"; return;
    }
    if (inspect) {
        if (!document.txt_index()) prepare_cover();
    } else if (result.progress.record) {
        const auto& anchor = result.progress.record->anchor;
        std::uint32_t offset = 0;
        if (!document.chapter_index_for(anchor.resource, result.chapter_index) ||
            !load_anchored_content(store, document, result.chapter_index, result.chapter, result.error, detail,
                                   anchor, offset, stop, &result.content_cache, !!request.chapter_session, drop_parked_stream)) {
            if (result.error.empty()) result.error = "Saved position cannot be mapped";
            return;
        }
        result.offset = offset;
    } else {
        drop_parked_stream();
        while (result.chapter_index + 1 < document.spine().size() && !document.spine()[result.chapter_index].linear)
            ++result.chapter_index;
        if (!load_content(store, document, result.chapter_index, result.chapter, result.error, detail, 0, stop, &result.content_cache, false, !!request.chapter_session)) return;
    }
    if (!inspect)
        result.author_fonts = prepare_embedded_fonts(store, document, result.chapter, result.author_fonts_stable, stop);
    if (stop()) return;
    if (stat(request.path.c_str(), &after) != 0 || before.st_size != after.st_size ||
        before.st_mtime != after.st_mtime || before.st_ino != after.st_ino) {
        result.error = "Book changed while opening"; return;
    }
    result.file_size = after.st_size; result.file_modified = after.st_mtime; result.file_inode = after.st_ino;
    if (request.chapter_session) {
        if (parked_reader && (!result.content_cache.from_disk || result.chapter.last_part ||
            !parked_reader->has_chapter_stream(result.chapter_index, detail, result.chapter.part + 1)))
            drop_parked_stream();
        auto reader = document.detach_reader();
        if (!reader && parked_reader) {
            drop_parked_stream();
            reader = document.detach_reader();
        }
        if (reader) {
            if (!parked_reader) {
                request.chapter_session->document = std::move(*reader);
                request.chapter_session->path = request.path;
            }
            result.chapter_stream_bytes = request.chapter_session->document.retained_bytes();
        } else {
            request.chapter_session->document.close();
            document.reset_chapter_stream();
        }
    }
}
bool ContentJob::checkpoint() {
#ifdef CONFIG_PICO_PAGE_LEGACY_PERF_LOG
    std::optional<StageTimer> pause_timer;
#endif
    while (!cancelled_.load(std::memory_order_relaxed)) {
        const auto generation = pause_generation_.load(std::memory_order_acquire);
        if (!(generation & 1U)) break;
#ifdef CONFIG_PICO_PAGE_LEGACY_PERF_LOG
        if (!pause_timer) pause_timer.emplace("content_pause", 0);
#endif
        paused_generation_.store(generation, std::memory_order_release);
#ifdef ESP_PLATFORM
        vTaskDelay(1);
#else
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
#endif
    }
    return cancelled_.load(std::memory_order_relaxed);
}
void ContentJob::load_chapter() {
    const StageTimer timer{request.chapter_prefetch ? "chapter_prefetch_worker" : "chapter_worker", 0};
    const auto stop = [this] { return checkpoint(); };
    EpubDocument local;
    auto& document = request.chapter_session ? request.chapter_session->document : local;
    if (request.chapter_session && (request.chapter_session->path != request.path ||
        document.metadata().book_id != request.identity.book_id)) {
        document.close(); request.chapter_session->path = request.path;
    }
    if (request.target != Target::Start) document.reset_chapter_stream();
    FileStore store(request.root);
    result.chapter_index = request.chapter;
    const auto detail = request.layout.original_epub ? ChapterLoad::Original : ChapterLoad::Reading;
    const bool locate = request.target == Target::Anchor || request.target == Target::Fragment ||
                        request.target == Target::SourceByte;
    bool cached = false;
    if (!locate && !request.chapter_resource.empty()) {
        if (request.content_cache)
            cached = result.retained_cache_hit = load_content_cache(store, request.identity.book_id,
                request.chapter_resource, request.chapter, request.part, result.chapter, stop, request.content_cache.get(),
                nullptr, request.layout.original_epub);
        if (!cached && !stop()) cached = load_content_cache(store, request.identity.book_id,
            request.chapter_resource, request.chapter, request.part, result.chapter, stop, nullptr, &result.content_cache,
            request.layout.original_epub);
    }
    if (stop()) { result.error = kChapterCancelled; return; }
    if ((!cached || !result.chapter.author_fonts.empty()) && document.metadata().book_id.empty() &&
        !document.open_verified(request.path, request.identity, result.error, stop, request.book_index)) return;
    if (stop()) { result.error = kChapterCancelled; return; }
    std::uint32_t position = 0;
    const bool keep_original_stream = request.chapter_session && detail == ChapterLoad::Original;
    if (locate) {
        if (request.target == Target::Anchor) {
            if (!load_anchored_content(store, document, request.chapter, result.chapter, result.error, detail,
                                       request.anchor, position, stop, &result.content_cache, keep_original_stream)) return;
        } else if (request.target == Target::SourceByte) {
            const auto source_offset = static_cast<std::uint32_t>(request.offset);
            if (source_offset != request.offset) {
                result.error = "Invalid chapter byte position"; return;
            }
            if (!document.load_chapter_at_byte(request.chapter, request.part, source_offset,
                                               result.chapter, position, result.error, detail, stop)) return;
        } else if (request.fragment.empty()) {
            if (!load_content(store, document, request.chapter, result.chapter, result.error, detail,
                              0, stop, &result.content_cache, false, keep_original_stream)) return;
        } else {
            const auto match = [&](const Chapter& part) { return part.fragment_offset(request.fragment, position); };
            if (!find_content(store, document, request.chapter, result.chapter, result.error, detail, match,
                              stop, &result.content_cache, keep_original_stream)) return;
        }
        result.offset = position;
        if (request.target == Target::Fragment && result.offset >= result.chapter.text.size() && !result.chapter.last_part) {
            const auto next = result.chapter.part + 1;
            if (!load_content(store, document, request.chapter, result.chapter, result.error, detail,
                              next, stop, &result.content_cache, false, keep_original_stream)) return;
            result.offset = 0;
        }
        result.author_fonts = prepare_embedded_fonts(store, document, result.chapter, result.author_fonts_stable, stop);
        return;
    }
    if (!cached && !load_content(store, document, request.chapter, result.chapter, result.error, detail,
        request.part, stop, &result.content_cache, request.chapter < document.spine().size() &&
        request.chapter_resource == document.spine()[request.chapter].resource,
        request.chapter_session && request.target == Target::Start)) return;
    result.author_fonts = prepare_embedded_fonts(store, document, result.chapter, result.author_fonts_stable, stop);
    if (stop()) return;
    if (request.target == Target::Start) return;
    if (result.author_fonts_stable && request.known_start && *request.known_start < result.chapter.text.size() &&
        (!request.known_end || *request.known_end == result.chapter.text.size())) { result.offset = *request.known_start; return; }
    graphics::Font font;
    if (!(open_reading_font(font, request.font))) { result.error = font.error(); return; }
    const auto limit = request.target == Target::End ? result.chapter.text.size() : request.offset;
    std::size_t start = 0;
    result.offset = 0;
    while (start < limit && !stop()) {
        const auto page = plan_content(font, result.chapter, start, request.layout, false, stop, &result.author_fonts);
        if (!page.error.empty() || page.end <= start) {
            result.error = page.error.empty() ? "Pagination made no progress" : page.error;
            return;
        }
        if (page.start >= limit) break;
        result.offset = page.start;
        start = readable_offset(result.chapter, page.end, request.layout.original_epub);
        if (result.history.size() == 64) result.history.erase(result.history.begin());
        result.history.emplace_back(static_cast<std::uint32_t>(page.start), static_cast<std::uint32_t>(start));
    }
}
void ContentJob::library_covers() {
    const StageTimer timer{"library_covers"};
    const auto stop = [this] {
        if (!cancelled_.load(std::memory_order_relaxed)) return false;
        result.failure_kind = ContentFailureKind::Cancelled; return true;
    };
    if (request.book_title_work) { request.book_title_work->run(request.root, stop); return; }
    const auto record_failure = [this](ContentFailureKind failure, std::string error = {}) {
        if (!error.empty()) {
            result.error = std::move(error);
            result.failure_kind = failure;
        } else if (result.error.empty() &&
                   (failure == ContentFailureKind::NoCover || result.failure_kind != ContentFailureKind::NoCover)) {
            result.failure_kind = failure;
        }
    };
    struct UnresolvedCover {
        std::size_t index;
        off_t source_size;
        time_t source_modified;
        CoverEntry cache;
        std::string negative_payload;
    };
    FileStore store(request.root);
    bool allow_deferred_covers = request.return_cached_library_covers_first;
    bool has_cached_pixels = false;
    std::vector<UnresolvedCover> unresolved;
    result.covers.reserve(request.covers.size());
    for (std::size_t index = 0; index < request.covers.size(); ++index) {
        if (stop()) return;
        const auto& source = request.covers[index];
        auto& details = result.covers.emplace_back();
        struct stat before{};
        if (!safe_existing(request.root, source.path, &before) || !S_ISREG(before.st_mode)) {
            if (source.status) details.status = i18n::text(request.library_language, "位置未知");
            record_failure(ContentFailureKind::IoError, "Cannot stat book for library");
            continue;
        }
        details.title_outdated = request.book_titles && request.book_titles->contains(source.path) &&
                                 !request.book_titles->current(source.path, before.st_size, before.st_mtime);
        if (source.status || source.position) {
            read_library_labels(store, request.root, source.path, request.library_language,
                                source.status, source.position, source.recently_opened, details);
        }
        if (!source.cover || stop()) continue;
        auto cached = cover_entry(source.path, before, kLibraryCoverWidth, kLibraryCoverHeight, true);
        std::string negative_payload;
        {
            std::unique_ptr<CacheReader> reader;
            std::string header(cached.header.size(), '\0');
            const auto cache_status = store.open_cache(cached.name, header.size() + cached.bytes, reader);
            const bool has_header = cache_status == StoreStatus::Ok && reader->size() >= header.size();
            const bool read_header = has_header && reader->read(header.data(), header.size());
            if ((has_header && !read_header) || cache_status == StoreStatus::IoError ||
                cache_status == StoreStatus::UnsafePath) allow_deferred_covers = false;
            if (read_header && header == cached.header && request.warm_covers_only) {
                details.cover.emplace();
                continue;
            }
            if (read_header && header == cached.header) {
                if (reader->size() == header.size() + cached.bytes) {
#ifdef ESP_PLATFORM
                    if (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < cached.bytes + 256U * 1024 ||
                        heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) < cached.bytes) {
                        record_failure(ContentFailureKind::OutOfMemory); continue;
                    }
#endif
                    std::vector<std::uint8_t> pixels(cached.bytes);
                    if (reader->read(reinterpret_cast<char*>(pixels.data()), pixels.size())) {
                        if (std::all_of(pixels.begin(), pixels.end(), [](auto byte) { return byte == 0xff; }))
                            details.cover.emplace();
                        else {
                            details.cover = std::move(pixels);
                            has_cached_pixels = true;
                        }
                        continue;
                    }
                    record_failure(ContentFailureKind::IoError, "Cannot read cached thumbnail"); continue;
                }
                if (reader->size() == header.size() + kCoverFailureBytes) {
                    negative_payload.resize(kCoverFailureBytes);
                    if (!reader->read(negative_payload.data(), negative_payload.size())) {
                        record_failure(ContentFailureKind::IoError, "Cannot read cached cover status"); continue;
                    }
                }
            }
        }
        unresolved.push_back({index, before.st_size, before.st_mtime, std::move(cached), std::move(negative_payload)});
    }
    if (stop()) return;
    if (allow_deferred_covers && has_cached_pixels && !unresolved.empty() &&
        result.failure_kind == ContentFailureKind::None) {
        result.deferred_library_covers = true;
        return;
    }
    for (const auto& pending : unresolved) {
        if (stop()) return;
        auto& details = result.covers[pending.index];
        const auto& cached = pending.cache;
        const auto path = request.root + "/" + request.covers[pending.index].path;
        std::string identity;
        const auto cached_failure = verified_cached_cover_error(pending.negative_payload, path, identity, stop);
        if (stop()) return;
        if (cached_failure == ContentFailureKind::IoError) {
            record_failure(cached_failure, "Cannot verify cached cover"); continue;
        }
        if (cacheable_cover_error(cached_failure)) {
            record_failure(cached_failure, "Cached cover read failure");
            details.cover.emplace(); continue;
        }
#ifdef ESP_PLATFORM
        if (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < 2 * cached.bytes + 768U * 1024 ||
            heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) < cached.bytes) {
            record_failure(ContentFailureKind::OutOfMemory); continue;
        }
#endif
        graphics::Canvas thumbnail(kLibraryCoverWidth, kLibraryCoverHeight);
        std::string error;
        ContentFailureKind failure_kind;
        const bool loaded = load_cover_image(path, thumbnail, true, failure_kind, error, stop);
        if (stop()) return;
        struct stat info{};
        if (stat(path.c_str(), &info) != 0) {
            record_failure(ContentFailureKind::IoError, "Cannot stat book for cover"); continue;
        }
        if (info.st_size != pending.source_size || info.st_mtime != pending.source_modified) {
            record_failure(ContentFailureKind::SourceChanged); continue;
        }
        if (loaded) {
            auto& pixels = details.cover.emplace(thumbnail.pixels());
            store.save_cache(cached.name, cached.header, {},
                             {reinterpret_cast<const char*>(pixels.data()), pixels.size()});
            if (request.warm_covers_only) std::vector<std::uint8_t>().swap(pixels);
            if (std::all_of(pixels.begin(), pixels.end(), [](auto byte) { return byte == 0xff; }))
                std::vector<std::uint8_t>().swap(pixels);
        } else if (failure_kind == ContentFailureKind::NoCover) {
            record_failure(failure_kind);
            details.cover.emplace();
            if (!identity.empty()) store.save_cache(cached.name, cover_failure_payload(identity, failure_kind), cached.header);
        } else {
            if (cacheable_cover_error(failure_kind) &&
                confirm_cover_error(path, thumbnail, true, failure_kind, error, identity, stop)) {
                details.cover.emplace();
                store.save_cache(cached.name, cover_failure_payload(identity, failure_kind), cached.header);
            }
            if (stop()) return;
            record_failure(failure_kind, std::move(error));
        }
    }
}

}
