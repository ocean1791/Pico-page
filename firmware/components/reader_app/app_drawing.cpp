#include "app_impl.h"

namespace pico_page {

void ReaderApp::Impl::text(const std::string &value, int x, int top, int size, int max_width,
          std::uint8_t gray, bool bold) {
    text(ui, value, x, top, size, max_width, gray, bold);
}

void ReaderApp::Impl::text(graphics::Font& font, const std::string& value, int x, int top, int size,
          int max_width, std::uint8_t gray, bool bold) {
    size = ui_px(font, size);
    const FontSizeRestore restore(font, &font == &body);
    if (!font.set_pixel_size(size))
        return;
    if (ui_serif && &font == &ui) ui_cjk.set_pixel_size(size);
    const int baseline = top + font.metrics().ascender;
    const auto scalars = decode_utf8(value);
    std::vector<int> widths;
    int total = 0;
    for (auto scalar : scalars) {
        const int width = glyph_face(font, scalar).advance(scalar);
        widths.push_back(width);
        total += width;
    }
    const int ellipsis = font.advance(U'…');
    const bool clipped = total > max_width;
    int used = 0;
    for (std::size_t i = 0; i < scalars.size(); ++i) {
        if (used + widths[i] > (clipped ? max_width - ellipsis : max_width)) {
            font.draw(canvas, U'…', x + used, baseline, gray, bold);
            break;
        }
        glyph_face(font, scalars[i]).draw(canvas, scalars[i], x + used, baseline, gray, bold);
        used += widths[i];
    }
}

int ReaderApp::Impl::title_lines(const std::string &value, int x, int y, int width, int size, bool bold, int max_rows,
                std::uint8_t gray, bool draw, bool centered) {
    return title_lines(ui, value, x, y, width, size, bold, max_rows, gray, draw, centered);
}

int ReaderApp::Impl::title_lines(graphics::Font& font, const std::string &value, int x, int y, int width, int size,
                                bool bold, int max_rows, std::uint8_t gray, bool draw, bool centered) {
    size = ui_px(font, size);
    const FontSizeRestore restore(font, &font == &body);
    if (!font.set_pixel_size(size)) return 0;
    if (ui_serif && &font == &ui) ui_cjk.set_pixel_size(size);
    const auto metrics = font.metrics();
    const auto advance_of = [&](char32_t c) { return glyph_face(font, c).advance(c); };
    const int line_height = &font == &ui ? size + 8 : std::max(size + 8, metrics.ascender + metrics.descender);
    const auto scalars = decode_utf8(value);
    const auto closing = [](char32_t c) {
        return std::u32string_view(U"，。！？、：；）】》」』〉’”﹐﹑﹒﹔﹕﹖﹗﹚﹜﹞｡､｣,.!?;:)]}»").find(c) != std::u32string_view::npos;
    };
    std::size_t begin = 0;
    int rows = 0;
    for (; begin < scalars.size() && rows < max_rows; ++rows) {
        std::size_t end = begin;
        int used = 0;
        while (end < scalars.size()) {
            const int advance = advance_of(scalars[end]), run = run_width(font, scalars, end);
            if (end > begin && (used + advance > width ||
                (rows + 1 < max_rows && run <= width && used + run > width))) break;
            if (used + advance > width) break;
            used += advance;
            ++end;
        }
        const bool ellipsis = rows + 1 == max_rows && end < scalars.size();
        if (ellipsis) {
            const int mark = font.advance(U'…');
            while (end > begin && used + mark > width) used -= advance_of(scalars[--end]);
        } else if (end < scalars.size()) {
            while (end > begin + 1 && closing(scalars[end])) --end;
        }
        int row_width = ellipsis ? font.advance(U'…') : 0;
        if (centered) for (auto i = begin; i < end; ++i) row_width += advance_of(scalars[i]);
        int offset = centered ? std::max(0, (width - row_width) / 2) : 0;
        const int baseline = y + metrics.ascender + rows * line_height;
        for (auto i = begin; i < end; ++i) {
            if (draw) glyph_face(font, scalars[i]).draw(canvas, scalars[i], x + offset, baseline, gray, bold);
            offset += advance_of(scalars[i]);
        }
        if (ellipsis && draw) font.draw(canvas, U'…', x + offset, baseline, gray, bold);
        if (ellipsis || end == begin) { ++rows; break; }
        begin = end;
    }
    return rows ? metrics.ascender + metrics.descender + (rows - 1) * line_height : 0;
}

std::pair<std::uint64_t, std::uint64_t> ReaderApp::Impl::estimated_position(std::size_t index, const sync::PartPosition &at) const {
    const auto &spine = document.spine();
    const std::uint64_t size = at.part_scalars, end = std::min(at.offset, at.part_scalars);
    std::uint64_t read = 0, total = 0;
    for (std::size_t i = 0; i < spine.size(); ++i) {
        if (!spine[i].linear) continue;
        total += spine[i].bytes;
        if (i < index) read += spine[i].bytes;
        else if (i == index && size) {
            if (txt_name(book_path)) {
                const auto &offsets = document.metadata().txt_offsets;
                std::uint64_t begin = static_cast<std::uint64_t>(at.part) * kTxtPartBytes, span = kTxtPartBytes;
                if (at.part + 1 < offsets.size()) {
                    begin = offsets[at.part];
                    span = offsets[at.part + 1] - begin;
                }
                begin = std::min<std::uint64_t>(begin, spine[i].bytes);
                span = std::min<std::uint64_t>(span, spine[i].bytes - begin);
                read += begin + span * end / size;
                continue;
            }
            const std::uint64_t parts = at.part + (at.last_part ? 1 : 2);
            const std::uint64_t within = at.part * size + end;
            read += spine[i].bytes * within / (parts * size);
        }
    }
    return {read, total};
}

ReaderApp::Impl::Folio ReaderApp::Impl::folio() const {
    const auto& spine = document.spine();
    if (chapter_index >= spine.size() || !spine[chapter_index].linear || chapter_index >= chapter_pages.size()) return {};
    const auto pages_in = [](const PageIndices::value_type& parts) {
        std::uint64_t pages = 0;
        for (const auto& starts : parts) pages += starts.size();
        return pages;
    };
    std::uint64_t counted_bytes = 0, counted_pages = 0;
    for (std::size_t i = 0; i < spine.size(); ++i)
        if (spine[i].linear && counted[i]) { counted_bytes += spine[i].bytes; counted_pages += pages_in(chapter_pages[i]); }
    if (counted_pages < 4) {
        // Nothing measured yet: a full page of Latin or CJK text at this size, with its markup.
        const int size = std::max(1, settings.font_size_px);
        const int columns = std::max(1, (684 - 2 * settings.margin_x_px) * 2 / size);
        const int rows = std::max(1, static_cast<int>((reading_bottom(settings) - reading_top(settings)) / (size * std::max(1.0, static_cast<double>(settings.line_height)))));
        counted_pages = 1; counted_bytes = static_cast<std::uint64_t>(columns) * rows * 11 / 10;
    }
    const auto estimate = [&](std::uint64_t bytes) { return (bytes * counted_pages + counted_bytes / 2) / std::max<std::uint64_t>(1, counted_bytes); };
    Folio at;
    at.exact = at.exact_total = true;
    std::uint64_t before = 0, total = 0;
    for (std::size_t i = 0; i < spine.size(); ++i) {
        if (!spine[i].linear) continue;
        const auto pages = counted[i] ? pages_in(chapter_pages[i]) : std::max<std::uint64_t>(1, estimate(spine[i].bytes));
        if (i < chapter_index) { before += pages; at.exact &= counted[i]; }
        total += pages; at.exact_total &= counted[i];
    }
    const auto& parts = chapter_pages[chapter_index];
    std::uint64_t within = 0;
    // Pages are counted in order, so the counted part of this chapter is already exact.
    if (chapter.part < parts.size() && !parts[chapter.part].empty() &&
        (counted[chapter_index] || chapter.part + 1 < parts.size() || parts[chapter.part].back() >= page.start)) {
        for (std::uint32_t part = 0; part < chapter.part; ++part) within += parts[part].size();
        const auto& starts = parts[chapter.part];
        within += static_cast<std::uint64_t>(std::max<std::ptrdiff_t>(1,
            std::upper_bound(starts.begin(), starts.end(), static_cast<std::uint32_t>(page.start)) - starts.begin()));
    } else {
        at.exact = false;
        std::uint64_t earlier = 0;
        for (std::size_t i = 0; i < chapter_index; ++i) if (spine[i].linear) earlier += spine[i].bytes;
        const auto read = estimated_position(page.start).first;
        within = 1 + estimate(read > earlier ? read - earlier : 0);
    }
    at.page = static_cast<std::uint32_t>(before + within);
    at.total = static_cast<std::uint32_t>(std::max(total, before + within));
    return at;
}

void ReaderApp::Impl::reading_header(bool panel) {
    canvas.fill_rect(0, 0, 684, 104, 15);
    const auto back_label = panel ? tr("‹ 正文") : tr("‹ 书库");
    int chapter_left = 32 + std::max(100, text_width(back_label, 28) + 16);
    if (panel) text(back_label, 28, 32, 28, chapter_left - 32);
    else if (!screen_home_visible()) chapter_left = 32;
    else {
        // Round home button, as on the other screens.
        ring(64, 52, 30, 2);
        ui_icon(ui_icons::kHome, 64, 52, 1, ui_icons::kSize, picco() ? kPiccoBar : 15);
        chapter_left = 132;
    }
    if (panel || screen_home_visible()) hits.push_back({0, 0, chapter_left - 4, 104, panel ? Back : Library});
    const bool tools_open = view == View::Tools;
    constexpr int device_column_width = 96;
    constexpr int top_row_center = 33, bottom_row_center = 76;
    const int right = tools_open ? bookmark_cell_left - device_column_width : 660;
    text(body, dotted_label(chapter_label()), chapter_left, top_for_middle(body, 30, top_row_center, true),
         30, right - chapter_left, 1, true);
    const auto progress = tools_open ? trf("已读 {percent}", {{"percent", book_percent()}}) : " · " + book_percent();
    const int progress_width = text_width(progress, 22);
    const int title_gap = tools_open ? 22 : 0;
    const auto title = reading_footer::display_label(document.metadata().title);
    bool use_body_font = !tools_open;
    if (tools_open) {
        for (const auto scalar : decode_utf8(title)) {
            if (ui.missing(scalar) && body.contains(scalar)) {
                use_body_font = true;
                break;
            }
        }
    }
    auto& title_font = use_body_font ? body : ui;
    const int title_width = std::clamp(right - chapter_left - progress_width - title_gap,
                                       0, text_width(title_font, title, 22));
    if (title_width > 0)
        text(title_font, title, chapter_left, top_for_middle(title_font, 22, bottom_row_center),
             22, title_width, 3);
    text(progress, chapter_left + (title_width ? title_width + title_gap : 0),
         top_for_middle(ui, 22, bottom_row_center), 22, progress_width, 3);
    if (tools_open) {
        const int column_left = bookmark_cell_left - device_column_width;
        center(reading_footer::clock(std::time(nullptr), settings.timezone_offset_minutes),
               column_left, top_for_middle(ui, 22, top_row_center),
               device_column_width, 22, 3);
        draw_battery_icon(column_left + device_column_width / 2, bottom_row_center);
        const bool present = !page_bookmarks().empty();
        if (picco()) for (int y = 16; y < 88; y += 4) canvas.fill_rect(bookmark_cell_left, y, 2, 2, kPiccoRule);
        else canvas.line(bookmark_cell_left, 16, bookmark_cell_left, 87, 12, 2);
        bar_dots(-4, 102);  // Fork: before the ribbon, whose inside stays clean paper.
        // Fork: icon only, larger and centred in the header, with a 3 px outline; the whole cell stays tappable.
        if (picco()) bookmark_ribbon(bookmark_cell_left + (684 - bookmark_cell_left) / 2, 26, 52, present, 16, 14, 3);
        else {
            bookmark_ribbon(bookmark_cell_left + 50, 14, 38, present);
            center(present ? tr("删书签") : tr("加书签"), bookmark_cell_left, 62, 684 - bookmark_cell_left, 20);
        }
        hits.push_back({bookmark_cell_left, 0, 684 - bookmark_cell_left, 104, BookmarkToggle});
    }
    if (!tools_open) bar_dots(-4, 102);
    if (picco()) dotted_rule(0, 683, 102, kPiccoRule);  // Fork: light dotted edge under the reading header.
    else canvas.line(0, 103, 683, 103, 1, 3);
}

void ReaderApp::Impl::tool_icon(int id, int cx, int cy, std::uint8_t gray, std::uint8_t background) {
    const std::uint8_t* icon = id == Contents || id == ContentsTab ? ui_icons::kList : id == Typography ? ui_icons::kTextAa
        : id == BookmarksTab ? ui_icons::kBookmark
        : id == Sync ? ui_icons::kRefresh : id == Refresh ? ui_icons::kSliders : ui_icons::kContrast;
    ui_icon(icon, cx, cy, gray, ui_icons::kSize, background);
}

}
