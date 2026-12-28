#include "app_impl.h"
#include "clock_panel.h"

namespace pico_page {

void ReaderApp::Impl::load_library_font(const std::string& path) {
    if (controlled_storage && body.valid() && !font_fallback && effective_font == path && effective_weight == "regular") {
        library_font.close();
        library_font_path = path; library_uses_body = true; library_font_reload = false;
        return;
    }
    if (library_font_path == path && controlled_storage && !library_font_reload && !library_uses_body &&
        !library_font.has_io_error()) return;
    library_uses_body = false; library_font_reload = false;
    library_font_path = path;
    if (!open_reading_font(library_font, root + "/" + path)) library_font.close();
}

void ReaderApp::Impl::load_fonts(const ReaderSettings *preview) {
    const auto &selected = preview ? *preview : settings;
    const bool author_weight = selected.original_epub && !txt_name(book_path);
    const std::string weight = author_weight ? "regular" : selected.font_weight;
    const auto resolved = author_weight ? selected.font : weight_font(selected);
    weight_unavailable = weight == "light" && !light_available(selected);
    const auto tag = weight == "bold" ? "-Bold." : weight == "medium" ? "-Medium." : weight == "light" ? "-Light." : "-Regular.";
    const bool native_weight = resolved.find(tag) != std::string::npos;
    const bool weighted_base = resolved.find("-Bold.") != std::string::npos || resolved.find("-Medium.") != std::string::npos || resolved.find("-Light.") != std::string::npos;
    weight_unavailable = weight_unavailable || (weight != "regular" && !native_weight && weighted_base);
    body.set_synthetic_weight(native_weight || weight_unavailable ? 0 : weight == "bold" ? 2 : weight == "medium" ? 1 : 0);
    if (effective_font == resolved && body.valid() && controlled_storage) {
        if (effective_weight != weight) { clear_body_cache(); clear_prefetch(); }
        effective_weight = weight;
        if (!library_font_path.empty()) load_library_font(library_font_path);
        return;
    }
    const bool replacing_failed_font = !preview && has_book() && !effective_font.empty() && !body.valid();
    clear_body_cache();
    clear_prefetch();
    font_identity.clear();
    font_scan.reset();
    font_fallback = false;
    builtin_body = false;
    const std::string path = root + "/" + resolved;
    if (!open_reading_font(body, path)) {
        if (!body.open(root + "/Fonts/LXGWWenKai-Regular.ttf")) {
            body.open_fallback();
            builtin_body = true;
        }
        font_fallback = true;
    }
    if (!builtin_body) {
        body.cache_reading_tables([](std::size_t bytes) {
#ifdef ESP_PLATFORM
            return heap_caps_get_free_size(MALLOC_CAP_SPIRAM) >= bytes + 1536U * 1024 &&
                   heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) >= bytes;
#else
            static_cast<void>(bytes);
            return true;
#endif
        });
    }
    effective_font = resolved;
    effective_weight = weight;
    if (replacing_failed_font) {
        clear_page_history();
        reset_pages();
    }
    if (!library_font_path.empty()) load_library_font(library_font_path);
}

void ReaderApp::Impl::draw_font_picker() {
    const bool unavailable = font_fallback || weight_unavailable;
    canvas.fill_rect(0, 500, 684, 716, 15);
    canvas.line(0, 500, 683, 500, picco() ? kPiccoRule : 1, 2);
    if (picco()) close_outside(500);
    const int strip_text_top = picco() ? top_for_middle(ui, 24, 526) : 514;
    text(tr("预览 · 尚未应用"), 36, strip_text_top, 24, 350, 3);
    const auto choices = picker_fonts();
    const auto& chosen = heading_picker ? draft.heading_font : draft.font;
    const auto& applied = heading_picker ? edit_snapshot.config.settings.heading_font : edit_snapshot.config.settings.font;
    const auto label = heading_picker ? heading_font_name(chosen) : font_name(chosen);
    const auto width = std::min(220, text_width(label, 24));
    text(label, 648 - width, strip_text_top, 24, width, 3);
    if (picco()) { dotted_rule(0, 683, 550, kPiccoRule); bar_dots(501, 550); }
    else canvas.line(0, 550, 683, 550, 1, 2);
    text(tr(heading_picker ? "章节标题字体" : "选择字体"), 36, 576, 32, 350, 1, true);
    const auto count = trf("共 {count} 款", {{"count", std::to_string(choices.size())}});
    text(count, 648 - text_width(count, 24), 582, 24, 220);
    const auto pages = std::max<std::size_t>(1, (choices.size() + fonts_per_screen - 1) / fonts_per_screen);
    font_picker_page = std::min(font_picker_page, pages - 1);
    for (std::size_t row = 0; row < fonts_per_screen; ++row) {
        const auto index = font_picker_page * fonts_per_screen + row;
        if (index >= choices.size()) break;
        const int y = 624 + static_cast<int>(row) * 90;
        const auto& path = choices[index];
        const bool current = path == applied;
        auto name = heading_picker ? heading_font_name(path) : font_name(path);
        if (path.find('/') != std::string::npos && name != basename(path)) {
            if (path.find("-Light.") != std::string::npos) name += tr(" · 细");
            else if (path.find("-Medium.") != std::string::npos) name += tr(" · 中粗");
            else if (path.find("-Bold.") != std::string::npos) name += tr(" · 粗");
        }
        file_choice(FontEntryBase + static_cast<int>(index), name, "", y, path == chosen, current ? tr("当前使用") : nullptr);
    }
    constexpr int pagination_top = 1008, pagination_height = 88, page_number_size = 24;
    const int page_number_top = top_for_middle(ui, page_number_size, pagination_top + pagination_height / 2);
    if (font_picker_page) button(Prev, tr("上一页"), 36, pagination_top, 216, pagination_height);
    else disabled_button(tr("上一页"), 36, pagination_top, 216, pagination_height);
    center(std::to_string(font_picker_page + 1) + " / " + std::to_string(pages), 252, page_number_top, 180, page_number_size);
    if (font_picker_page + 1 < pages) button(Next, tr("下一页"), 432, pagination_top, 216, pagination_height);
    else disabled_button(tr("下一页"), 432, pagination_top, 216, pagination_height);
    const int left = picco() ? 30 : 24, card_width = picco() ? 306 : 312;  // Fork: in line with the rows above.
    button(FontCancel, tr("取消"), left, 1104, card_width, 96);
    if (!unavailable) button(FontAccept, tr("选用此字体"), 348, 1104, card_width, 96, true);
    else disabled_button(tr("选用此字体"), 348, 1104, card_width, 96);
}

