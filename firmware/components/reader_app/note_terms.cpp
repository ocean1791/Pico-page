#include "note_terms.h"

#include <algorithm>
#include <iterator>
#include <vector>

namespace pico_page::app_detail {
namespace {

constexpr std::size_t kLongestTerm = 10, kLongestName = 6, kNoteWords = 60, kLongestQuote = 5;

struct Word { std::size_t begin, end; bool joined; };  // joined: only blanks separate it from the word before.

bool blank(char32_t c) { return c == U' ' || c == 0xA0 || c == U'\t' || c == U'\n' || c == U'\r' || c == 0x3000 || (c >= 0x2000 && c <= 0x200B); }
bool closing(char32_t c) {
    return c == U'.' || c == U',' || c == U';' || c == U':' || c == U'!' || c == U'?' || c == U')' || c == U'"' || c == U'\'' ||
           c == 0x201D || c == 0x2019 || c == 0xBB || c == 0x2026;
}
/** Ends a phrase wherever it stands. Dots, hyphens and "@" inside a word belong to it. */
bool divider(char32_t c) {
    return c == U',' || c == U';' || c == U':' || c == U'!' || c == U'?' || c == U'(' || c == U')' || c == U'[' || c == U']' || c == U'"' ||
           c == U'*' || c == U'/' || c == U'|' || c == U'=' || c == 0xAB || c == 0xBB || c == 0xA7 || c == 0xFFFC ||
           (c >= 0x2013 && c <= 0x2026) || (c >= 0x3001 && c <= 0x3011);
}
bool word_scalar(std::u32string_view text, std::size_t i, std::size_t floor, std::size_t end) {
    const auto c = text[i];
    if (blank(c) || divider(c)) return false;
    if (c != U'.' && c != U'-' && c != U'\'') return true;
    const auto inner = [&](std::size_t at) { return !blank(text[at]) && !divider(text[at]) && text[at] != U'.' && text[at] != U'-'; };
    return i > floor && i + 1 < end && inner(i - 1) && inner(i + 1);
}
char32_t lower(char32_t c) {
    if ((c >= U'A' && c <= U'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7)) return c + 32;
    if (c == 0x1A0 || c == 0x1AF) return c + 1;
    if (((c >= 0x100 && c <= 0x137) || (c >= 0x14A && c <= 0x177) || (c >= 0x1E00 && c <= 0x1EFF)) && !(c & 1)) return c + 1;
    return c;
}
bool capital(char32_t c) { return lower(c) != c; }
bool same(std::u32string_view a, std::u32string_view b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](char32_t x, char32_t y) { return lower(x) == lower(y); });
}
char32_t plain(char32_t c) {
    c = lower(c);
    if (c < 0xC0) return c;
    static constexpr std::u32string_view letters[] = {U"aàáảãạăằắẳẵặâầấẩẫậ", U"eèéẻẽẹêềếểễệ", U"iìíỉĩị", U"oòóỏõọôồốổỗộơờớởỡợ", U"uùúủũụưừứửữự", U"yỳýỷỹỵ", U"dđ"};
    for (const auto row : letters) if (row.find(c) != std::u32string_view::npos) return row.front();
    return c;
}
/** Shaped like one Vietnamese syllable: "từ", "nghiêng", "khô", but not "sonar" or "TNT". */
bool syllable(std::u32string_view word) {
    std::string base;
    for (const auto c : word) {
        if (c >= 0x300 && c <= 0x36F) continue;
        const auto letter = plain(c);
        if (letter < U'a' || letter > U'z') return false;
        base += static_cast<char>(letter);
    }
    const auto vowel = base.find_first_of("aeiouy");
    if (vowel == std::string::npos || base.size() > 7) return false;
    const auto after = std::min(base.find_first_not_of("aeiouy", vowel), base.size());
    static constexpr std::string_view heads[] = {"", "b", "c", "ch", "d", "g", "gh", "h", "k", "kh", "l", "m", "n", "ng", "ngh", "nh", "p", "ph", "q", "r", "s", "t", "th", "tr", "v", "x"};
    static constexpr std::string_view tails[] = {"", "c", "ch", "m", "n", "ng", "nh", "p", "t"};
    const std::string_view head(base.data(), vowel), tail(base.data() + after, base.size() - after);
    return after - vowel <= 3 && std::find(std::begin(heads), std::end(heads), head) != std::end(heads) &&
           std::find(std::begin(tails), std::end(tails), tail) != std::end(tails);
}
template <std::size_t N> bool one_of(const std::u32string_view (&words)[N], std::u32string_view word) {
    return std::any_of(std::begin(words), std::end(words), [&](auto item) { return same(item, word); });
}
/** Words that link phrases and do not open a repeated term. */
bool linking(std::u32string_view word) {
    static constexpr std::u32string_view words[] = {
        U"của", U"và", U"là", U"các", U"những", U"một", U"trong", U"trên", U"dưới", U"ở", U"do", U"như", U"được", U"bị", U"với", U"để", U"từ", U"tại",
        U"có", U"cho", U"về", U"tới", U"đến", U"vào", U"ra", U"này", U"đó", U"theo", U"bằng", U"hay", U"hoặc", U"thì", U"mà", U"nên", U"người", U"cái",
        U"the", U"of", U"a", U"an", U"and", U"in", U"on", U"to", U"for", U"by", U"with"};
    return one_of(words, word);
}
bool name_particle(std::u32string_view word) {
    static constexpr std::u32string_view words[] = {U"de", U"du", U"von", U"van", U"di", U"da"};
    return one_of(words, word);
}
std::vector<Word> note_words(std::u32string_view note) {
    std::vector<Word> words;
    bool joined = false;
    for (std::size_t i = 0; i < note.size() && words.size() < kNoteWords;) {
        if (!word_scalar(note, i, 0, note.size())) { joined = joined && blank(note[i]); ++i; continue; }
        const auto begin = i;
        while (i < note.size() && word_scalar(note, i, 0, note.size())) ++i;
        words.push_back({begin, i, joined});
        joined = true;
    }
    return words;
}

/** Start of the short quotation that closes at the sign: "Keine Uhr hie!"[54]. `sign` itself when there is none. */
std::size_t quotation(std::u32string_view text, std::size_t floor, std::size_t sign, std::size_t& end) {
    auto close = sign;
    while (close > floor && (blank(text[close - 1]) || text[close - 1] == U'.' || text[close - 1] == U',' || text[close - 1] == U';')) --close;
    if (close == floor) return sign;
    const auto mark = text[--close];
    const auto open = mark == U'"' ? U'"' : mark == 0x201D ? char32_t{0x201C} : mark == 0xBB ? char32_t{0xAB} : U'\0';
    if (!open) return sign;
    std::size_t words = 0;
    for (auto i = close; i > floor; --i) {
        const auto c = text[i - 1];
        if (c == open) {
            if (i - 1 > floor && !blank(text[i - 2]) && text[i - 2] != U'(') return sign;
            end = close;
            while (end > i && (blank(text[end - 1]) || closing(text[end - 1]))) --end;
            return end > i ? i : sign;
        }
        if (c == U'\n') break;
        if (!blank(c) && (i == close || blank(text[i])) && ++words > kLongestQuote) break;
    }
    return sign;
}

}

NoteTerm note_term(std::u32string_view text, std::size_t floor, std::size_t sign, std::u32string_view note) {
    auto end = std::min(sign, text.size());
    for (unsigned steps = 0; end > floor && steps < 5 && (blank(text[end - 1]) || closing(text[end - 1])); ++steps) --end;
    // Words of the phrase that ends at the sign, last word first.
    std::vector<Word> words;
    for (auto i = end; i > floor && words.size() < kLongestTerm;) {
        const auto stop = i;
        while (i > floor && word_scalar(text, i - 1, floor, end)) --i;
        if (i == stop) break;
        words.push_back({i, stop, true});
        while (i > floor && blank(text[i - 1]) && text[i - 1] != U'\n') --i;
    }
    if (words.empty()) return {};
    const auto word = [&](std::size_t i) { return text.substr(words[i].begin, words[i].end - words[i].begin); };

    std::size_t repeated = 0;
    const auto in_note = note_words(note);
    for (std::size_t last = 0; last < in_note.size(); ++last) {
        std::size_t length = 0;
        while (length < words.size() && length <= last) {
            const auto& candidate = in_note[last - length];
            if (!same(word(length), note.substr(candidate.begin, candidate.end - candidate.begin))) break;
            ++length;
            if (!candidate.joined) break;
        }
        // "từ hóa dư" at the very start of the note is the term as it stands; further on, linking words are dropped.
        if (length && length != last + 1) while (length > 1 && linking(word(length - 1))) --length;
        if (length == 1 && linking(word(0))) length = 0;
        repeated = std::max(repeated, length);
    }

    std::size_t length = 1;
    if (capital(word(0).front())) {
        while (length < std::min(words.size(), kLongestName) && (capital(word(length).front()) || name_particle(word(length)))) ++length;
        while (length > 1 && linking(word(length - 1))) --length;  // "Một Jungmann" opens a sentence.
    }
    length = std::max(length, repeated);
    if (!repeated) {
        auto quote_end = sign;
        const auto quote = quotation(text, floor, std::min(sign, text.size()), quote_end);
        if (quote < words[length - 1].begin) return {quote, quote_end, false};
    }
    // One repeated syllable ("lớn") does not tie the note to its words; a repeated name does.
    return {words[length - 1].begin, words.front().end, repeated > 1 || (repeated == 1 && !syllable(word(0)))};
}

}
