#include "app_impl.h"
#include "default_sleep_cover.h"

#include <memory>
#include <new>

#define MINIZ_NO_ZLIB_COMPATIBLE_NAMES
#include "miniz.h"

namespace pico_page {
namespace {

constexpr int kSleepCoverWidth = 684;
constexpr int kSleepCoverHeight = 1040;
constexpr int kSleepCoverLowBatteryPercent = 20;

bool draw_default_sleep_cover(graphics::Canvas& canvas) {
    if (canvas.width() != kSleepCoverWidth || canvas.height() < kSleepCoverHeight) return false;
    std::unique_ptr<tinfl_decompressor> decoder(new (std::nothrow) tinfl_decompressor);
    if (!decoder) return false;
    tinfl_init(decoder.get());
    const std::size_t cover_bytes = std::size_t(canvas.stride()) * kSleepCoverHeight;
    std::size_t input_bytes = sizeof(kDefaultSleepCover);
    std::size_t output_bytes = cover_bytes;
    auto* pixels = canvas.data();
    const auto status = tinfl_decompress(decoder.get(), kDefaultSleepCover, &input_bytes,
        pixels, pixels, &output_bytes, TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    if (status == TINFL_STATUS_DONE && input_bytes == sizeof(kDefaultSleepCover) && output_bytes == cover_bytes)
        return true;
    canvas.clear();
    return false;
}

}

void ReaderApp::Impl::prepare_custom_sleep(bool sleeping) {
    const auto request_storage = std::make_unique<ContentJob::Request>(); auto& request = *request_storage;
    request.kind = ContentJob::Kind::LockScreen; request.root = root;
    request.sleep_image = settings.sleep_image; request.generation = counting_generation;
    request.sleep_overlay = settings.sleep_overlay;
    request.lock_screen_prepare = !sleeping; request.preview = sleeping;
    request.lock_screen_shown = custom_rotation_shown;
    if (!sleeping) {
        ++custom_prepare_attempts;
        custom_retry_at = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    }
    if (sleeping) {
        if (!custom_sleep_deadline) custom_sleep_deadline = std::chrono::steady_clock::now() + kLockScreenPrepareBudget;
        request.lock_screen_deadline = *custom_sleep_deadline;
        custom_sleep_attempted = true; custom_sleep_image.reset(); custom_notice.clear();
        custom_notice_pending = false; custom_rotation_name.clear();
        if (std::chrono::steady_clock::now() >= *custom_sleep_deadline) { custom_notice = tr("休眠图片准备超时"); return; }
    }
    if (sleeping && settings.sleep_overlay) {
#ifdef ESP_PLATFORM
        if (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < 342U * 1216 + 768U * 1024 ||
            heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) < 342U * 1216) {
            custom_notice = tr("图片准备内存不足"); return;
        }
#endif
        request.lock_background = std::make_shared<graphics::Canvas>(canvas);
        if (sleep_wait_footer && view == sleep_wait_view)
            std::memcpy(request.lock_background->data() + 342 * footer_top, sleep_wait_footer.get(), kSleepWaitFooterBytes);
        if (view == View::Reading) {
            const int top = reading_status_top();
            request.lock_background->fill_rect(0, top, 684, 1216 - top, 15);
        }
    }
    counting_job = std::make_unique<ContentJob>(std::move(request));
    if (!counting_job->start()) {
        counting_job.reset();
        if (sleeping) custom_notice = tr("休眠图片暂时无法准备");
    }
}

void ReaderApp::Impl::draw_power(const std::string& preview_notice) {
    view = View::PowerSettings;
    hits.clear(); canvas.clear(); header(tr("电源与休眠"), Back, tr("设置"));
    text(tr("休眠画面"), 36, 144, 24, 612, 3);
    const int style_actions[] = {SleepCover, SleepReading, SleepSimple, SleepCustom};
    const char* style_values[] = {"cover", "reading", "simple", "custom"};
    const char* style_labels[] = {tr("书籍封面"), tr("保留正文"), tr("简洁屏保"), tr("自定义图片")};
    if (picco()) {
        // Picco: four rounded chips with a clear gap; the selected one is light gray with black ink.
        for (int i = 0; i < 4; ++i) {
            const int x = 24 + (i % 2) * 318, y = 184 + (i / 2) * 100;
            const bool selected = draft.sleep_screen == style_values[i];
            rounded_rect(x + 6, y + 6, 306, 84, 42, 2, selected ? kPiccoSelect : kPiccoEdge, selected);
            button_label(style_labels[i], x + 6, y + 6, 306, 84, 25, 1, selected);
            hits.push_back({x, y, 318, 100, style_actions[i]});
        }
    } else
    for (int i = 0; i < 4; ++i) {
        const int x = 36 + (i % 2) * 306, y = 192 + (i / 2) * 92;
        const bool selected = draft.sleep_screen == style_values[i];
        if (selected) canvas.fill_rect(x, y, 306, 92, 1);
        center(style_labels[i], x, y + 29, 306, 28, selected ? 15 : 1, selected);
        hits.push_back({x, y, 306, 92, style_actions[i]});
    }
    if (!picco()) {
        outline(36, 192, 612, 184);
        canvas.fill_rect(342, 192, 2, 184, 1);
        canvas.fill_rect(36, 284, 612, 2, 1);
    }
    if (draft.sleep_screen == "custom") {
        button(SleepChoose, tr("选择图片 / 轮播"), 36, 408, 296, 88, false, 26);
        button(SleepPreview, tr("预览"), 352, 408, 296, 88, false, 26);
        text(draft.sleep_image.empty() ? tr("按文件名轮播") : draft.sleep_image, 36, 512, 24, 612, 3);
        value_row(SleepOverlay, tr("叠加当前画面"), tr("点按切换"), draft.sleep_overlay ? tr("开") : tr("关"), 552, 104, true, false);
    } else if (draft.sleep_screen == "cover") note(tr("无可用封面时显示书名与作者。"), 464);
    else if (draft.sleep_screen == "reading") note(tr("保留当前正文，并显示休眠提示。"), 464);
    else note(tr("显示书名、阅读位置与唤醒提示。"), 464);
    const int auto_top = draft.sleep_screen == "custom" ? 680 : 636;
    text(tr("自动休眠"), 36, auto_top, 28, 612, 1, true);
    button(SleepLess, "−", 36, auto_top + 70, 120, 96);
    center(draft.auto_sleep_minutes ? trf("{minutes} 分钟", {{"minutes", std::to_string(draft.auto_sleep_minutes)}}) : tr("关闭"), 168, auto_top + 92, 348, 34);
    button(SleepMore, "+", 528, auto_top + 70, 120, 96);
    note(preview_notice.empty() ? tr("按电源键唤醒；保存失败时不进入休眠。") : preview_notice,
         draft.sleep_screen == "custom" ? 868 : 856);
    button(PowerMenu, tr("关机 / 重启"), 24, 952, 636, 96);
    button(Back, tr("取消"), 24, 1080, 306, 96);
    button(PowerSave, tr("保存设置"), 354, 1080, 306, 96, true);
}

void ReaderApp::Impl::draw_sleep(const std::string &sync_state) {
    sleep_wait_footer.reset();
    sleep_wait_restore_pending = false;
    hits.clear();
    if (card_available) load_fonts();
    const bool show_book = sleep_screen_shows_book();
    if (show_book && !restore_confirmed_position()) return;
    const auto position = show_book ? confirmed_book_position() : std::string{};
    const char *resume_hint = sleep_onboarding ? tr("按电源键继续引导") : sleep_origin == Origin::Settings ? tr("按电源键返回设置") :
                              sleep_origin == Origin::Library || !card_available ? tr("按电源键返回书库") : tr("按电源键继续阅读");
    if (settings.sleep_screen == "custom" && custom_sleep_image) {
        canvas = *custom_sleep_image;
        custom_sleep_image.reset();
        view = View::Sleeping;
        return;
    }
    if (settings.sleep_screen == "simple" || settings.sleep_screen == "custom") {
        canvas.clear();
        text(tr("已休眠"), 72, 440, 40, 540, 1, true);
        text(resume_hint, 72, 512, 26, 540);
        canvas.line(72, 594, 612, 594, 1, 2);
        cover_title(show_book ? document.metadata().title : kProductName, 72, 626, 540, 140, 32);
        if (show_book) {
            const auto chapter = dotted_label(chapter_label());
            const auto suffix = " · " + position;
            const int chapter_width = std::max(0, 540 - text_width(suffix, 22));
            text(body, chapter, 72, 806, 22, chapter_width, 3);
            const int suffix_x = std::min(chapter_width, text_width(body, chapter, 22));
            text(suffix, 72 + suffix_x, 806, 22, 540 - suffix_x, 3);
        } else {
            text(tr("尚未打开书籍"), 72, 806, 22, 540, 3);
        }
        text(show_book ? trf("已保存 · {state}", {{"state", sync_state}}) : "", 72, 854, 22, 540, 3);
        view = View::Sleeping;
        return;
    }
    const bool cover_mode = settings.sleep_screen == "cover";
    const bool reading = show_book && settings.sleep_screen == "reading";
    if (reading) {
        load_fonts();
        if (!render_body(offset)) return;
        for (const auto &line : page.lines)
            if (line.top < 1088 && line.bottom > 1088)
                canvas.fill_rect(0, line.top, 684, line.bottom - line.top + 1, 15);
    } else {
        canvas.clear();
        bool covered = false;
        const auto cover_path = cover_mode ? sleep_cover_path() : std::string{};
        if (cover_mode) {
            if (cover_path.empty()) {
                covered = draw_default_sleep_cover(canvas);
            } else if (async_content) {
                covered = bool(sleep_cover_image);
                if (covered) blit(sleep_cover_image->pixels(), 0, 0, kSleepCoverWidth, kSleepCoverHeight);
                sleep_cover_image.reset();
            } else {
                struct stat info{};
                std::vector<std::uint8_t> cover;
                if (stat((root + "/" + cover_path).c_str(), &info) == 0)
                    cover = cover_pixels(cover_path, info, kSleepCoverWidth, kSleepCoverHeight, true);
                covered = !cover.empty();
                if (covered) blit(cover, 0, 0, kSleepCoverWidth, kSleepCoverHeight);
            }
        }
        if (!covered) {
            if (cover_mode) outline(56, 56, 572, 928, 3);
            cover_title(show_book ? document.metadata().title : kProductName, 112, 286, 460, 384, 76);
            canvas.fill_rect(112, 724, 96, 4, 1);
            text(show_book ? document.metadata().author : tr("个人阅读"), 112, 780, 28, 460);
        }
    }
    const int top = reading ? 1088 : kSleepCoverHeight;
    canvas.fill_rect(0, top, 684, 1216 - top, 1);
    text(tr("已休眠"), 36, top + 24, 30, 290, 15, true);
    if (cover_mode) {
        text(tr("按电源键唤醒"), 36, top + 72, 22, 290, 15);
        if (battery_percent && *battery_percent <= kSleepCoverLowBatteryPercent && !battery_charging)
            text(tr("电量低，请充电"), 36, top_for_middle(ui, 24, top + 126, true), 24, 290, 15, true);
        if (show_book) {
            const auto chapter_entry = current_toc();
            const auto &toc = document.toc();
            if ((!txt_name(book_path) || !document.metadata().txt_headings.empty()) &&
                chapter_entry < toc.size() && !toc[chapter_entry].label.empty())
                text(body, dotted_label(toc[chapter_entry].label), 364, top + 24, 22, 284, 15);
            text(pages_complete ? position : trf("已读 {percent}", {{"percent", position}}),
                 364, top + 72, 22, 284, 15);
            if (sync_state == tr("已同步")) text(tr("已同步到云端"), 364, top_for_middle(ui, 22, top + 126), 22, 284, 15);
        }
    } else {
        text(resume_hint, 36, top + 72, 22, 290, 15);
        text(show_book ? tr("已保存") : tr("尚未打开书籍"), 364, top + 24, 22, 284, 15);
        text(show_book ? sync_state : "", 364, top + 60, 22, 284, 15);
        if (!reading && show_book) text(position, 364, top + 106, 22, 284, 15);
    }
    view = View::Sleeping;
}


// Fork: pull-down quick panel (Picco). Phone-style sheet from the top edge: clock, date, device name, battery,
// and six tiles. Toggles that are on fill light gray (the user's level 5), off tiles are outlined.
bool ReaderApp::Impl::quick_panel_allowed() const {
    if (!picco() || usb_prepared || content_loading || image_viewing || dictionary_selecting) return false;
    if (view == View::Library) return !library_selecting;
    return view == View::Reading;
}

void ReaderApp::Impl::open_quick_panel() {
    if (quick_panel || display.busy() || !quick_panel_allowed()) return;
    quick_return_canvas = canvas;
    quick_return_hits = hits;
    quick_notice.clear();
    quick_panel = true;
    draw_quick_panel();
}

std::string ReaderApp::Impl::quick_date() const {
    const auto now = static_cast<std::int64_t>(std::time(nullptr));
    const auto local = clock_time::local_seconds(now, settings.timezone_offset_minutes);
    if (now < clock_time::floor || !local) return "";
    const auto value = static_cast<std::time_t>(*local);
    std::tm date{};
    if (!gmtime_r(&value, &date)) return "";
    static constexpr const char* days[] = {"星期日", "星期一", "星期二", "星期三", "星期四", "星期五", "星期六"};
    const std::string day = tr(days[date.tm_wday % 7]);
    const bool chinese = settings.language == i18n::Language::SimplifiedChinese ||
                         settings.language == i18n::Language::TraditionalChinese;
    char numbers[48];
    if (chinese) {
        std::snprintf(numbers, sizeof(numbers), "%d月%d日", date.tm_mon + 1, date.tm_mday);
        return std::string(numbers) + " " + day;
    }
    std::snprintf(numbers, sizeof(numbers), "%02d/%02d/%04d", date.tm_mday, date.tm_mon + 1, date.tm_year + 1900);
    return day + ", " + numbers;
}

void ReaderApp::Impl::quick_tile(int id, int x, int y, int w, int h, const std::string& label,
                                 const std::string& state, bool on) {
    rounded_rect(x, y, w, h, 22, 2, on ? kPiccoMark : 15, true);
    rounded_rect(x, y, w, h, 22, 2, kPiccoEdge, false);
    const std::uint8_t paper = on ? kPiccoMark : 15;
    const int cx = x + w / 2, cy = y + 44;
    switch (id) {
    case QuickWifi: ui_icon(ui_icons::kWifi, cx, cy, 1, ui_icons::kSize, paper); break;
    case QuickHome: ui_icon(ui_icons::kHome, cx, cy, 1, ui_icons::kSize, paper); break;
    case QuickSleep: ui_icon(ui_icons::kSleep, cx, cy, 1, ui_icons::kSize, paper); break;
    case QuickRefresh: ui_icon(ui_icons::kRefresh, cx, cy, 1, ui_icons::kSize, paper); break;
    case QuickMore:
        ui_icon(view == View::Library ? ui_icons::kGear : ui_icons::kBooks, cx, cy, 1, ui_icons::kSize, paper);
        break;
    case QuickPower: {
        // Power symbol: an open ring with a bar through the gap.
        constexpr int r = 15, weight = 3;
        for (int dy = -r; dy <= r; ++dy)
            for (int dx = -r; dx <= r; ++dx) {
                const int d = dx * dx + dy * dy;
                if (d > r * r || d <= (r - weight) * (r - weight)) continue;
                if (dy < 0 && std::abs(dx) < 8) continue;
                canvas.pixel(cx + dx, cy + 2 + dy, 1);
            }
        canvas.fill_rect(cx - 1, cy - 18, 3, 18, 1);
        break;
    }
    default: break;
    }
    center(label, x + 8, top_for_middle(ui, 22, y + 90, true), w - 16, 22, 1, true);
    if (!state.empty()) center(state, x + 8, top_for_middle(ui, 18, y + 118), w - 16, 18, on ? 1 : 3);
    hits.push_back({x, y, w, h, id});
}

void ReaderApp::Impl::draw_quick_panel() {
    if (!quick_return_canvas) return;
    canvas = *quick_return_canvas;
    hits.clear();
    fade_canvas();
    constexpr int height = kQuickPanelHeight;
    // Sheet: white, square at the top edge, rounded bottom corners with a sharp black edge.
    canvas.fill_rect(0, 0, 684, height - 40, 15);
    rounded_rect(-2, -40, 688, height + 40, 30, 2, 15, true);
    rounded_rect(-2, -40, 688, height + 40, 30, 2, kPiccoEdge, false);
    // Clock, date and device name on the left; battery on the right.
    const auto now = static_cast<std::int64_t>(std::time(nullptr));
    text(reading_footer::clock(now, settings.timezone_offset_minutes), 40, 34, 64, 360, 1, true);
    const auto date = quick_date();
    if (!date.empty()) text(date, 40, 120, 22, 420, 3);
    const std::string device = "ocean read pico";
    text(device, 644 - text_width(device, 22), 120, 22, 240, 3);
    if (battery_percent || battery_charging) draw_battery_icon(616, 70);
    dotted_rule(40, 644, 168, kPiccoRule);
    // Tiles: three columns, two rows.
    constexpr int w = 196, h = 140, pitch = 212, left = 30, row1 = 196, row2 = 352;
    const bool wifi = settings.wifi_enabled;
    const bool home = screen_home_visible();
    quick_tile(QuickWifi, left, row1, w, h, "Wi-Fi", wifi ? tr("开") : tr("关"), wifi);
    quick_tile(QuickHome, left + pitch, row1, w, h, tr("主页按钮"), home ? tr("开") : tr("关"), home);
    quick_tile(QuickSleep, left + 2 * pitch, row1, w, h, tr("睡眠"), "", false);
    quick_tile(QuickRefresh, left, row2, w, h, tr("刷新"), "", false);
    quick_tile(QuickPower, left + pitch, row2, w, h, tr("电源"), "", false);
    quick_tile(QuickMore, left + 2 * pitch, row2, w, h, view == View::Library ? tr("设置") : tr("书库"), "", false);
    if (!quick_notice.empty()) center(quick_notice, 40, 504, 604, 20, 1);
    // Handle: a short rounded bar at the bottom edge, as on a phone.
    rounded_rect(302, height - 26, 80, 8, 4, 2, kPiccoSelect, true);
    // Everything below the sheet closes it.
    hits.push_back({0, height, 684, 1216 - height, QuickClose});
    quick_panel_drawing = true;
    display.present({{kQuickPanelFrame, 0, 0, ++ui_sequence}, {}, FramePurpose::Overlay, RefreshIntent::Content});
    quick_panel_drawing = false;
}

bool ReaderApp::Impl::quick_toggle_wifi() {
    if (!begin_settings_edit(true)) return false;
    auto values = edit_snapshot.global_settings;
    values.wifi_enabled = !values.wifi_enabled;
    std::string detail;
    if (store.apply_settings(edit_snapshot, values, false, detail) != StoreStatus::Ok) {
        quick_notice = tr("Wi-Fi 开关未保存，仍按原设置生效。请检查 TF 卡。");
        return true;
    }
    settings.wifi_enabled = values.wifi_enabled;
    if (!values.wifi_enabled) {
        cancel_sync(); network::release(manual_hold); network::release(wifi_hold);
        if (wifi_status.phase != WifiPhase::Offline) wifi_status.phase = WifiPhase::Closing;
    }
    wifi_notice.clear();
    quick_notice.clear();
    return true;
}

bool ReaderApp::Impl::quick_toggle_home() {
    if (!begin_settings_edit(true)) return false;
    auto values = edit_snapshot.config.settings;
    if (!hardware_home_key(values)) {
        quick_notice = tr("请先把一个按键设为“回到书库”。");
        return true;
    }
    values.screen_home = !values.screen_home;
    std::string detail;
    if (store.apply_settings(edit_snapshot, values, false, detail) == StoreStatus::Ok) {
        settings.screen_home = values.screen_home;
        quick_notice.clear();
    } else quick_notice = tr("按键设置未保存，请检查 TF 卡。");
    return true;
}

void ReaderApp::Impl::quick_panel_input(const AppInput& input) {
    if (display.busy()) return;
    int id = QuickClose;
    if (input.touch) {
        // Panel hits only: the tiles and the area below the sheet. Gaps inside the sheet do nothing.
        const auto hit = std::find_if(hits.begin(), hits.end(), [&](const Hit& h) { return h.contains(input.x, input.y); });
        if (hit == hits.end()) return;
        id = hit->id;
    }
    switch (id) {
    case QuickWifi:
        if (quick_toggle_wifi()) draw_quick_panel();
        else drop_quick_panel();
        return;
    case QuickHome:
        if (quick_toggle_home()) draw_quick_panel();
        else drop_quick_panel();
        return;
    case QuickSleep:
        close_quick_panel(false);
        sleep_request = true;
        return;
    case QuickRefresh:
        close_quick_panel(false);
        if (view == View::Library) draw_library();
        force_refresh();
        return;
    case QuickPower:
        close_quick_panel(false);
        control(PowerMenu);
        if (view != View::PowerMenu && !power_menu_wait) overlay();
        return;
    case QuickMore:
        close_quick_panel(false);
        if (view == View::Library) control(Settings);
        else go_home();
        return;
    default:
        close_quick_panel(true);
        return;
    }
}

}