void ReaderApp::Impl::font_picker_control(int id) {
    if (id == FontCancel || id == Back) cancel_font_picker();
    else if (id == FontAccept) {
        if (font_fallback || weight_unavailable) return;
        font_picker_open = heading_picker = false;
        draw_typography();
    } else if (id == Prev || id == Next) {
        const auto pages = (picker_fonts().size() + fonts_per_screen - 1) / fonts_per_screen;
        if (id == Prev && font_picker_page) --font_picker_page;
        else if (id == Next && font_picker_page + 1 < pages) ++font_picker_page;
        else return;
        hits.clear();
        draw_font_picker();
    } else if (id >= FontEntryBase && id < FontAccept) {
        const auto index = static_cast<std::size_t>(id - FontEntryBase);
        const auto choices = picker_fonts();
        auto& target = heading_picker ? draft.heading_font : draft.font;
        if (index >= choices.size() || target == choices[index]) return;
        target = choices[index];
        if (!heading_picker) draft.font_weight = "regular";
        reset_overrides = false;
        draw_typography();
    } else return;
    overlay();
}


void ReaderApp::Impl::change_epub_layout() {
    if (txt_name(book_path)) return;
    draft.original_epub = !draft.original_epub;
    reset_overrides = false;
    typography_preview.reset();
    typography_preview_failed = false;
    if (draft.original_epub == settings.original_epub) { draw_typography(); return; }

    Anchor anchor;
    if (!chapter.anchor_at(static_cast<std::uint32_t>(offset), anchor)) {
        typography_preview_failed = true;
        draw_typography(false);
        return;
    }
    if (!async_content) {
        Chapter preview;
        std::uint32_t position = 0;
        std::string detail;
        TypographyPreview prepared;
        const auto holds = [&](const Chapter& candidate) { return candidate.offset_for(anchor, position); };
        if (find_content(store, document, chapter_index, preview, detail,
                         draft.original_epub ? ChapterLoad::Original : ChapterLoad::Reading, holds, {}, &prepared.cache)) {
            prepared.fonts = prepare_embedded_fonts(store, document, preview, prepared.fonts_stable);
            prepared.chapter = std::move(preview);
            typography_preview = std::move(prepared);
            typography_preview_offset = position;
        } else typography_preview_failed = true;
        draw_typography();
        return;
    }
    auto reader = std::move(chapter_session);
    const auto reader_bytes = chapter_stream_bytes;
    abandon_content();
    yield_counting_session();
    release_counting();
    chapter_session = reader ? std::move(reader) : std::make_shared<ChapterSession>();
    chapter_stream_bytes = reader_bytes;
    const auto request_storage = std::make_unique<ContentJob::Request>(); auto& request = *request_storage;
    request.kind = ContentJob::Kind::Chapter; request.target = ContentJob::Target::Anchor;
    request.root = root; request.path = root + "/" + book_path; request.identity = document.metadata();
    request.book_index = verified_reader_index();
    request.chapter = chapter_index; request.anchor = std::move(anchor);
    request.chapter_session = chapter_session;
    request.layout.original_epub = draft.original_epub; request.preview = true;
    request.generation = foreground_generation;
    pending_content = std::move(request);
    loading(tr("正在准备排版预览…"));
    clear_body_cache();
    covers.clear();
    trim_glyph_caches_for_free_memory(2U * 1024 * 1024);
}

