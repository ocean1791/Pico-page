#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace pico_page::app_detail {

/** Fork: the words a footnote sign stands for. Books link only the sign, so the term is worked out from the text. */
struct NoteTerm {
    std::size_t begin = 0, end = 0;  // Empty when no word stands before the sign.
    bool in_note = false;            // The note itself names the term.
};

/** `sign` is where the sign starts, `floor` the start of its paragraph. The longest run of words before the sign that
 *  the note repeats is the term; otherwise it is the name, or the one word, before the sign. */
NoteTerm note_term(std::u32string_view text, std::size_t floor, std::size_t sign, std::u32string_view note);

}
