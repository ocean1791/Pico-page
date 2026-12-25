#include "app_impl.h"

namespace pico_page {
namespace {
constexpr RefreshRegion book_details_statistics_region{0, 760, 684, 96};
}

const char* ReaderApp::Impl::library_scan_notice() const {
    switch (library_listing.status) {
    case LibraryScan::Limited: return tr("当前目录仅显示前 512 项，请分目录存放");
    case LibraryScan::Partial: return tr("部分文件读取失败，列表可能不完整");
    default: return "";
    }
}

ReaderApp::Impl::LibraryProblem ReaderApp::Impl::library_problem() const {
    if (!card_available) {
        switch (card_issue) {
        case CardIssue::NotInserted:
            return {tr("没有检测到 TF 卡"), tr("书籍、设置和阅读进度都保存在 TF 卡上。"), {tr("插入 TF 卡"), tr("重启设备")}, PowerMenu, tr("关机 / 重启")};
        case CardIssue::NoFilesystem:
            return {tr("无法识别 TF 卡"), tr("卡上没有可识别的文件系统。"), {tr("在电脑上检查这张卡"), tr("插回设备后重启")}, PowerMenu, tr("关机 / 重启")};
        case CardIssue::Unreadable:
            return {tr("TF 卡无法读取"), tr("挂载 TF 卡时出错。"), {tr("取出 TF 卡，重新插好"), tr("重启设备"), tr("仍然无法读取时，在电脑上检查这张卡")},
                    PowerMenu, tr("关机 / 重启")};
        case CardIssue::Removed: break;
        }
        return {tr("TF 卡已移除"), tr("重启后设备才能重新读取 TF 卡。"), {tr("插回 TF 卡"), tr("重启设备")}, PowerMenu, tr("关机 / 重启")};
    }
    const auto path = (folder.empty() ? library_home_root : folder) + "/";
    const auto name = std::string(ReaderSettings::default_library_root) + "/";
    switch (library_listing.status) {
    case LibraryScan::Missing:
        if (!folder.empty()) return {tr("文件夹已不存在"), trf("{path} 可能已被移动或删除。", {{"path", path}}), {}, Back, tr("返回上一级")};
        return {tr("找不到书库目录"), trf("设置文件指定的 {path} 不存在。", {{"path", path}}),
                {tr("在电脑上创建这个文件夹，或修改 PicoPage/settings.toml 中的 library.roots")}, UsbStart, tr("USB 连接电脑")};
    case LibraryScan::NotDirectory:
        return {tr("无法打开书库目录"), trf("{path} 是一个文件，不是文件夹。", {{"path", path.substr(0, path.size() - 1)}}),
                {tr("在电脑上重命名或移走这个文件")}, UsbStart, tr("USB 连接电脑")};
    case LibraryScan::NoMemory:
        return {tr("无法读取书库目录"), tr("设备内存不足"), {}, LibraryRetry, tr("重试")};
    case LibraryScan::CreateFailed:
        if (library_listing.create_full)
            return {tr("TF 卡已满"), trf("无法创建书库目录 {path}。", {{"path", name}}), {tr("在电脑上删除不需要的文件")}, UsbStart, tr("USB 连接电脑")};
        if (library_listing.create_denied)
            return {tr("无法创建书库目录"), tr("TF 卡拒绝写入，可能处于只读状态。"), {trf("在电脑上检查这张卡，或手动创建 {path}", {{"path", name}})}, 0, ""};
        return {tr("无法创建书库目录"), trf("创建 {path} 时出错。", {{"path", name}}), {tr("点下方「重试」"), tr("仍然失败时，在电脑上检查这张卡")}, LibraryRetry, tr("重试")};
    default:
        return {tr("无法读取书库目录"), trf("读取 {path} 时出错。", {{"path", path}}), {tr("点下方「重试」"), tr("仍然失败时，在电脑上检查这张卡")}, LibraryRetry, tr("重试")};
    }
}

void ReaderApp::Impl::draw_library_problem(int top) {
    const auto problem = library_problem();
    const int title_top = top == 104 ? 160 : top + 40;
    text(problem.title, 36, title_top, 40, 612, 1, true);
    int y = title_top + 62 + wrapped(problem.summary, 36, title_top + 62, 612, 26, true, 3) + 30;
    if (!problem.steps.empty()) canvas.line(24, y, 660, y, 1, 2);
    const bool numbered = problem.steps.size() > 1;
    const int step_left = numbered ? 88 : 36, step_width = 648 - step_left;
    for (std::size_t i = 0; i < problem.steps.size(); ++i) {
        const int height = std::max(88, wrapped(problem.steps[i], 0, 0, step_width, 26, false) + 48);
        if (numbered) text(std::to_string(i + 1), 36, y + 24, 26, 40, 1, true);
        wrapped(problem.steps[i], step_left, y + 24, step_width, 26);
        y += height;
        canvas.line(36, y - 1, 647, y - 1, 12, 2);
    }
    if (problem.action) button(problem.action, problem.action_label, 24, y + kSectionGap, 636, 96, false, 30);
}

void ReaderApp::Impl::adopt_library_listing(LibraryListing listing, const ReaderSettings& options) {
    library_listing = std::move(listing);
    if (!async_content) filter_library_listing(store, root, options.language, library_filter, library_listing, {});
    if (!library_search.empty()) {
        const auto query = fold_search(library_search);
        auto& entries = library_listing.entries;
        entries.erase(std::remove_if(entries.begin(), entries.end(), [&](const Entry& entry) {
            return fold_search(entry.name).find(query) == std::string::npos &&
                   (!picco() || fold_search(std::string(titles().title(entry.path))).find(query) == std::string::npos);
        }), entries.end());
        library_listing.omitted_entry.reset();
    }
    library_listing_dirty = false;
    library_listing_refresh = LibraryListingRefresh::Scan;
    const auto& roots = options.library_roots;
    library_home_root = roots.size() == 1 ? roots.front() : "";
    folder_root = std::find(roots.begin(), roots.end(), folder) != roots.end();
    load_library_font(options.font);
    library_sort = options.library_sort;
    library_page = std::min(library_page, library_pages() - 1);
    const auto* fallback = tr("最近阅读记录无法读取，暂按书名排序");
    if (library_listing.history_error) message = fallback;
    else if (message == fallback) message.clear();
    if (library_listing.status != LibraryScan::Complete) message = library_scan_notice();
}

void ReaderApp::Impl::scan_library(LibraryScanMode mode) {
    if (message == library_scan_notice() || message == tr("最近阅读记录无法读取，暂按书名排序")) message.clear();
    const bool returning = mode == LibraryScanMode::ReturnFromReading;
    const bool reuse_entries = library_filter == LibraryFilter::All &&
        (returning || mode == LibraryScanMode::ReuseEntries) && controlled_storage &&
        (!library_listing_dirty || library_listing_refresh != LibraryListingRefresh::Scan) &&
        (library_listing.status == LibraryScan::Complete || library_listing.status == LibraryScan::Limited);
    library_listing_refresh = !reuse_entries ? LibraryListingRefresh::Scan :
        returning ? LibraryListingRefresh::ReorderVisible : LibraryListingRefresh::Reorder;
    library_reorder_retried = false;
    if (reuse_entries && library_listing.history_error && library_sort == "recent")
        message = tr("最近阅读记录无法读取，暂按书名排序");
    if (reuse_entries || (mode == LibraryScanMode::Navigate && async_content && controlled_storage && card_available)) {
        cancel_covers();
        library_resume_position.reset();
    } else {
        invalidate_library_metadata();
    }
    if (!reuse_entries) library_listing = {};
    folder_root = std::find(settings.library_roots.begin(), settings.library_roots.end(), folder) != settings.library_roots.end();
    library_listing_dirty = card_available;
    if (!card_available) return;
    const auto& resume = has_book() ? book_path : last_book;
    if (async_content) {
        if (library_listing_refresh == LibraryListingRefresh::ReorderVisible) {
            app_detail::update_library_resume_omission(library_listing, resume, library_resume());
            library_listing.resume_opened_at = 0;
            const auto current = std::find_if(library_listing.entries.begin(), library_listing.entries.end(),
                                              [&](const auto& entry) { return entry.path == resume; });
            if (current != library_listing.entries.end()) {
                current->described = false;
                if (library_grid) {
                    current->status.clear();
                    current->opened_at = 0;
                }
            }
            library_page = std::min(library_page, library_pages() - 1);
        }
        return;
    }
    const auto options = store.load_settings().settings;
    adopt_library_listing(scan_library_directory(store, root, options, folder, resume,
        {}, reuse_entries ? &library_listing : nullptr), options);
}

bool ReaderApp::Impl::poll_library_scan(bool input_pending) {
    const bool library_visible = library_work_allowed();
    if (cover_job && cover_job->request.library_scan) {
        if (!library_visible) cancel_covers();
        if (!cover_job->done()) return true;
        const bool current = library_visible && cover_job->request.generation == cover_generation;
        if (current && (display.busy() || input_pending)) return true;
        auto job = std::move(cover_job);
        if (current) {
            auto& work = *job->request.library_scan;
            if (work.reuse_listing) {
                const bool preserve_status = library_listing_refresh == LibraryListingRefresh::ReorderVisible && !library_grid;
                app_detail::order_library_listing(library_listing, work.settings, folder, work.resume, work.history, preserve_status);
                work.listing = std::move(library_listing);
            }
            if (work.listing.status == LibraryScan::NoMemory && !covers.empty()) {
                covers.clear();
                return true;
            }
            adopt_library_listing(std::move(work.listing), work.settings);
            draw_library(); overlay();
        }
        return true;
    }
    if (cover_job && cover_job->request.warm_covers_only && library_listing_dirty) {
        cover_job->cancel();
        if (!cover_job->done()) return true;
        cover_job.reset();
    }
    if (!library_visible || !library_listing_dirty || cover_job) return false;
    if (input_pending || display.busy() || save_job || bookmark_job || foreground_job || pending_content || counting_job)
        return true;
    if (!async_content) {
        draw_library(); overlay();
        return true;
    }
    const auto request_storage = std::make_unique<ContentJob::Request>(); auto& request = *request_storage;
    request.kind = ContentJob::Kind::LibraryScan;
    request.root = root;
    request.relative_path = folder;
    request.generation = cover_generation;
    request.library_scan = std::make_shared<LibraryScanWork>();
    auto& work = *request.library_scan;
    work.resume = has_book() ? book_path : last_book;
    work.reuse_listing = library_listing_refresh != LibraryListingRefresh::Scan;
    work.filter = library_filter;
    cover_job = std::make_unique<ContentJob>(std::move(request));
    if (!cover_job->start()) {
        const auto failure = cover_job->start_failure();
        cover_job.reset();
        if (library_listing_refresh == LibraryListingRefresh::ReorderVisible) {
            if (!std::exchange(library_reorder_retried, true)) return true;
            library_listing_dirty = false;
            library_listing_refresh = LibraryListingRefresh::Scan;
            return true;
        }
        library_listing = {};
        library_listing.status = failure == ContentJob::StartFailure::InternalMemory ?
            LibraryScan::NoMemory : LibraryScan::Unavailable;
        library_listing_dirty = false;
        library_listing_refresh = LibraryListingRefresh::Scan;
        draw_library(); overlay();
    }
    return true;
}

ContentJob::CoverSource& ReaderApp::Impl::request_library_item(const std::string& path) {
    const auto found = std::find_if(visible_requests.begin(), visible_requests.end(),
                                    [&](const auto& item) { return item.path == path; });
    if (found != visible_requests.end()) return *found;
    return visible_requests.emplace_back(ContentJob::CoverSource{path, false});
}

void ReaderApp::Impl::describe(Entry &entry) {
    if (entry.described) return;
    if (entry.directory) {
        entry.status = tr("文件夹");
    } else if (async_content) {
        if (cover_attempts < kCoverAttempts) {
            auto& request = request_library_item(entry.path);
            request.status = true;
            request.recently_opened = entry.recent_rank < RecentBook::limit;
        } else entry.status = tr("位置未知");
        return;
    } else {
        LibraryItemDetails item;
        read_library_labels(store, root, entry.path, settings.language, true, false, entry.recent_rank < RecentBook::limit, item);
        entry.status = std::move(item.status);
    }
    entry.described = true;
}

ReaderApp::Impl::Cover ReaderApp::Impl::draw_cover(const Entry &entry, int x, int y, bool decode,
                                                   int width, int height) {
    if (entry.directory || txt_name(entry.path)) return Cover::None;
    auto found = std::find_if(covers.begin(), covers.end(), [&](const auto &cover) {
        return cover.path == entry.path;
    });
    if (async_content) {
        if (found == covers.end()) {
            if (cover_attempts >= kCoverAttempts) return Cover::None;
            request_library_item(entry.path).cover = true;
            return Cover::Undecoded;
        }
    } else {
        struct stat info{};
        if (!safe_existing(root, entry.path, &info)) return Cover::None;
        if (found != covers.end() && (found->size != info.st_size || found->modified != info.st_mtime)) {
            covers.erase(found);
            found = covers.end();
        }
        if (found == covers.end()) {
            const auto cached = cover_entry(entry.path, info, kLibraryCoverWidth, kLibraryCoverHeight, true);
            std::vector<std::uint8_t> pixels;
            if (!cached_cover(cached, pixels)) {
                if (!decode) return Cover::Undecoded;
                auto decoded = decode_cover(entry.path, cached, kLibraryCoverWidth, kLibraryCoverHeight, true);
                if (!decoded) return Cover::None;
                pixels = std::move(*decoded);
            }
            if (std::all_of(pixels.begin(), pixels.end(), [](auto byte) { return byte == 0xff; })) pixels = {};
            if (covers.size() == kCoverSlots) covers.erase(covers.begin());
            covers.push_back({entry.path, info.st_size, info.st_mtime, std::move(pixels)});
            found = covers.end() - 1;
        }
    }
    std::rotate(found, found + 1, covers.end());
    const auto& pixels = covers.back().pixels;
    if (pixels.empty()) return Cover::None;
    if (width == kLibraryCoverWidth && height == kLibraryCoverHeight)
        blit(pixels, x, y, width, height);
    else blit_reduced(pixels, kLibraryCoverWidth, kLibraryCoverHeight, x, y, width, height);
    return Cover::Drawn;
}

void ReaderApp::Impl::draw_library(bool decode, bool keep_cover_attempts) {
    if (!chapter_session_in_library || !card_available) release_chapter_session();
    if (async_content) {
        if (!controlled_storage && !keep_cover_attempts) invalidate_library_metadata();
        else cancel_covers();
    }
    if (!keep_cover_attempts) {
        cover_attempts = 0; cover_retry_after = {};
        cover_notice.clear();
    }
    decode = decode || display.busy();
    bool undecoded = false;
    view = View::Library;
    if (!async_content && library_listing_dirty && library_work_allowed()) scan_library();
    auto& font = library_text_font();
    hits.clear();
    canvas.clear();
    untitled_drawn.clear();
    titles_redraw = false;
    if (home_dashboard_active()) {
        draw_home(decode);
        return;
    }
    const bool dashboard_browse = folder.empty() && settings.library_home == "dashboard";
    const std::string library_title = library_search.empty() ? std::string(tr("书库")) : "“" + library_search + "”";
    const bool selecting = picco() && dashboard_browse && library_selecting;
    if (selecting) {
        header(trf("已选 {count} 本", {{"count", std::to_string(library_selected.size())}}), LibrarySelect, tr("书库"), 520);
        const auto label = std::string(tr("删除"));
        const int w = text_width(label, 26) + 48;
        const bool any = !library_selected.empty();
        rounded_rect(660 - w, 66 - 26, w, 52, 26, 2, any ? kPiccoEdge : 10, false);
        center(label, 660 - w, top_for_middle(ui, 26, 66), w, 26, any ? 1 : 8, true);
        if (any) hits.push_back({660 - w - 12, 0, w + 24, 104, LibraryDeleteSelected});
    } else if (dashboard_browse) header(library_title, Back, tr("书库"), picco() ? 470 : 560);
    else if (folder.empty()) header(library_title, 0, "", card_available ? 160 : 388);
    else {
        const auto slash = folder.find_last_of('/');
        const auto parent = slash == std::string::npos ? "" : folder.substr(0, slash);
        const bool parent_is_library = folder_root || parent.empty() || parent == library_home_root;
        header(basename(folder), Back, parent_is_library ? tr("书库") : basename(parent), 388, &font,
               parent_is_library ? nullptr : &font);
        hits.back() = {0, 0, 396, 104, Back};
    }
    if (folder.empty() && card_available && !selecting) {
        // Fork: search button (magnifier), or a clear button while a search is active.
        const bool soft = picco() && dashboard_browse;
        const int cx = dashboard_browse ? (soft ? 612 : 620) : 186, cy = dashboard_browse ? (soft ? 66 : 62) : 52;
        ring(cx, cy, soft ? 26 : 30, 2, soft ? 3 : 1);
        if (soft && !library_listing.entries.empty()) {
            const auto label = std::string(tr("选择"));
            const int w = text_width(label, 24);
            text(label, cx - 26 - 24 - w, top_for_middle(ui, 24, cy), 24, w, 1);
            hits.push_back({cx - 26 - 36 - w, 0, w + 24, 104, LibrarySelect});
        }
        if (library_search.empty()) {
            ring(cx - 4, cy - 4, 10, 3);
            canvas.line(cx + 4, cy + 4, cx + 12, cy + 12, 1, 4);
        } else {
            canvas.line(cx - 10, cy - 10, cx + 10, cy + 10, 1, 3);
            canvas.line(cx - 10, cy + 10, cx + 10, cy - 10, 1, 3);
        }
        hits.push_back({cx - 38, 0, 76, 104, LibrarySearch});
    }
    if (folder.empty() && card_available && !dashboard_browse) {
        canvas.line(224, 0, 224, 102, 1, 2);
        center(statistics_entry(false), 224, 32, 172, 26);
        hits.push_back({224, 0, 172, 104, StatisticsOpen});
    }
    if (card_available && !dashboard_browse) {
        canvas.line(396, 0, 396, 102, 1, 2);
        center(tr("导入"), 396, 32, 144, 26);
        hits.push_back({396, 0, 144, 104, Import});
    }
    if (!dashboard_browse) {
        canvas.line(540, 0, 540, 102, 1, 2);
        center(tr("设置"), 540, 32, 144, 26);
        hits.push_back({540, 0, 144, 104, Settings});
    }
    if (library_listing_dirty && card_available && library_listing_refresh != LibraryListingRefresh::ReorderVisible) {
        footer_bar(tr("正在读取书库目录…"));
        return;
    }
    int top = 104;
    if (card_available && library_resume() && library_search.empty()) {
        constexpr int resume_top = 128, resume_height = 206;
        std::string position;
        if (has_book() && page.end > page.start) position = chapter_label() + " · " + book_percent();
        else if (!has_book()) {
            if (async_content) {
                if (library_resume_position) position = *library_resume_position;
                else if (cover_attempts < kCoverAttempts) request_library_item(last_book).position = true;
            } else {
                const auto recalled = store.recalled_position(last_book, settings.language);
                if (!recalled.second.empty()) position = recalled.first + " · " + recalled.second;
            }
        }
        if (picco()) rounded_rect(24, resume_top, 636, resume_height, 18, 2, kPiccoCard, false);
        else outline(24, resume_top, 636, resume_height, 3);
        text(tr("继续阅读"), 48, 146, 22, 520, picco() ? 6 : 3);
        const auto recent = has_book() ? book_path : last_book;
        const auto cover = draw_cover(Entry{recent, basename(recent), false}, 48, 184, decode,
                                      kContinueCoverWidth, kContinueCoverHeight);
        undecoded = undecoded || cover == Cover::Undecoded;
        if (cover == Cover::Drawn) {
            if (picco()) soften_corners(47, 183, kContinueCoverWidth + 2, kContinueCoverHeight + 2, 6, 3);
            else outline(47, 183, kContinueCoverWidth + 2, kContinueCoverHeight + 2);
        }
        const int left = cover == Cover::Drawn ? 168 : 48;
        const int width = cover == Cover::Drawn ? 420 : 540;
        std::string resume_title = current_book_label();
        for (const char* suffix : {".epub", ".txt", ".EPUB", ".TXT"})  // Fork: no file extension on the card.
            if (resume_title.size() > std::strlen(suffix) &&
                resume_title.compare(resume_title.size() - std::strlen(suffix), std::string::npos, suffix) == 0)
                resume_title.resize(resume_title.size() - std::strlen(suffix));
        title_lines(font, resume_title, left, 182, width, 30, true);
        const auto date = library_listing.recent ? recent_date(library_listing.resume_opened_at) : "";
        if (!date.empty()) position += (position.empty() ? "" : " · ") + date;
        if (picco()) {
            // Picco: thin progress bar above a gray status line, caret instead of a guillemet.
            const auto percent_at = position.rfind('%');
            int percent = -1;
            if (percent_at != std::string::npos) {
                auto digits = percent_at;
                while (digits > 0 && position[digits - 1] >= '0' && position[digits - 1] <= '9') --digits;
                if (digits < percent_at && percent_at - digits <= 3)
                    percent = std::min(100, std::stoi(position.substr(digits, percent_at - digits)));
            }
            if (percent >= 0) {
                canvas.fill_rect(left, 270, width, 3, 12);
                canvas.fill_rect(left, 269, width * percent / 100, 5, 1);
            }
            text(position.empty() ? ui : font, position.empty() ? tr("打开后恢复已保存的位置") : position, left, 284, 20, width, 6);
            ui_icon(ui_icons::kCaretRight, 624, resume_top + resume_height / 2, 1);
        } else {
            text(position.empty() ? ui : font, position.empty() ? tr("打开后恢复已保存的位置") : position, left, 288, 22, width, 3);
            text("›", 620, top_for_middle(ui, 28, resume_top + resume_height / 2), 28, 30);
        }
        hits.push_back({24, resume_top, 636, resume_height, Tools});
        top = resume_top + resume_height + 20;
    }
    if (library_listing.entries.empty() && !library_listing.omitted_entry && library_filter != LibraryFilter::All &&
        card_available && !library_scan_failed()) {
        text(trf("没有「{filter}」的书", {{"filter", library_filter_label()}}), 36, top + 120, 34, 612, 1, true);
        button(LibraryFilterNext, tr("显示全部"), 24, top + 200, 636, 96);
        footer_bar(notice());
        return;
    }
    if (library_listing.entries.empty() && !library_listing.omitted_entry) {
        if (card_available && !library_scan_failed() && folder.empty() && top == 104) {
            draw_first_use();
            footer_bar(library_listing.status == LibraryScan::Complete ? notice() : library_scan_notice());
            return;
        }
        const int y = top + 120;
        if (!card_available || library_scan_failed()) {
            draw_library_problem(top);
        } else {
            text(folder.empty() ? tr("书库里还没有书") : tr("这个文件夹是空的"), 36, y, 40, 612, 1, true);
            const int height = wrapped(folder.empty() ? trf("把 EPUB 或 TXT 放入{path}，或使用「导入」。", {{"path", library_location()}})
                                                      : tr("用「导入」把 EPUB 或 TXT 复制到 TF 卡，或返回上一级。"), 36, y + 76, 612, 28);
            button(Import, tr("导入"), 24, y + 104 + height, 636, 96);
        }
        footer_bar(library_listing.status == LibraryScan::Complete ? notice() : library_scan_notice());
        schedule_library_details();
        return;
    }
    const auto size = library_page_size(), begin = library_begin();
    const auto end = std::min(begin + size, library_listing.entries.size());
    const auto folders = library_listing.folder_count;
    const auto books = library_listing.entries.size() - folders;
    const bool show_book_count = books || library_listing.omitted_entry;
    const bool mixed_count = folders && show_book_count;
    std::string count;
    if (show_book_count)
        count = library_listing.omitted_entry
            ? (mixed_count ? trf("另有 {count} 本", {{"count", std::to_string(books)}})
                           : trf("另有 {count} 本书", {{"count", std::to_string(books)}}))
            : (mixed_count ? trf("{count} 本", {{"count", std::to_string(books)}})
                           : trf("{count} 本书", {{"count", std::to_string(books)}}));
    if (folders)
        count += (count.empty() ? "" : " · ") + trf("{count} 个文件夹", {{"count", std::to_string(folders)}});
    constexpr int controls_height = 88, controls_label_size = 22;
    const int controls_middle = top + controls_height / 2;
    const int count_size = mixed_count ? 20 : controls_label_size;
    if (picco() && dashboard_browse) {
        const auto chip = std::string(library_filter_label());
        const int chip_w = text_width(chip, 22) + 64;
        const bool filtered = library_filter != LibraryFilter::All;
        rounded_rect(28, controls_middle - 24, chip_w, 48, 24, 2, filtered ? kPiccoSelect : kPiccoEdge, filtered);
        text(chip, 28 + 20, top_for_middle(ui, 22, controls_middle), 22, chip_w - 52, 1, filtered);
        const int caret_x = 28 + chip_w - 24;
        canvas.line(caret_x - 5, controls_middle - 3, caret_x, controls_middle + 3, 1, 2);
        canvas.line(caret_x + 5, controls_middle - 3, caret_x, controls_middle + 3, 1, 2);
        const auto shown = trf("{count} 本", {{"count", std::to_string(books)}});
        text(shown, 28 + chip_w + 14, top_for_middle(ui, 20, controls_middle), 20, 252 - chip_w, 3);
        hits.push_back({16, top, chip_w + 24, controls_height, LibraryFilterNext});
    } else if (text_width(count, count_size) > 252) {
        const int count_height = title_lines(count, 0, 0, 252, count_size, false, 2, 3, false);
        title_lines(count, 36, top + (controls_height - count_height) / 2, 252, count_size, false, 2, 3);
    } else {
        text(count, 36, top_for_middle(ui, count_size, controls_middle), count_size, 252, 3);
    }
    constexpr int controls_button_height = 60;
    const int controls_button_top = controls_middle - controls_button_height / 2;
    const auto controls_begin = hits.size();
    const char* sort_label = library_sort == "recent" ? (library_listing.recent ? tr("最近阅读 ⇅") : tr("书名（回退）")) :
        library_sort == "name_desc" ? tr("书名 ↓") : tr("书名 ↑");
    if (picco()) {
        // Picco: plain sort label and a two-icon segmented switch (list / grid); same hit areas as upstream.
        std::string sort_text = sort_label;
        if (sort_text.size() > 4 && sort_text.compare(sort_text.size() - 4, 4, " ⇅") == 0) sort_text.resize(sort_text.size() - 4);
        const int sort_w = std::min(text_width(sort_text, controls_label_size), 130);
        text(sort_text, 452 - sort_w - 16, top_for_middle(ui, controls_label_size, controls_middle), controls_label_size, 130, 1);
        canvas.line(452, controls_middle - 8, 446, controls_middle - 2, 1, 2);
        canvas.line(452, controls_middle + 8, 446, controls_middle + 2, 1, 2);
        canvas.line(452, controls_middle - 8, 458, controls_middle - 2, 1, 2);
        canvas.line(452, controls_middle + 8, 458, controls_middle + 2, 1, 2);
        hits.push_back({300, controls_button_top, 164, controls_button_height, LibrarySort});
        constexpr int seg_x = 484, seg_w = 176, seg_h = 52;
        const int seg_y = controls_middle - seg_h / 2;
        rounded_rect(seg_x, seg_y, seg_w, seg_h, seg_h / 2, 2, 1, false);
        const int half = seg_w / 2;
        rounded_rect(library_grid ? seg_x + half : seg_x, seg_y, half, seg_h, seg_h / 2, 2, kPiccoSelect, true);
        rounded_rect(seg_x, seg_y, seg_w, seg_h, seg_h / 2, 2, 1, false);
        ui_icon(ui_icons::kList, seg_x + half / 2, controls_middle, 1, ui_icons::kSize, library_grid ? 15 : kPiccoSelect);
        const std::uint8_t grid_ink = 1;
        const int gx = seg_x + half + half / 2 - 13, gy = controls_middle - 13;
        for (int r = 0; r < 2; ++r)
            for (int c = 0; c < 2; ++c) canvas.fill_rect(gx + c * 15, gy + r * 15, 11, 11, grid_ink);
        hits.push_back({476, controls_button_top, 92, controls_button_height, LibraryList});
        hits.push_back({568, controls_button_top, 92, controls_button_height, LibraryGrid});
    } else {
    button(LibrarySort, sort_label, 300, controls_button_top, 164, controls_button_height, false, controls_label_size);
    button(LibraryList, tr("列表"), 476, controls_button_top, 92, controls_button_height, !library_grid, controls_label_size);
    button(LibraryGrid, tr("卡片"), 568, controls_button_top, 92, controls_button_height, library_grid, controls_label_size);
    }
    for (auto i = controls_begin; i < hits.size(); ++i) {
        hits[i].y = top;
        hits[i].h = controls_height;
    }
    if (picco()) dotted_rule(36, 648, top + controls_height);
    else canvas.line(0, top + controls_height, 683, top + controls_height, 1, 2);
    for (std::size_t i = begin; i < end; ++i) {
        auto &entry = library_listing.entries[i];
        describe(entry);
        const auto label = entry_title(entry);
        if (library_grid) {
            const int x = 36 + static_cast<int>((i - begin) % 3) * 214;
            // Picco: a little more air between rows so a title never touches the cover below.
            const int y = picco() ? top + 100 + static_cast<int>((i - begin) / 3) * 332
                                  : top + 112 + static_cast<int>((i - begin) / 3) * 320;
            if (entry.directory && picco()) {
                // Picco folder card: rounded outline with a tab and the name centred.
                rounded_rect(x + 8, y, 72, 26, 8, 2, 1, true);
                rounded_rect(x, y + 16, kLibraryCoverWidth, kLibraryCoverHeight - 16, 14, 2, 1, false);
                const int lines = title_lines(font, label, 0, 0, kLibraryCoverWidth - 32, 28, true, 3, 1, false, true);
                title_lines(font, label, x + 16, y + 16 + (kLibraryCoverHeight - 16 - lines) / 2, kLibraryCoverWidth - 32, 28,
                            true, 3, 1, true, true);
            } else if (entry.directory) {
                canvas.fill_rect(x, y, 84, 2, 1);
                canvas.fill_rect(x, y, 2, 22, 1);
                canvas.fill_rect(x + 82, y, 2, 22, 1);
                outline(x, y + 22, kLibraryCoverWidth, kLibraryCoverHeight - 22);
                title_lines(font, label, x + 18, y + 162, 148, 28, true);
            } else {
                const auto cover = draw_cover(entry, x, y, decode);
                undecoded = undecoded || cover == Cover::Undecoded;
                if (cover != Cover::Drawn) {
                    title_lines(font, label, x + 18, y + 20, 148, 28, true, 4);
                    canvas.fill_rect(x + 18, y + 228, 48, 2, 1);
                }
                if (picco()) soften_corners(x, y, kLibraryCoverWidth, kLibraryCoverHeight, 10, cover == Cover::Drawn ? 3 : 1);
                else outline(x, y, kLibraryCoverWidth, kLibraryCoverHeight);
            }
            if (entry.directory) text(entry.status, x, y + 264, 22, kLibraryCoverWidth, 3);
            else {
                // Card layout: reading progress bar under the cover, then title and status.
                const auto percent_at = entry.status.rfind('%');
                int percent = -1;
                if (percent_at != std::string::npos) {
                    auto digits = percent_at;
                    while (digits > 0 && entry.status[digits - 1] >= '0' && entry.status[digits - 1] <= '9') --digits;
                    if (digits < percent_at && percent_at - digits <= 3)
                        percent = std::min(100, std::stoi(entry.status.substr(digits, percent_at - digits)));
                }
                if (percent >= 0) {
                    canvas.fill_rect(x, y + kLibraryCoverHeight + 4, kLibraryCoverWidth, 4, 12);
                    canvas.fill_rect(x, y + kLibraryCoverHeight + 4, kLibraryCoverWidth * percent / 100, 4, 1);
                }
                text(font, label, x, y + kLibraryCoverHeight + 12, 22, kLibraryCoverWidth, 1, true);
                text(entry.status, x, y + kLibraryCoverHeight + (picco() ? 38 : 42), 20, kLibraryCoverWidth, 3);
            }
            if (selecting && !entry.directory)
                selection_mark(x + kLibraryCoverWidth - 28, y + 28, library_selected.count(entry.path) != 0);
            hits.push_back({x, y, kLibraryCoverWidth, kLibraryCoverHeight + 68, EntryBase + static_cast<int>(i)});
        } else {
            constexpr int row_height = library_list_row_height, content_right = 648;
            constexpr int list_top_gap = 10;
            const int y = top + controls_height + list_top_gap + static_cast<int>(i - begin) * row_height;
            const int row_middle = y + row_height / 2;
            constexpr int divider_width = 2;
            const int cover_top = row_middle - (kRowCoverHeight + divider_width) / 2;
            const auto cover = entry.directory ? Cover::None : draw_cover(entry, 37, cover_top, decode,
                                                                            kRowCoverWidth, kRowCoverHeight);
            undecoded = undecoded || cover == Cover::Undecoded;
            const bool has_cover_slot = cover != Cover::None;
            if (has_cover_slot) {
                if (picco()) soften_corners(36, cover_top - 1, kRowCoverWidth + 2, kRowCoverHeight + 2, 5, 3);
                else outline(36, cover_top - 1, kRowCoverWidth + 2, kRowCoverHeight + 2);
            }
            const int left = has_cover_slot ? 118 : 36;
            const auto date = library_listing.recent ? recent_date(entry.opened_at) : "";
            const auto status = entry.directory ? entry.status + " ›" : entry.status;
            const int status_size = date.empty() ? 22 : 20;
            const int status_width = std::min(text_width(status, status_size), 200);
            const int date_width = std::min(text_width(date, 22), 200);
            const int title_width = content_right - 20 - left - std::max(status_width, date_width);
            const int single_line_top = top_for_middle(font, 28, row_middle);
            const int title_top = text_width(font, label, 28) <= title_width ? single_line_top : single_line_top - 18;
            title_lines(font, label, left, title_top, title_width, 28);
            if (!date.empty()) {
                text(date, content_right - date_width, top_for_middle(ui, 22, row_middle - 18), 22, date_width, 3);
            }
            text(status, content_right - status_width, top_for_middle(ui, status_size, row_middle + (date.empty() ? 0 : 18)),
                 status_size, status_width, 3);
            canvas.line(36, y + row_height - 1, content_right, y + row_height - 1, 12, divider_width);
            if (selecting && !entry.directory) {
                canvas.fill_rect(568, y + 4, 92, row_height - 8, 15);
                selection_mark(624, row_middle, library_selected.count(entry.path) != 0);
            }
            hits.push_back({24, y, 636, row_height, EntryBase + static_cast<int>(i)});
        }
    }
    footer_bar(library_listing.status != LibraryScan::Complete ? library_scan_notice() : notice(),
               library_page, library_pages());
    if (selecting && library_delete_confirm) {
        const auto count = std::to_string(library_selected.size());
        hits.clear();
        picco_dialog(trf("删除 {count} 本书？", {{"count", count}}), "", "",
                     tr("将删除 TF 卡中的原书文件。阅读记录和排版设置会保留；把同一本书放回原文件夹并使用原文件名，即可恢复。"),
                     {LibraryDeleteConfirm, trf("删除 {count} 本", {{"count", count}})}, {LibraryDeleteCancel, tr("取消")});
    }
    if (async_content) schedule_library_details();
    else if (undecoded)
        deferred = [this] {
            if (view != View::Library) return;
            draw_library(true);
            overlay();
        };
}

void ReaderApp::Impl::draw_home(bool decode) {
    auto& font = library_text_font();
    canvas.fill_rect(0, 0, 684, 1216, 15);
    status_strip();
    bool undecoded = false;
    const std::string current = has_book() ? book_path : last_book;
    constexpr int cover_w = 300, cover_h = 408, cover_x = (684 - cover_w) / 2, cover_y = 44;
    constexpr int side_w = 216, side_h = 294, side_y = cover_y + (cover_h - side_h) / 2;
    // Fork: carousel of the current book and other recently opened books; neighbours peek in from both edges.
    const auto recents = home_recents();
    if (home_focus > recents.size()) home_focus = 0;
    const std::size_t count = recents.size() + (current.empty() ? 0 : 1);
    const auto entry_at = [&](std::size_t k) -> Entry* {  // nullptr = the current book
        if (!current.empty()) { if (!k) return nullptr; --k; }
        return k < recents.size() ? &library_listing.entries[recents[k]] : nullptr;
    };
    const auto parse_percent = [](const std::string& value) {
        const auto at = value.rfind('%');
        if (at == std::string::npos) return std::string();
        auto start = at;
        while (start > 0 && (std::isdigit(static_cast<unsigned char>(value[start - 1])) || value[start - 1] == '.')) --start;
        return start < at ? value.substr(start, at - start + 1) : std::string();
    };
    for (int side = -1; side <= 1; side += 2) {
        if (count < 2) continue;
        // Wraps around, so both edges always show a neighbouring book.
        const std::size_t k = (home_focus + count + side) % count;
        Entry* other = entry_at(k);
        const auto path = other ? other->path : current;
        if (other) describe(*other);
        constexpr int peek = 56;
        const int x = side < 0 ? peek - side_w : 684 - peek;
        const auto cover = draw_cover(other ? *other : Entry{current, basename(current), false}, x, side_y, decode, side_w, side_h);
        undecoded = undecoded || cover == Cover::Undecoded;
        if (cover != Cover::Drawn) canvas.fill_rect(x, side_y, side_w, side_h, 13);
        if (picco()) soften_corners(x, side_y, side_w, side_h, 10, 3); else outline(x, side_y, side_w, side_h);
        (void)path;
        hits.push_back({side < 0 ? 0 : 684 - peek - 40, side_y, peek + 40, side_h, side < 0 ? Prev : Next});
    }
    std::string title, author, percent;
    Entry* focused = current.empty() ? nullptr : entry_at(home_focus);
    if (focused) {
        describe(*focused);
        const auto cover = draw_cover(*focused, cover_x, cover_y, decode, cover_w, cover_h);
        undecoded = undecoded || cover == Cover::Undecoded;
        title = entry_title(*focused);
        if (cover != Cover::Drawn) {
            canvas.fill_rect(cover_x, cover_y, cover_w, cover_h, 14);
            title_lines(font, title, cover_x + 24, cover_y + 40, cover_w - 48, 30, true, 5);
        }
        if (picco()) soften_corners(cover_x, cover_y, cover_w, cover_h, 12, 3); else outline(cover_x, cover_y, cover_w, cover_h, 2);
        hits.push_back({cover_x, cover_y, cover_w, cover_h,
                        EntryBase + static_cast<int>(recents[home_focus - 1])});
        percent = parse_percent(focused->status);
        for (const char* suffix : {".epub", ".txt"})
            if (title.size() > std::strlen(suffix) && title.compare(title.size() - std::strlen(suffix), std::string::npos, suffix) == 0)
                title.resize(title.size() - std::strlen(suffix));
    } else if (!current.empty()) {
        const auto cover = draw_cover(Entry{current, basename(current), false}, cover_x, cover_y, decode, cover_w, cover_h);
        undecoded = undecoded || cover == Cover::Undecoded;
        if (cover != Cover::Drawn) {
            canvas.fill_rect(cover_x, cover_y, cover_w, cover_h, 14);
            title_lines(font, current_book_label(), cover_x + 24, cover_y + 40,
                        cover_w - 48, 30, true, 5);
        }
        if (picco()) soften_corners(cover_x, cover_y, cover_w, cover_h, 12, 3); else outline(cover_x, cover_y, cover_w, cover_h, 2);
        hits.push_back({cover_x, cover_y, cover_w, cover_h, Tools});
        title = current_book_label();
        if (!has_book())
            for (auto& entry : library_listing.entries)
                if (entry.path == current) { describe(entry); title = entry_title(entry); break; }
        for (const char* suffix : {".epub", ".txt"})
            if (title.size() > std::strlen(suffix) && title.compare(title.size() - std::strlen(suffix), std::string::npos, suffix) == 0)
                title.resize(title.size() - std::strlen(suffix));
        if (has_book()) author = document.metadata().author;
        std::string position;
        if (has_book() && page.end > page.start) percent = book_percent();
        else if (!has_book()) {
            if (async_content) {
                if (library_resume_position) position = *library_resume_position;
                else if (cover_attempts < kCoverAttempts) request_library_item(last_book).position = true;
            } else position = store.recalled_position(last_book, settings.language).second;
            percent = parse_percent(position);
        }
    } else {
        canvas.fill_rect(cover_x, cover_y, cover_w, cover_h, 14);
        if (picco()) soften_corners(cover_x, cover_y, cover_w, cover_h, 12, 3); else outline(cover_x, cover_y, cover_w, cover_h, 2);
        center(tr("书库里还没有书"), cover_x, cover_y + cover_h / 2 - 16, cover_w, 24, 3);
    }
    if (count > 1) {
        // Position dots under the carousel.
        const int dots = static_cast<int>(std::min<std::size_t>(count, 12)), gap = 18;
        const int start = 342 - (dots - 1) * gap / 2;
        for (int i = 0; i < dots; ++i) {
            const bool on = static_cast<std::size_t>(i) == std::min<std::size_t>(home_focus, 11);
            if (on) rounded_rect(start + i * gap - 5, cover_y + cover_h + 212, 10, 10, 5, 2, 1, true);
            else rounded_rect(start + i * gap - 3, cover_y + cover_h + 214, 6, 6, 3, 1, 8, true);
        }
    }
    if (!title.empty()) {
        const int width = std::min(text_width(font, title, 30), 620);
        text(font, title, (684 - width) / 2, cover_y + cover_h + 22, 30, 620, 1, true);
    }
    if (!author.empty()) {
        const int width = std::min(text_width(font, author, 22), 620);
        text(font, author, (684 - width) / 2, cover_y + cover_h + 66, 22, 620, 3);
    }
    if (!percent.empty()) {
        center(percent, 0, cover_y + cover_h + 100, 684, 48, 1, true);
        const double value = std::atof(percent.c_str());
        const int bar_y = cover_y + cover_h + 186, filled = 24 + static_cast<int>(636 * std::clamp(value, 0., 100.) / 100);
        canvas.fill_rect(24, bar_y, filled - 24, 4, 1);
        dotted_rule(filled + 4, 660, bar_y + 1, 3);
    }
    // 2 x 2 menu.
    const struct { int id; const std::uint8_t* icon; const char* label; } tiles[] = {
        {HomeBooks, ui_icons::kBooks, "书库"}, {Import, ui_icons::kTransfer, "导入"},
        {StatisticsOpen, ui_icons::kChart, "阅读统计"}, {Settings, ui_icons::kGear, "设置"}};
    constexpr int menu_top = 736, tile_h = 210;
    for (int i = 0; i < 4; ++i) {
        const int x = (i % 2) * 342, y = menu_top + (i / 2) * tile_h;
        ui_icon(tiles[i].icon, x + 72, y + tile_h / 2, 1);
        text(tr(tiles[i].label), x + 112, top_for_middle(ui, 30, y + tile_h / 2), 30, 224, 1);
        hits.push_back({x, y, 342, tile_h, tiles[i].id});
    }
    if (async_content) schedule_library_details();
    else if (undecoded)
        deferred = [this] {
            if (view != View::Library) return;
            draw_library(true);
            overlay();
        };
}

void ReaderApp::Impl::schedule_library_details() {
    if (visible_requests.empty()) return;
    auto& request = pending_covers.emplace();
    request.kind = ContentJob::Kind::LibraryCovers;
    request.root = root;
    request.generation = cover_generation;
    request.covers = std::move(visible_requests);
    request.library_language = settings.language;
    request.return_cached_library_covers_first = cover_attempts == 0;
}

void ReaderApp::Impl::inspect_book(const std::string &path, bool keep_message) {
    if (!keep_message) message.clear();
    ++detail_generation;
    detail_statistics_ms.reset();
    detail_statistics_due = true;
    detail_path = path; detail_metadata = {}; detail_progress = {}; detail_cover.reset();
    detail_position.clear(); detail_error.clear(); detail_size.reset();
    if (async_content && safe_existing(root, path)) {
        abandon_content(); invalidate_counting(); release_counting();
        begin_open(path, ContentJob::Kind::Inspect); return;
    }
    struct stat st{};
    if (!safe_existing(root, path) || stat((root + "/" + path).c_str(), &st) != 0 || !S_ISREG(st.st_mode)) {
        detail_error = tr("原文件不可用，请检查 TF 卡。");
    } else {
        detail_size = st.st_size;
        EpubDocument inspected;
        if (inspected.open(root + "/" + path, detail_error)) {
            const auto *source = &inspected;
            detail_metadata = source->metadata();
            detail_progress = store.load_progress(path, detail_metadata.book_id, revision_for(path, detail_metadata));
            if (detail_progress.record) {
                const auto &anchor = detail_progress.record->anchor;
                for (const auto &item : source->toc())
                    if (item.resource == anchor.resource) { detail_position = item.label; break; }
                if (detail_position.empty()) detail_position = tr("已保存阅读位置");
            }
        }
    }
    draw_details();
}

void ReaderApp::Impl::draw_detail_statistics_row() {
    const bool no_records = detail_statistics_ms && !*detail_statistics_ms;
    const auto value = no_records ? std::string(tr("暂无记录")) :
        detail_statistics_ms ? statistics_duration(*detail_statistics_ms) : std::string{};
    value_row(StatisticsOpenBook, statistics_entry(true), "", value,
              book_details_statistics_region.y, book_details_statistics_region.height,
              false, true, false, true, no_records ? 3 : 1);
}

void ReaderApp::Impl::redraw_detail_statistics_row() {
    detail_statistics_redraw = false;
    const auto& region = book_details_statistics_region;
    canvas.fill_rect(region.x, region.y, region.width, region.height, 15);
    hits.erase(std::remove_if(hits.begin(), hits.end(), [](const Hit& hit) {
        return hit.id == StatisticsOpenBook;
    }), hits.end());
    draw_detail_statistics_row();
    draw_row_groups();
    display.present({{"ui", 0, 0, ++ui_sequence}, {}, FramePurpose::Overlay,
                     RefreshIntent::Content, region});
}

void ReaderApp::Impl::draw_details() {
    view = View::BookDetails;
    detail_statistics_redraw = false;
    hits.clear(); canvas.clear(); header(tr("书籍详情"), Back, tr("书库"));
    auto& font = library_text_font();
    const auto title = detail_metadata.title.empty() ? basename(detail_path) : detail_metadata.title;
    struct stat info{};
    std::vector<std::uint8_t> cover;
    if (async_content) { if (detail_cover) cover = detail_cover->pixels(); }
    else if (detail_error.empty() && stat((root + "/" + detail_path).c_str(), &info) == 0)
        cover = cover_pixels(detail_path, info, 120, 160, false);
    const bool covered = !cover.empty();
    if (covered) blit(cover, 36, 140, 120, 160);
    const int title_x = covered ? 180 : 36, title_width = covered ? 468 : 612;
    int size = 32;
    while (size > 22 && wrapped(font, title, 0, 0, title_width, size, false) > 160) size -= 2;
    title_lines(font, title, title_x, 140, title_width, size, true, 4);
    text(detail_metadata.author.empty() ? ui : font, detail_metadata.author.empty() ? tr("作者未知") : detail_metadata.author, 36, 324, 24, 612, 3);
    if (picco()) dotted_rule(24, 660, 378);
    else canvas.line(24, 378, 660, 378, 1, 2);
    const auto info_row = [&](const char* label, const std::string& value, graphics::Font& value_font, int middle) {
        constexpr int label_left = 36, value_left = 186, content_right = 648, size = 24;
        text(label, label_left, top_for_middle(ui, size, middle), size, value_left - label_left - 20, 3);
        text(value_font, value, value_left, top_for_middle(value_font, size, middle), size, content_right - value_left);
    };
    const auto progress = detail_progress.record ? detail_position :
        (detail_progress.status == StoreStatus::Missing || detail_progress.status == StoreStatus::Cleared)
        ? tr("尚无本地阅读记录") : tr("阅读记录无法验证");
    const auto sync = txt_name(detail_path) ? tr("仅本地") :
        detail_path == book_path && detail_metadata.book_id == document.metadata().book_id ? sync_badge() : tr("打开书籍后检查");
    info_row(tr("进度"), progress, detail_progress.record ? font : ui, 430);
    info_row(tr("同步"), sync, ui, 500);
    info_row(tr("原书占用"), detail_size ? file_size(*detail_size) : tr("未知"), ui, 570);
    if (detail_error.empty()) button(DetailOpen, detail_progress.record ? tr("继续阅读") : tr("打开书籍"), 36, 630, 612, 96, true);
    else wrapped(trf("无法打开：{reason}。", {{"reason", reason(detail_error, tr("无法解析文件内容"))}}), 36, 620, 612, 24);
    if (!picco()) canvas.line(0, 756, 683, 756, 1, 3);
    if (detail_error.empty()) draw_detail_statistics_row();
    if (detail_error.empty()) button(DetailReset, tr("清除本地阅读进度"), 36, 884, 612, 96);
    button(DetailDelete, tr("删除原书文件"), 36, 996, 612, 96);
    footer_bar(notice());
}

void ReaderApp::Impl::manage_book() {
    if (!bookmark_io_ready()) return;
    if (detail_path == book_path) {
        cancel_sync();
        session.open("", "", writer);
        document.close(); book_path.clear(); release_author_fonts(); release(chapter); page = {};
        links.clear(); clear_page_history(); link_return.reset(); confirmed_link_return.reset();
        sync_return = confirmed_sync_return = false;
        last_recorded.clear();
    }
    abandon_content(); foreground_job.reset(); stop_covers(); clear_prefetch();
    stop_counting_job();
    identities.clear();
    font_identity.clear(); font_scan.reset(); effective_font.clear();
    const auto result = store.manage_book(management_snapshot, delete_original, detail_metadata.book_id, revision_for(detail_path, detail_metadata));
    if (result != StoreStatus::Ok) {
        error(result == StoreStatus::ExternalChange ? tr("文件已被外部修改，操作未执行。请重新打开书籍详情。") :
              tr("操作未完成，请检查 TF 卡并重新打开详情核实文件状态。"));
        return;
    }
    if (acknowledged_record && acknowledged_record->book_id == detail_metadata.book_id) acknowledged_record.reset();
    if (unconfirmed_upload && unconfirmed_upload->record.book_id == detail_metadata.book_id) unconfirmed_upload.reset();
    covers.erase(std::remove_if(covers.begin(), covers.end(), [&](const auto& cover) { return cover.path == detail_path; }), covers.end());
    if (delete_original) {
        if (last_book == detail_path) last_book.clear();
        message = tr("原书已删除，阅读记录保留");
        scan_library(); draw_library();
    } else {
        store.save_cache(FileStore::position_cache_name(detail_path), "");
        if (last_book == detail_path) library_resume_position.reset();
        for (auto& entry : library_listing.entries) {
            if (entry.path == detail_path) { entry.described = false; entry.status.clear(); break; }
        }
        message = tr("本地进度已清除，云端记录未修改");
        inspect_book(detail_path, true);
    }
    overlay();
}

void ReaderApp::Impl::library_fork_control(int id) {
    switch (id) {
    case LibraryFilterNext:
        library_filter = library_listing.entries.empty() && library_filter != LibraryFilter::All ? LibraryFilter::All :
            library_filter == LibraryFilter::All ? LibraryFilter::Reading :
            library_filter == LibraryFilter::Reading ? LibraryFilter::Unread :
            library_filter == LibraryFilter::Unread ? LibraryFilter::Finished : LibraryFilter::All;
        library_page = 0;
        library_listing_dirty = true;
        scan_library(LibraryScanMode::Navigate);
        break;
    case LibrarySelect:
        library_selecting = !library_selecting;
        library_selected.clear();
        library_delete_confirm = false;
        break;
    case LibraryDeleteSelected:
        if (library_selecting && !library_selected.empty()) library_delete_confirm = true;
        break;
    case LibraryDeleteCancel:
        library_delete_confirm = false;
        break;
    case LibraryDeleteConfirm:
        library_delete_confirm = false;
        defer(tr("正在删除…"), [this] { delete_selected_books(); });
        return;
    default: return;
    }
    draw_library(); overlay();
}

void ReaderApp::Impl::delete_selected_books() {
    if (!bookmark_io_ready()) return;
    if (library_selected.count(book_path)) {
        cancel_sync();
        session.open("", "", writer);
        document.close(); book_path.clear(); release_author_fonts(); release(chapter); page = {};
        links.clear(); clear_page_history(); link_return.reset(); confirmed_link_return.reset();
        sync_return = confirmed_sync_return = false;
        last_recorded.clear();
    }
    abandon_content(); foreground_job.reset(); stop_covers(); clear_prefetch();
    stop_counting_job();
    std::size_t deleted = 0, failed = 0;
    for (const auto& path : library_selected) {
        BookSnapshot snapshot;
        if (store.book_snapshot(path, snapshot) != StoreStatus::Ok ||
            store.manage_book(snapshot, true, "", "") != StoreStatus::Ok) { ++failed; continue; }
        ++deleted;
        covers.erase(std::remove_if(covers.begin(), covers.end(), [&](const auto& cover) { return cover.path == path; }), covers.end());
        if (last_book == path) last_book.clear();
    }
    library_selected.clear();
    library_selecting = false;
    message = failed ? trf("已删除 {deleted} 本，{failed} 本未删除", {{"deleted", std::to_string(deleted)}, {"failed", std::to_string(failed)}})
                     : trf("已删除 {count} 本书，阅读记录保留", {{"count", std::to_string(deleted)}});
    library_listing_dirty = true;
    scan_library(); draw_library(); overlay();
}

}