void ReaderApp::Impl::draw_typography(bool prepare_images) {
    view = View::Typography;
    hits.clear();
    canvas.clear();
    load_fonts(&draft);
    const auto spec = reading_layout(draft, false);
    const bool mode_changed = draft.original_epub != settings.original_epub;
    const bool preview_ready = !mode_changed || typography_preview.has_value();
    const Chapter& source = typography_preview && mode_changed ? typography_preview->chapter : chapter;
    auto start = mode_changed ? typography_preview_offset : offset;
    if (preview_ready && font_picker_open && heading_picker) {
        // Fork: show the chapter opening, otherwise a new title font has nothing to appear on.
        std::size_t opening = 0;
        for (const auto offset : source.toc_breaks) if (offset <= start) opening = std::max<std::size_t>(opening, offset);
        start = pico_page::readable_offset(source, opening, spec.original_epub);
    }
    if (preview_ready && spec.original_epub) start = restore_readable_offset(source, start);
    const bool reuse_body = !mode_changed && body_reusable(start, spec);
    const auto preview = reuse_body ? page : !preview_ready ? graphics::Page{} : plan_page(source, start, spec);
    if (reuse_body) {
        canvas = *body_canvas;
    } else if (!preview_ready) {
        text(typography_preview_failed ? tr("排版预览无法准备") : tr("排版预览尚未就绪"), 36, 96, 28);
    } else if (!prepare_images && !preview.images.empty()) {
        text(tr("预览暂不可用"), 36, 96, 28);
    } else if (async_content && !image_prepared && preview.error.empty() && !preview.images.empty()) {
        begin_image(start, preview, true);
        text(tr("正在准备图片…"), 36, 300, 26, 400, 3);
        button(Dismiss, tr("取消"), 262, 368, 160, 64, false, 24);
        loading_cancel = hits.back();
    } else {
        if (!preview.error.empty() || !draw_page_content(preview, spec, false, &fonts_for(source)))
            text(tr("预览暂不可用"), 36, 96, 28);
    }
    const int panel_top = font_picker_open ? 500 : typography_strip_top();
    for (const auto& line : preview.lines)
        if (line.top < panel_top && line.bottom > panel_top) canvas.fill_rect(0, line.top, 684, panel_top - line.top, 15);
    if (font_picker_open) {
        if (font_fallback || weight_unavailable) {
            int clear_top = 430;
            for (const auto& line : preview.lines)
                if (line.top < clear_top && line.bottom > 430) clear_top = line.top;
            canvas.fill_rect(0, clear_top, 684, 500 - clear_top, 15);
            note(font_fallback ? tr("所选字体不可用，预览使用替代字体。") : tr(kWeightUnavailableNotice), 446);
        }
        draw_font_picker();
        return;
    }
    const bool changed = typography_changed();
    const bool txt = txt_name(book_path);
    canvas.fill_rect(0, panel_top, 684, 1216 - panel_top, 15);
    tabs(typography_tabs_top(), Typography);
    if (!picco()) canvas.fill_rect(24, panel_top + 5, 636, 44, 15);
    const int strip_text_top = top_for_middle(ui, 24, panel_top + panel_strip / 2);
    text(changed ? tr("预览 · 尚未应用") : picco() ? tr("当前排版") : tr("当前排版 · 此书"), 36, strip_text_top, 24, 340, 3);
    // Fork: no close button; a tap outside the sheet closes it, so the reset takes the right edge.
    const int defaults_width = picco() ? text_width(tr("恢复默认"), 24) : 96, defaults_left = picco() ? 648 - defaults_width : 420;
    text(tr("恢复默认"), defaults_left, strip_text_top, 24, defaults_width);
    hits.insert(hits.begin(), {defaults_left - 20, panel_top, defaults_width + (picco() ? 56 : 40), panel_strip, Defaults});
    if (picco()) bar_dots(panel_top + 1, panel_top + panel_strip);
    else text(changed ? tr("放弃修改") : tr("收起"), changed ? 540 : 600, strip_text_top, 24, 120);

    const int style_top = typography_style_top();
    if (picco()) {
    } else if (txt) {
        panel_choice_card(TxtKeepLineBreaks, tr("保留换行"), panel_card_left, style_top, !draft.txt_reflow);
        panel_choice_card(TxtReflowParagraphs, tr("重排段落"), panel_card_right, style_top, draft.txt_reflow);
    } else {
        panel_choice_card(EpubLayoutOriginal, tr("原书排版"), panel_card_left, style_top, draft.original_epub);
        panel_choice_card(EpubLayoutUnified, tr("统一排版"), panel_card_right, style_top, !draft.original_epub);
    }

    if (picco()) {
        // Picco typography sheet: list rows with round steppers, two pages.
        constexpr int row_height = 80;
        int y = style_top;
        const auto nav_row = [&](int id, const std::string& label, const std::string& value) {
            text(label, 36, top_for_middle(ui, 26, y + row_height / 2), 26, 300);
            const int w = std::min(260, text_width(value, 22));
            text(value, 610 - w, top_for_middle(ui, 22, y + row_height / 2), 22, w, 3);
            ui_icon(ui_icons::kCaretRight, 638, y + row_height / 2, 1);
            dotted_rule(36, 647, y + row_height - 2);
            hits.push_back({24, y, 636, row_height, id});
            y += row_height;
        };
        const auto switch_row = [&](int id, const std::string& label, bool on) {
            text(label, 36, top_for_middle(ui, 26, y + row_height / 2), 26, 400);
            pill_switch(648, y + row_height / 2, on);
            dotted_rule(36, 647, y + row_height - 2);
            hits.push_back({24, y, 636, row_height, id});
            y += row_height;
        };
        const auto step = [&](const std::string& label, const std::string& value, int less, int more, bool can_less, bool can_more) {
            stepper_row(y, row_height, label, value, less, more, can_less, can_more);
            y += row_height;
        };
        const bool light_floor = draft.font_weight == (light_available(draft) ? "light" : "regular");
        // Fork (C1): a preset row first, then the main controls; finer settings follow on later pages.
        std::vector<std::function<void()>> rows;
        rows.push_back([&] {
            const char* names[] = {"紧凑", "适中", "宽松"};
            const int ids[] = {TypoPresetCompact, TypoPresetBalanced, TypoPresetAiry};
            constexpr int gap = 12, width = (612 - 2 * gap) / 3;
            for (int i = 0; i < 3; ++i) {
                const int x = 36 + i * (width + gap);
                const bool on = preset_matches(draft, kTypoPresets[i], spec.original_epub);
                if (on) rounded_rect(x, y + 12, width, row_height - 24, (row_height - 24) / 2, 0, kPiccoSelect, true);
                rounded_rect(x, y + 12, width, row_height - 24, (row_height - 24) / 2, 2, kPiccoEdge, false);
                center(tr(names[i]), x, top_for_middle(ui, 24, y + row_height / 2), width, 24, 1);
                hits.push_back({x, y, width, row_height, ids[i]});
            }
            y += row_height;
        });
        rows.push_back([&] {
            if (txt) nav_row(draft.txt_reflow ? TxtKeepLineBreaks : TxtReflowParagraphs, tr("换行"), draft.txt_reflow ? tr("重排段落") : tr("保留换行"));
            else nav_row(draft.original_epub ? EpubLayoutUnified : EpubLayoutOriginal, tr("排版"), draft.original_epub ? tr("原书排版") : tr("统一排版"));
        });
        rows.push_back([&] { nav_row(FontChoice, tr("字体"), font_name(draft.font)); });
        rows.push_back([&] {
            step(tr("字号"), std::to_string(draft.font_size_px), FontSizeLess, FontSizeMore,
                 draft.font_size_px > kReaderFontSizeMinPx, draft.font_size_px < kReaderFontSizeMaxPx);
        });
        if (!spec.original_epub)
            rows.push_back([&] {
                step(tr("行距"), decimal(draft.line_height), LineHeightLess, LineHeightMore,
                     draft.line_height > 1.35001, draft.line_height < 1.64999);
            });
        if (!txt && !spec.original_epub) rows.push_back([&] { switch_row(BookOpeningToggle, tr("书籍式章首"), draft.book_opening); });
        if (!txt) rows.push_back([&] { nav_row(HeadingFontChoice, tr("章节标题字体"), heading_font_name(draft.heading_font)); });
        // Fork: the three margins stand together.
        rows.push_back([&] {
            step(tr("左右边距"), std::to_string(draft.margin_x_px), MarginLess, MarginMore,
                 draft.margin_x_px > kReaderMarginMinPx, draft.margin_x_px < kReaderMarginMaxPx);
        });
        rows.push_back([&] {
            step(tr("上边距"), std::to_string(draft.margin_top_px), MarginTopLess, MarginTopMore,
                 draft.margin_top_px > kReaderMarginTopMinPx, draft.margin_top_px < kReaderMarginYMaxPx);
        });
        rows.push_back([&] {
            step(tr("下边距"), std::to_string(draft.margin_bottom_px), MarginBottomLess, MarginBottomMore,
                 draft.margin_bottom_px > kReaderMarginBottomMinPx, draft.margin_bottom_px < kReaderMarginYMaxPx);
        });
        rows.push_back([&] {
            if (spec.original_epub) {
                const int adjustment = draft.original_weight_adjustment;
                step(tr("字重"), adjustment < 0 ? tr("稍细") : adjustment > 0 ? tr("稍粗") : tr("按原书"),
                     OriginalWeightLess, OriginalWeightMore, adjustment > -1, adjustment < 1);
            } else step(tr("字重"), weight_name(draft.font_weight), FontWeightLess, FontWeightMore, !light_floor, draft.font_weight != "bold");
        });
        if (!spec.original_epub) {
            rows.push_back([&] {
                step(tr("段距"), decimal(draft.paragraph_gap_lines), GapLess, GapMore,
                     draft.paragraph_gap_lines > 0.00001, draft.paragraph_gap_lines < 0.99999);
            });
            rows.push_back([&] { step(tr("首行缩进"), std::to_string(draft.indent_chars), IndentLess, IndentMore, draft.indent_chars > 0, draft.indent_chars < 2); });
            rows.push_back([&] { switch_row(AlignmentToggle, tr("两端对齐"), draft.justify); });
        }
        rows.push_back([&] { switch_row(FullscreenToggle, tr("全屏阅读"), draft.fullscreen_reading); });
        if (draft.fullscreen_reading) rows.push_back([&] { switch_row(PageNumberToggle, tr("页脚页码"), draft.page_number); });
        if (!txt) rows.push_back([&] { switch_row(PageNotesToggle, tr("页底注释"), draft.page_notes); });
        const int pager_row_top = 1128 - 8 - 64;
        const std::size_t per_page = std::max<std::size_t>(1, static_cast<std::size_t>((pager_row_top - style_top) / row_height));
        const std::size_t pages = (rows.size() + per_page - 1) / per_page;
        typography_page = std::min(typography_page, pages - 1);
        for (std::size_t i = typography_page * per_page; i < rows.size() && i < (typography_page + 1) * per_page; ++i) rows[i]();
        // Pager row: ^ n/2 v
        const int pager_top = 1128 - 8 - 64;
        ui_icon(ui_icons::kCaretUp, 72, pager_top + 32, typography_page ? 1 : 5);
        center(std::to_string(typography_page + 1) + "/" + std::to_string(pages), 205, top_for_middle(ui, 20, pager_top + 32), 274, 20, 3);
        ui_icon(ui_icons::kCaretDown, 612, pager_top + 32, typography_page + 1 < pages ? 1 : 5);
        if (typography_page) hits.push_back({0, pager_top, 205, 64, TypoPrev});
        if (typography_page + 1 < pages) hits.push_back({479, pager_top, 205, 64, TypoNext});
        constexpr int left = 30, card_width = 306, right = 348;  // The pills line up with the rows above.
        const int actions_top = typography_actions_top, action_height = typography_action_height;
        if (!font_fallback && !weight_unavailable && !mode_changed && draft.txt_reflow == settings.txt_reflow)
            button(Scope, tr("设为阅读默认"), left, actions_top, card_width, action_height);
        else disabled_button(tr("设为阅读默认"), left, actions_top, card_width, action_height);
        const bool layout_mode_changed = mode_changed || draft.txt_reflow != settings.txt_reflow;
        const bool mode_preview_valid = !layout_mode_changed || (preview_ready && preview.error.empty() && preview.end > preview.start);
        if (font_fallback || weight_unavailable || !mode_preview_valid) disabled_button(tr("无法应用"), right, actions_top, card_width, action_height);
        else if (changed) button(Apply, tr("应用到此书"), right, actions_top, card_width, action_height, true);
        else button(Back, tr("完成"), right, actions_top, card_width, action_height);
        return;
    }
    constexpr int card_width = panel_card_width, zone_width = 64;
    const int card_height = typography_card_height;
    const auto card_text = [&](int x, int y, const std::string& label, const std::string& value, int width) {
        text(label, x + 20, top_for_middle(ui, 24, y + 28), 24, width, 3);
        text(value, x + 20, top_for_middle(ui, 28, y + 60), 28, width, 1, true);
    };
    const auto stepper_card = [&](int x, int y, const std::string& label, const std::string& value,
                                  int less_id, int more_id, bool can_less, bool can_more) {
        outline(x, y, card_width, card_height, 2);
        card_text(x, y, label, value, card_width - 2 * zone_width - 28);
        const int less_x = x + card_width - 2 * zone_width, more_x = x + card_width - zone_width;
        // Fork: round −/+ buttons.
        const int cy = y + card_height / 2, radius = std::min(zone_width, card_height) / 2 - 10;
        ring(less_x + zone_width / 2, cy, radius, 2, can_less ? 1 : 5);
        ring(more_x + zone_width / 2, cy, radius, 2, can_more ? 1 : 5);
        ui_icon(ui_icons::kMinus, less_x + zone_width / 2, cy, can_less ? 1 : 5);
        ui_icon(ui_icons::kPlus, more_x + zone_width / 2, cy, can_more ? 1 : 5);
        if (can_less) hits.push_back({less_x, y, zone_width, card_height, less_id});
        if (can_more) hits.push_back({more_x, y, zone_width, card_height, more_id});
    };
    const auto toggle_card = [&](int x, int y, int width, int id, const char* label, const char* value) {
        outline(x, y, width, card_height, 2);
        if (width == card_width) {
            const std::string hint = tr("点按切换");
            const int hint_width = text_width(hint, 20);
            card_text(x, y, label, value, width - hint_width - 56);
            text(hint, x + width - 20 - hint_width, top_for_middle(ui, 20, y + card_height / 2), 20, hint_width, 3);
        } else {
            center(label, x + 8, top_for_middle(ui, 24, y + 28), width - 16, 24, 3);
            center(value, x + 8, top_for_middle(ui, 26, y + 60), width - 16, 26, 1, true);
        }
        hits.push_back({x, y, width, card_height, id});
    };
    const bool lightest_weight = draft.font_weight == (light_available(draft) ? "light" : "regular");
    const auto size_card = [&](int x, int y) {
        stepper_card(x, y, tr("字号"), std::to_string(draft.font_size_px) + " px", FontSizeLess, FontSizeMore,
                     draft.font_size_px > kReaderFontSizeMinPx, draft.font_size_px < kReaderFontSizeMaxPx);
    };
    const auto margin_card = [&](int x, int y) {
        stepper_card(x, y, tr("页边距"), std::to_string(draft.margin_x_px) + " px", MarginLess, MarginMore,
                     draft.margin_x_px > kReaderMarginMinPx, draft.margin_x_px < kReaderMarginMaxPx);
    };
    constexpr int left = panel_card_left, right = panel_card_right;
    const int pitch = typography_card_pitch;
    const int row = typography_cards_top();
    panel_navigation_card(FontChoice, tr("字体"), font_name(draft.font), left, row, card_width);
    size_card(right, row);
    const auto fullscreen = draft.fullscreen_reading ? tr("开") : tr("关");
    if (spec.original_epub) {
        margin_card(left, row + pitch);
        toggle_card(right, row + pitch, card_width, FullscreenToggle, tr("全屏阅读"), fullscreen);
        const int adjustment = draft.original_weight_adjustment;
        stepper_card(left, row + 2 * pitch, tr("字重"),
                     adjustment < 0 ? tr("稍细") : adjustment > 0 ? tr("稍粗") : tr("按原书"),
                     OriginalWeightLess, OriginalWeightMore, adjustment > -1, adjustment < 1);
        text(tr("行距、段距和首行缩进按原书"), 36, top_for_middle(ui, 24, 1098), 24, 612, 3);
    } else {
        stepper_card(left, row + pitch, tr("字重"), weight_name(draft.font_weight), FontWeightLess, FontWeightMore,
                     !lightest_weight, draft.font_weight != "bold");
        stepper_card(right, row + pitch, tr("行距"), decimal(draft.line_height), LineHeightLess, LineHeightMore,
                     draft.line_height > 1.35001, draft.line_height < 1.64999);
        margin_card(left, row + 2 * pitch);
        stepper_card(right, row + 2 * pitch, tr("段距"), decimal(draft.paragraph_gap_lines) + tr(" 行"), GapLess, GapMore,
                     draft.paragraph_gap_lines > 0.00001, draft.paragraph_gap_lines < 0.99999);
        stepper_card(left, row + 3 * pitch, tr("首行缩进"), std::to_string(draft.indent_chars) + tr(" 字"), IndentLess, IndentMore,
                     draft.indent_chars > 0, draft.indent_chars < 2);
        constexpr int fullscreen_width = 168, toggle_gap = 12;
        toggle_card(right, row + 3 * pitch, fullscreen_width, FullscreenToggle, tr("全屏阅读"), fullscreen);
        toggle_card(right + fullscreen_width + toggle_gap, row + 3 * pitch,
                    card_width - fullscreen_width - toggle_gap, AlignmentToggle, tr("对齐"),
                    draft.justify ? tr("两端对齐") : tr("左对齐"));
    }

    const int actions_top = typography_actions_top, action_height = typography_action_height;
    if (!font_fallback && !weight_unavailable && !mode_changed && draft.txt_reflow == settings.txt_reflow)
        button(Scope, tr("设为阅读默认"), left, actions_top, card_width, action_height);
    else disabled_button(tr("设为阅读默认"), left, actions_top, card_width, action_height);
    const bool layout_mode_changed = mode_changed || draft.txt_reflow != settings.txt_reflow;
    const bool mode_preview_valid = !layout_mode_changed || (preview_ready && preview.error.empty() && preview.end > preview.start);
    if (font_fallback || weight_unavailable || !mode_preview_valid) disabled_button(tr("无法应用"), right, actions_top, card_width, action_height);
    else if (changed) button(Apply, tr("应用到此书"), right, actions_top, card_width, action_height, true);
    else button(Back, tr("完成"), right, actions_top, card_width, action_height);
    if (preview_ready && spec.original_epub && source.author_style_fallback)
        note(tr("原书样式不可用，本段使用基本排版"), panel_top - 40);
    if (font_fallback || weight_unavailable) {
        canvas.fill_rect(24, panel_top - 70, 636, 58, 15);
        note(weight_unavailable && !font_fallback ? tr(kWeightUnavailableNotice) : tr("所选字体不可用，预览使用替代字体。"), panel_top - 60);
    }
}

void ReaderApp::Impl::draw_reading_settings() {
    view = View::Refresh;
    hits.clear(); canvas.clear(); header(tr("阅读"), Back, tr("设置"));
    const auto &values = edit_snapshot.config.settings;
    if (picco()) {
        text(tr("阅读默认值 · 单本书的调整不受影响"), 36, 124, 22, 612, 3);
        text(tr("排版"), 36, 180, 20, 612, 3);
        if (has_book()) value_row(Typography, tr("默认排版"), typography_summary(values), "", 212, 104);
        else value_row(0, tr("默认排版"), typography_summary(values), tr("打开书后可调整"), 212, 104);
        text(tr("刷新"), 36, 352, 20, 612, 3);
        const std::array<std::pair<const char*, const char*>, 3> modes{{
            {tr("清晰"), tr("每页执行全刷，减少残影")}, {tr("均衡"), tr("灰阶更新，定期全刷")}, {tr("快速"), tr("优先响应速度，可能更易留痕")}}};
        const std::array<const char*, 3> presets{{"clear", "balanced", "fast"}};
        constexpr int radio_height = 96;
        int y = 384;
        for (int i = 0; i < 3; ++i) {
            const bool selected = values.refresh_preset == presets[i];
            text(modes[i].first, 36, y + 14, 26, 520, 1, selected);
            text(modes[i].second, 36, y + 54, 20, 520, 3);
            ring(620, y + radio_height / 2, 16, 2, selected ? 3 : 8);
            if (selected) for (int dy = -8; dy <= 8; ++dy) for (int dx = -8; dx <= 8; ++dx)
                if (dx * dx + dy * dy <= 64) canvas.pixel(620 + dx, y + radio_height / 2 + dy, 3);
            dotted_rule(36, 647, y + radio_height - 2);
            hits.push_back({24, y, 636, radio_height, RefreshClear + i});
            group_row(y, radio_height);
            y += radio_height;
        }
        if (values.refresh_preset == "clear") value_row(0, tr("自动全刷间隔"), "", tr("每页"), y, 88);
        else value_row(RefreshInterval, tr("自动全刷间隔"), "", refresh_interval_label(values), y, 88);
        y += 88;
        for (const auto& option : page_effect_choices)
            if (option.effect == page_effect) value_row(PageEffects, tr("翻页效果"), "", tr(option.title), y, 88);
        button(FullRefresh, tr("立即全刷"), 24, 1088, 636, 96);
        return;
    }
    text(tr("阅读默认值 · 单本书的调整不受影响"), 36, 118, 24, 612, 5);
    text(tr("排版"), 36, 192, 24, 612, 5);
    canvas.line(36, 234, 647, 234, 12, 2);
    text(tr("默认排版"), 36, 250, 28, 440);
    text(typography_summary(values), 36, 294, 24, 440, 3);
    if (has_book()) {
        text("›", 636, 268, 28, 24);
        hits.push_back({24, 234, 636, 108, Typography});
    } else text(tr("打开书后可调整"), 648 - text_width(tr("打开书后可调整"), 24), 272, 24, 200, 3);
    canvas.line(36, 341, 647, 341, 12, 2);
    text(tr("刷新"), 36, 374, 24, 612, 5);
    const std::array<std::pair<const char*, const char*>, 3> modes{{
        {tr("清晰"), tr("每页执行全刷，减少残影")}, {tr("均衡"), tr("灰阶更新，定期全刷")}, {tr("快速"), tr("优先响应速度，可能更易留痕")}}};
    const std::array<const char*, 3> presets{{"clear", "balanced", "fast"}};
    for (int i = 0; i < 3; ++i) {
        const int y = 416 + i * 114;
        const bool selected = values.refresh_preset == presets[i];
        for (int row = -15; row <= 15; ++row)
            for (int col = -15; col <= 15; ++col) {
                const int radius = row * row + col * col;
                if ((radius <= 225 && radius >= 144) || (selected && radius <= 49)) canvas.pixel(51 + col, y + 56 + row, 1);
            }
        text(modes[i].first, 88, y + 17, 28, 540, 1, selected);
        text(modes[i].second, 88, y + 63, 24, 540, 3);
        canvas.line(36, y + 113, 647, y + 113, 12, 2);
        hits.push_back({24, y, 636, 114, RefreshClear + i});
    }
    const auto value_line = [&](int id, const std::string& title, const std::string& value, int y) {
        text(title, 36, y + 25, 28, 360);
        text(value, 648 - text_width(value, 24), y + 27, 24, 280, 3);
        canvas.line(36, y + 89, 647, y + 89, 12, 2);
        if (id) hits.push_back({24, y, 636, 90, id});
    };
    if (values.refresh_preset == "clear") value_line(0, tr("自动全刷间隔"), tr("每页"), 758);
    else value_line(RefreshInterval, tr("自动全刷间隔"), refresh_interval_label(values) + " ›", 758);
    for (const auto& option : page_effect_choices) {
        if (option.effect == page_effect)
            value_line(PageEffects, tr("翻页效果"), std::string(tr(option.title)) + " ›", 848);
    }
    if (!picco() && kKoreaderAndDictionary) value_line(DictionaryOpen, tr("离线词典"), trf("已启用 {count} 套 ›", {{"count", std::to_string(settings.dictionary_enabled.size())}}), 938);
    button(FullRefresh, tr("立即全刷"), 24, 1080, 636, 96);
}

void ReaderApp::Impl::draw_settings() {
    if (!bookmark_io_ready()) return;
    view = View::Settings;
    hits.clear(); canvas.clear(); header(tr("设置"), Back, tr("书库"));
    const auto cfg = store.load_settings();
    const auto &values = cfg.settings;
    sync::Config account;
    std::string detail;
    const bool configured = sync::load_config(root, account, detail);
    std::uint64_t card_total = 0, card_free = 0;
    const bool measured = store.card_space(card_total, card_free);
    int y = 112;
    const auto row = [&](int id, const std::string& title, const std::string& value) {
        if (picco()) {
            // Picco list row: icon, serif title, short gray value, caret, dotted rule.
            constexpr int height = 96;
            const auto* icon = settings_icon(id);
            if (icon) ui_icon(icon, 56, y + height / 2, 1);
            const int value_width = std::min(220, text_width(value, 20));
            text(title, 100, top_for_middle(ui, 27, y + height / 2), 27, 600 - value_width - 16 - 100, 1);
            if (value_width) text(value, 600 - value_width, top_for_middle(ui, 20, y + height / 2), 20, value_width, 3);
            ui_icon(ui_icons::kCaretRight, 628, y + height / 2, 1);
            dotted_rule(100, 647, y + height - 2);
            hits.push_back({24, y, 636, height, id});
            group_row(y, height);
            y += height;
            return;
        }
        settings_row(id, title, value, y, 12, settings_pitch);
        y += settings_pitch;
    };
    const auto wifi = wifi_summary();
    row(Import, tr("网络与传输"),
        wifi.rfind("Wi-Fi", 0) == 0 || wifi.rfind(tr("设备热点"), 0) == 0 ? wifi : "Wi-Fi " + wifi);
    if (!picco() && kKoreaderAndDictionary) row(SyncSettings, tr("KOReader 同步"), configured ? server_name(account) + " · " + account.username : tr("未配置"));
    const auto timezone = clock_time::timezone(settings.timezone_offset_minutes);
    row(LanguageTimezoneSettings, tr("语言与时区"), std::string(i18n::language_name(settings.language)) + " · " +
        std::string(timezone->label));
    if (picco()) {
        row(Refresh, tr("阅读"), font_name(values.font) + " " + std::to_string(values.font_size_px));
        row(InputSettings, tr("书库与按键"), "");
        row(PowerSettings, tr("电源与休眠"), values.auto_sleep_minutes ? trf("{minutes} 分钟后休眠", {{"minutes", std::to_string(values.auto_sleep_minutes)}}) : tr("不自动休眠"));
        row(StorageSettings, tr("存储"), measured ? file_size(card_free) : "");
    } else {
    row(Refresh, tr("阅读"), trf("{font} {size} · 行距 {spacing} · {refresh}刷新",
        {{"font", font_name(values.font)}, {"size", std::to_string(values.font_size_px)},
         {"spacing", compact(values.line_height)}, {"refresh", refresh_name(values)}}));
    row(InputSettings, tr("书库与按键"), trf("{view}视图 · 文件夹{order}",
        {{"view", values.library_view == "grid" ? tr("卡片") : tr("列表")},
         {"order", values.library_folders == "first" ? tr("置顶") : tr("跟随最近")}}));
    const auto sleep = values.sleep_screen == "reading" ? std::string(tr("休眠保留正文")) : values.sleep_screen == "cover"
        ? std::string(tr("休眠显示封面")) : trf("休眠显示{screen}", {{"screen", sleep_name(values)}});
    row(PowerSettings, tr("电源与休眠"), sleep + " · " +
        (values.auto_sleep_minutes ? trf("{minutes} 分钟后休眠", {{"minutes", std::to_string(values.auto_sleep_minutes)}}) : tr("不自动休眠")));
    row(StorageSettings, tr("存储"), measured ? trf("可用 {size}", {{"size", file_size(card_free)}}) : tr("可用空间未知"));
    }
    const auto minor = [&](int id, const std::string& title, const std::string& value, bool bold, int top) {
        const int value_width = std::min(260, text_width(value, 24));
        ui_icon(settings_icon(id), 56, top + 40, 1);
        text(title, 100, top + 21, 28, value.empty() ? 490 : 600 - value_width - 16 - 100);
        if (!value.empty()) text(value, 600 - value_width, top + 24, 24, value_width, bold ? 1 : 3, bold);
        ui_icon(ui_icons::kCaretRight, 628, top + 40, 3);
        dotted_rule(100, 647, top + 80);
        hits.push_back({24, top, 636, 82, id});
    };
    const auto offer = update_offer();
    const bool newer = offer == update::Offer::Newer || offer == update::Offer::NewerSchema;
    const auto status = !update_layout_supported ? std::string(tr("需要重装"))
        : update_check.stage != CheckStage::None ? std::string(tr("检查失败"))
        : !update_state.manifest ? std::string(tr("检查更新"))
        : offer == update::Offer::Current || offer == update::Offer::Skipped ? std::string(tr("已是最新"))
        : offer == update::Offer::Development ? std::string(tr("开发构建")) : tr("新版本 ") + update_state.manifest->version;
    if (picco()) {
        row(UpdateOpen, tr("固件更新"), status);
        row(Help, tr("使用说明"), "");
        row(About, tr("关于"), "");
    } else {
    minor(UpdateOpen, tr("固件更新"), status, newer && update_check.stage == CheckStage::None, y + 16);
    minor(Help, tr("使用说明"), "", false, y + 98);
    minor(About, tr("关于"), "", false, y + 180);
    }
    if (session.needs_save()) {
        footer_bar(tr("进度尚未保存 · 点此重试"));
        hits.push_back({0, footer_zone, 684, 96, SaveRetry});
    } else footer_bar(cfg.diagnostics.empty() ? notice() : settings_file_problem(cfg.diagnostics) + tr("，请检查后重新打开。"));
}

bool ReaderApp::Impl::save_language(const SettingsSnapshot& snapshot, i18n::Language language, bool onboarding_pending) {
    auto values = snapshot.config.settings;
    values.language = language;
    const bool first_onboarding = onboarding_pending && !values.onboarding_done;
    if (first_onboarding) {
        values.onboarding_in_progress = true;
        switch (language) {
        case i18n::Language::SimplifiedChinese:
        case i18n::Language::TraditionalChinese: values.timezone_offset_minutes = clock_time::default_offset_minutes; break;
        case i18n::Language::English: values.timezone_offset_minutes = 0; break;
        case i18n::Language::Vietnamese: values.timezone_offset_minutes = 7 * 60; break;
        }
    }
    std::string detail;
    if (store.apply_settings(snapshot, values, false, detail) != StoreStatus::Ok) {
        message = view == View::Onboarding ? tr("语言设置未保存，请检查 TF 卡后重试。") :
            tr("语言设置未保存，请检查 TF 卡后重新打开设置。");
        return false;
    }
    if (first_onboarding) adopt_timezone_offset(values.timezone_offset_minutes);
    settings.language = values.language;
    if (view != View::Onboarding) open_ui_font();
    settings.onboarding_in_progress = values.onboarding_in_progress;
    clear_library_labels();
    message.clear(); cover_notice.clear();
    return true;
}

void ReaderApp::Impl::draw_language_timezone_settings() {
    view = View::LanguageTimezoneSettings;
    hits.clear(); canvas.clear(); header(tr("语言与时区"), Back, tr("设置"));
    value_row(LanguageSettings, tr("界面语言"), "", i18n::language_name(settings.language), 104);

    const auto timezone = clock_time::timezone(settings.timezone_offset_minutes);
    const auto now = statistics_now().unix_seconds.value_or(0);
    const auto city = tr(timezone->city_key.data());
    const auto description = clock_time::valid(now)
        ? trf("{city} · 现在 {time}", {{"city", city}, {"time", clock_panel::local_date(now, timezone->offset_minutes) + " " +
            reading_footer::clock(now, timezone->offset_minutes)}})
        : trf("{city} · 时间尚未校准", {{"city", city}});
    value_row(TimezoneSettings, tr("时区"), description, std::string(timezone->label), 104 + settings_pitch);
    footer_bar(notice());
}

void ReaderApp::Impl::draw_language_settings() {
    view = View::LanguageSettings;
    hits.clear(); canvas.clear();
    header(tr("语言"), Back, tr("语言与时区"), 660, nullptr, nullptr, true);
    draw_language_choices();
    footer_bar(notice());
}

void ReaderApp::Impl::open_timezone_settings() {
    if (!begin_settings_edit(true)) return;
    const auto timezone = clock_time::timezone(settings.timezone_offset_minutes);
    timezone_screen = static_cast<std::size_t>(timezone - clock_time::timezones.data()) / timezones_per_screen;
    draw_timezone_settings();
    overlay();
}

void ReaderApp::Impl::draw_timezone_settings() {
    view = View::TimezoneSettings;
    hits.clear(); canvas.clear();
    const auto current = clock_time::timezone(settings.timezone_offset_minutes);
    const auto header_status = trf("当前 {tz}", {{"tz", current->label}});
    const int status_width = text_width(header_status, 24);
    header(tr("时区"), Back, tr("语言与时区"), 648 - status_width - 16, nullptr, nullptr, true);
    text(header_status, 648 - status_width, top_for_middle(ui, 24, 52), 24, status_width, 3);

    const auto now = statistics_now().unix_seconds.value_or(0);
    const bool calibrated = clock_time::valid(now);
    const auto start = timezone_screen * timezones_per_screen;
    int y = 104;
    for (std::size_t index = start; index < std::min(start + timezones_per_screen, clock_time::timezones.size()); ++index) {
        const auto& timezone = clock_time::timezones[index];
        const bool selected = &timezone == current;
        auto status = calibrated ? reading_footer::clock(now, timezone.offset_minutes) : std::string();
        if (selected) status = calibrated ? tr("当前 · ") + status : tr("当前");
        constexpr int row_height = 116, status_left = 444, status_right = 648, title_left = 102;
        choice_mark(62, y + 48, selected);
        text(std::string(timezone.label), title_left, y + 16, 28, status_left - title_left - 16, 1, true);
        text(tr(timezone.city_key.data()), title_left, y + 65, 24, status_left - title_left - 16, 3);
        const int width = std::min(text_width(status, 24), status_right - status_left);
        if (width) text(status, status_right - width, top_for_middle(ui, 24, y + row_height / 2), 24, width, 3);
        hits.push_back({24, y, 636, row_height, TimezoneChoiceBase + static_cast<int>(index)});
        y += row_height;
    }
    footer_bar(notice(), timezone_screen, timezone_screens);
}

void ReaderApp::Impl::save_timezone(int offset_minutes) {
    if (offset_minutes == settings.timezone_offset_minutes || !bookmark_io_ready()) return;
    auto values = edit_snapshot.config.settings;
    values.timezone_offset_minutes = offset_minutes;
    std::string detail;
    if (store.apply_settings(edit_snapshot, values, false, detail) != StoreStatus::Ok) {
        message = tr("时区未保存，请检查 TF 卡后重试。");
    } else {
        adopt_timezone_offset(offset_minutes);
        message.clear();
        if (!begin_settings_edit(true)) return;
    }
    draw_timezone_settings();
    overlay();
}

void ReaderApp::Impl::draw_help_demo() {
    const bool full = help_page == 3;
    if (full) {
        hits.clear();
        hits.push_back({0, 1016, 205, 112, Prev});
        hits.push_back({205, 1016, 274, 112, FullRefresh});
        hits.push_back({479, 1016, 205, 112, Next});
        help_regions(0, 0, 684, 1216);
        const std::array<const char*, 3> names{{tr("上一页"), tr("打开工具"), tr("下一页")}};
        for (int i = 0; i < 3; ++i) {
            const int x = i == 0 ? 0 : i == 1 ? 205 : 479, w = i == 1 ? 274 : 205;
            const auto ink = help_zone == HelpPrevious + i ? 15 : 1;
            center(names[i], x, 370, w, 28, ink, true);
            center(i == 1 ? tr("K2 全刷") : i == 0 ? tr("K1 上一屏") : tr("K3 下一屏"), x, 1024, w, 22, ink);
        }
        canvas.fill_rect(24, 620, 636, 196, 15); outline(24, 620, 636, 196);
        center(tr("点按示例 · 不改变阅读位置"), 36, 646, 612, 26, 1, true);
        center(tr("点任一区域，查看对应操作"), 36, 700, 612, 24);
        center(tr("按 K1 / K3 或左右轻扫离开"), 36, 754, 612, 24);
        const char* positions[] = {tr("第 12 / 340 页"), "3.53%", tr("第 2 / 10 章"), tr("第一章 从一页开始"), ""};
        text(positions[help_position], 36, 1154, 24, 476, help_zone == HelpPosition ? 15 : 1);
        const char* devices[] = {"84%", "12:00", ""};
        center(devices[help_device], 540, 1154, 144, 24, help_zone == HelpDevice ? 15 : 1);
        return;
    }
    help_regions(36, 276, 274, 486);
    const char* labels[] = {tr("左侧：上一页"), tr("中部：打开工具"), tr("右侧：下一页"), tr("页脚左：切换位置"), tr("页脚右：切换状态")};
    for (int i = 0; i < 5; ++i) {
        const int id = HelpPrevious + i, y = 290 + i * 88;
        if (help_zone == id) canvas.fill_rect(330, y, 330, 72, 1);
        text(labels[i], 342, y + 22, 24, 306, help_zone == id ? 15 : 1);
        hits.push_back({330, y, 330, 88, id});
    }
    text(tr("点示意图或说明，查看对应区域"), 36, 786, 24, 612, 3);
    for (int i = 0; i < 3; ++i) {
        const int x = 24 + i * 212;
        const bool selected = help_key == HelpKey1 + i;
        if (selected) canvas.fill_rect(x, 842, 212, 88, 1);
        center("K" + std::to_string(i + 1), x, 869, 212, 28, selected ? 15 : 1, selected);
        hits.push_back({x, 842, 212, 88, HelpKey1 + i});
    }
    outline(24, 842, 636, 88);
    canvas.fill_rect(236, 842, 2, 88, 1);
    canvas.fill_rect(448, 842, 2, 88, 1);
    const char* description = help_key == HelpKey2 ? tr("所有可交互页面：立即全刷。") :
        help_key == HelpKey1 ? tr("正文：上一页。书库、目录、书签、说明：上一屏。") : tr("正文：下一页。书库、目录、书签、说明：下一屏。");
    wrapped(description, 36, 942, 612, 24);
    title_lines(help_key == HelpKey2 ? tr("休眠准备时忽略 K2，不全刷。") : tr("工具、排版和键盘中不翻动正文。"), 36, 1030, 612, 24, false, 2, 3);
    footer_bar("", help_page, kHelpPages.size());
}

void ReaderApp::Impl::begin_storage(bool clear_cache) {
    abandon_content();
    if (counting_job) counting_job->cancel();
    counting_session.reset(); font_scan.reset();
    clear_prefetch();
    if (clear_cache) {
        release_author_fonts();
        invalidate_library_metadata(); clear_library_labels(); dictionary_session.reset();
        custom_prepare_finished = false; custom_prepare_attempts = 0; custom_sleep_image.reset();
    }
    storage_confirming = false;
    storage_usage = {};
    storage_usage.roots = settings.library_roots;
    message.clear();
    const auto request_storage = std::make_unique<ContentJob::Request>(); auto& request = *request_storage;
    request.kind = clear_cache ? ContentJob::Kind::ClearCache : ContentJob::Kind::StorageScan;
    request.root = root; request.generation = foreground_generation;
    pending_content = std::move(request);
    draw_storage();
    loading(clear_cache ? tr("正在清理缓存…") : tr("正在统计存储空间…"));
}

void ReaderApp::Impl::draw_storage() {
    view = View::StorageSettings;
    hits.clear(); canvas.clear(); header(tr("存储"), Back, tr("设置"));
    const auto& roots = storage_usage.roots;
    const auto size = [this](const std::optional<std::uint64_t> &bytes) { return bytes ? file_size(*bytes) : std::string(tr("未知")); };
    if (picco()) {
        draw_storage_picco();
        return;
    }
    text(tr("TF 卡"), 36, 128, 22, 612, 3);
    value_row(0, tr("书籍原文件"), "", size(storage_usage.books), 164, 70);
    value_row(0, tr("缓存（可重建）"), "", size(storage_usage.cache), 234, 70);
    value_row(0, tr("可用空间"), "", size(storage_usage.available), 304, 70, true);
    text(tr("文件位置"), 36, 402, 22, 612, 3);
    value_row(0, tr("书籍与文章"), "", roots.size() == 1 ? roots.front() + "/" : tr("多个目录（见设置文件）"), 438, 70);
    value_row(0, tr("自行添加的字体"), "", "Fonts/", 508, 70);
    value_row(0, tr("设备设置"), "", "PicoPage/settings.toml", 578, 70);
    value_row(0, tr("阅读进度"), "", tr("原书旁的 .picopage/"), 648, 70);
    const std::string notes[] = {notice().empty() ? tr("文章可放扫描目录下的 Articles/；保留 PicoPage/。") : message,
        tr("保留书籍、设置和阅读进度。"), tr("清理后首次开书或查词可能较慢。")};
    int notes_height = 0;
    for (const auto& value : notes) notes_height += std::max(38, wrapped(value, 36, 0, 612, 24, false));
    int note_top = std::min(950, 1064 - notes_height);
    for (const auto& value : notes) note_top += std::max(38, wrapped(value, 36, note_top, 612, 24));
    button(ClearCache, tr("清理全部缓存"), 24, 1080, 636, 96);
}

void ReaderApp::Impl::draw_storage_picco() {
    const auto& roots = storage_usage.roots;
    const auto size = [this](const std::optional<std::uint64_t> &bytes) { return bytes ? file_size(*bytes) : std::string(tr("未知")); };
    constexpr int card_top = 128, card_height = 180;
    rounded_rect(16, card_top, 652, card_height, 20, 2, kPiccoCard, false);
    text(tr("TF 卡"), 48, card_top + 24, 20, 300, 3);
    text(size(storage_usage.available), 48, card_top + 56, 40, 400, 1, true);
    text(tr("可用空间"), 48, card_top + 108, 20, 300, 3);
    std::uint64_t total = 0, free = 0;
    if (store.card_space(total, free) && total > 0) {
        const auto total_label = file_size(total);
        text(total_label, 636 - text_width(total_label, 20), card_top + 24, 20, 260, 3);
        constexpr int bar_x = 48, bar_w = 588, bar_y = card_top + 144, bar_h = 14;
        rounded_rect(bar_x, bar_y, bar_w, bar_h, bar_h / 2, 2, kPiccoCard, false);
        const auto used = total > free ? total - free : 0;
        const int used_w = static_cast<int>(static_cast<double>(used) / static_cast<double>(total) * bar_w);
        if (used_w >= bar_h) rounded_rect(bar_x, bar_y, used_w, bar_h, bar_h / 2, 2, kPiccoSelect, true);
    }
    constexpr int row = 72;
    int y = 336;
    text(tr("占用"), 36, y, 20, 612, 3);
    y += 32;
    value_row(0, tr("书籍原文件"), "", size(storage_usage.books), y, row); y += row;
    value_row(0, tr("缓存（可重建）"), "", size(storage_usage.cache), y, row); y += row;
    y += 28;
    text(tr("文件位置"), 36, y, 20, 612, 3);
    y += 32;
    value_row(0, tr("书籍与文章"), "", roots.size() == 1 ? roots.front() + "/" : tr("多个目录（见设置文件）"), y, row); y += row;
    value_row(0, tr("自行添加的字体"), "", "Fonts/", y, row); y += row;
    value_row(0, tr("设备设置"), "", "PicoPage/settings.toml", y, row); y += row;
    value_row(0, tr("阅读进度"), "", tr("原书旁的 .picopage/"), y, row); y += row;
    y += 20;
    const std::string notes = notice().empty() ? tr("清理缓存会保留书籍、设置和阅读进度。清理后首次开书或查词可能较慢。") : message;
    title_lines(notes, 36, y, 612, 21, false, 3, 3);
    button(ClearCache, tr("清理全部缓存"), 24, 1088, 636, 96);
    if (storage_confirming) {
        hits.clear();
        picco_dialog(tr("清理全部缓存？"), "", "", tr("清理缓存会保留书籍、设置和阅读进度。清理后首次开书或查词可能较慢。"),
                     {CacheClearConfirm, tr("清理全部缓存")}, {CacheClearCancel, tr("取消")});
    }
}

}
