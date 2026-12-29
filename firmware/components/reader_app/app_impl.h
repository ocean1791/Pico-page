#pragma once

#include "content_cache.h"
#include "pico_page/i18n.h"
#include "content_job.h"
#include "library_listing.h"
#include "chapter_jump.h"
#include "clock_panel.h"
#include "help_content.h"
#include "font_error_message.h"
#include "reading_footer.h"
#include "third_party/phosphor/ui_icons.h"
#include "third_party/phosphor/dictionary_icons.h"
#include "pico_page/clock_time.h"
#include "pico_page/stage_timer.h"
#include "pico_page/host_work_probe.h"
#include "pico_page/app.h"
#include "pico_page/document.h"
#include "pico_page/provision.h"
#include "pico_page/store.h"
#include "pico_page/update.h"
#include <limits>
#include <algorithm>
#include <array>
#include <chrono>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <functional>
#include <map>
#include <set>
#include <sys/stat.h>
#include <utility>
#ifdef ESP_PLATFORM
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#endif

namespace pico_page {
#ifndef ESP_PLATFORM
const char* host_firmware_version();
#endif
namespace app_detail {
using graphics::decode_utf8;
inline constexpr int footer_top = 1128, toolbar_top = 1080;
inline constexpr int fullscreen_margin_y_px = 24;
inline constexpr int fullscreen_notice_top = 1216 - fullscreen_margin_y_px + 2;
// Fork: with page numbers on, full-screen text ends this much higher.
inline constexpr int fullscreen_number_px = 20;
// Fork: as far from the bottom edge as the text is from the top edge; the text block keeps its height.
inline constexpr int fullscreen_number_middle = 1186;
// Fork: reading font shipped in the firmware and copied to the card when it is first chosen.
inline constexpr std::size_t kSleepWaitFooterBytes = 342U * (1216U - footer_top);
inline constexpr char kProjectHome[] = "picopage.wulu.zone";
/** Fork: product name shown on screens; internal identifiers (USB, OTA, card folders) keep Pico Page names. */
inline constexpr char kProductName[] = "ocean1791";
inline constexpr char kForkHome[] = "github.com/ocean1791/Pico-page";
inline constexpr int viewer_left = 24, viewer_top = 104, viewer_width = 636, viewer_height = 1088;
inline constexpr int viewer_toolbar_height = 96, viewer_action_left = 456;
inline constexpr int viewer_contrast_levels = 3;
inline constexpr auto inline_image_delay = std::chrono::milliseconds(30);
inline constexpr auto dictionary_loading_panel_delay = std::chrono::milliseconds(500);
inline constexpr std::size_t kMaxScannedFonts = 256;
inline constexpr std::size_t kMaxFontChoices = kMaxScannedFonts + 1;
inline constexpr const char* kSleepFallbackNotice = "本次使用简洁屏保";
inline constexpr const char *content_revision = "epub-native-v1";
struct FontSizeRestore {
    graphics::Font* font;
    int pixels;
    FontSizeRestore(graphics::Font& value, bool restore)
        : font(restore ? &value : nullptr), pixels(value.pixel_size()) {}
    ~FontSizeRestore() { if (font && pixels > 0 && font->pixel_size() != pixels) font->set_pixel_size(pixels); }
};

struct Hit {
    int x, y, w, h, id;
    bool contains(int px, int py) const {
        return px >= x && py >= y && px < x + w && py < y + h;
    }
};
enum Control {
    Back = 1,
    Library,
    Tools,
    Contents,
    Typography,
    Refresh,
    FullRefresh,
    Settings,
    Import,
    Sync,
    Prev,
    Next,
    FontSize,
    LineHeight,
    Margin,
    Apply,
    Scope,
    FontChoice,
    FontWeight,
    Gap,
    Indent,
    Defaults,
    FullscreenToggle,
    AlignmentToggle,
    OriginalWeightLess,
    OriginalWeightMore,
    EpubLayoutUnified,
    EpubLayoutOriginal,
    TxtKeepLineBreaks,
    TxtReflowParagraphs,
    FontSizeLess,
    FontSizeMore,
    FontWeightLess,
    FontWeightMore,
    LineHeightLess,
    LineHeightMore,
    MarginLess,
    MarginMore,
    GapLess,
    GapMore,
    IndentLess,
    IndentMore,
    RefreshClear,
    RefreshBalanced,
    RefreshFast,
    SaveRetry,
    LibraryRetry,
    Dismiss,
    LinkReturn,
    SyncCheck,
    SyncJump,
    SyncUpload,
    SyncConfirm,
    UsbStart,
    UsbExit,
    UsbExitConfirm,
    UsbCancel,
    LibrarySort, LibraryFolders,
    LibraryList,
    LibraryGrid,
    RefreshAccept,
    RefreshInterval,
    PageEffects, EffectOff, EffectRipple, EffectDiagonal, EffectTouchPosition,
    IntervalLess,
    IntervalMore,
    IntervalLessTen,
    IntervalMoreTen,
    IntervalSave,
    PowerSettings,
    StorageSettings,
    InputSettings,
    LanguageTimezoneSettings, LanguageSettings, TimezoneSettings,
    LanguageSimplified, LanguageTraditional, LanguageEnglish, LanguageVietnamese,
    SleepCover,
    SleepReading,
    SleepSimple,
    SleepLess,
    SleepMore,
    PowerSave,
    ClearCache,
    DetailOpen,
    DetailReset,
    DetailDelete,
    ManageConfirm,
    SyncSettings,
    LibraryView,
    WifiUpload,
    WifiUploadStation,
    PortalStop,
    WifiSettings,
    WifiToggle,
    Help, About, OnboardingReplay, OnboardingStart, OnboardingNext, OnboardingFinish,
    HelpPrevious, HelpTools, HelpNext, HelpPosition, HelpDevice,
    HelpKey1, HelpKey2, HelpKey3, ResumeDetails,
    SyncCancel,
    Retry,
    PowerMenu,
    PowerShutdown,
    PowerRestart,
    PowerCancel,
    PowerForce,
    BookmarkToggle,
    ContentsToc,
    ContentsBookmarks,
    PageNotesToggle,
    EntryBase = 128,
    TocBase = 1000,
    TocToggleBase = 10000,
    LinkBase = 20000,
    DetailBase = 30000,
    BookmarkBase = 40000,
    WifiConnect = 50000, WifiDisconnect, WifiManage, WifiForget, WifiForgetConfirm,
    WifiModeOpen, WifiModeAuto, WifiAdd, WifiRescan, WifiManualName, WifiUpdatePassword,
    WifiJoinCancel, WifiJoinRetry, WifiJoinEdit, WifiJoinList, WifiJoinDone,
    SyncEnable, SyncOnceAuto, SyncAccount, SyncStay, ContinueOffline,
    AccountEndpoint, AccountUser, AccountPassword, AccountVerify, AccountCancel, AccountRemove, AccountRemoveConfirm,
    EntryClear, EntryMask, EntryDefault,
    WifiClock, WifiClockCancel, SyncClockEnable, SyncSubProgress, SyncSubClock,
    WifiSavedBase = 50100, WifiModeBase = 50200, WifiNearbyBase = 50300,
    SleepCustom = 51000, SleepRotation, SleepChoose, SleepRefresh, SleepOverlay, SleepPreview, LockScreenBase = 52000,
    UpdateOpen = 53000, UpdateCheck, UpdateNotes, UpdateStart, UpdateConfirm, UpdateCancel,
    UpdateRetry, UpdateLater, UpdateRestart, UpdateDismiss,
    FontEntryBase = 54000, FontAccept = 54300, FontCancel,
    DictionaryOpen = 55000, DictionaryScan, DictionaryClose, DictionaryExpand, DictionaryRetry,
    DictionarySources, DictionaryNextEntry, DictionaryStart = 55008, DictionaryEnd, DictionaryManage,
    DictionaryPreviousSource, DictionaryNextSource,
    DictionaryStartPrevious, DictionaryStartNext, DictionaryEndPrevious, DictionaryEndNext,
    DictionaryToggleBase = 56000, DictionaryUpBase = 56100, DictionaryDownBase = 56200, DictionarySourceBase = 56400,
    StatisticsOpen = 57000, StatisticsOpenBook, StatisticsCalendar, StatisticsBooks, StatisticsSettings,
    StatisticsUnknown, StatisticsToggle, StatisticsMinDown, StatisticsMinUp,
    StatisticsMaxDown, StatisticsMaxUp, StatisticsApply, StatisticsClear, StatisticsConfirm, StatisticsRetry,
    StatisticsMonthBase = 57100, StatisticsDayBase = 57200, StatisticsBookBase = 57300,
    ContentsJumpOpen = 58000, ContentsJumpBack, ContentsJumpChapter, ContentsJumpPercent,
    ContentsJumpMinus, ContentsJumpPlus, ContentsJumpLocate, ContentsJumpGo, ContentsJumpClear, ContentsJumpBackspace,
    ContentsJumpDigit0, ContentsJumpDigit1, ContentsJumpDigit2, ContentsJumpDigit3, ContentsJumpDigit4,
    ContentsJumpDigit5, ContentsJumpDigit6, ContentsJumpDigit7, ContentsJumpDigit8, ContentsJumpDigit9,
    TimezoneChoiceBase = 58100,
    KeyK1 = 59000, KeyK2, KeyK3, HomeBooks, HomeStyle, ScreenHome, UiSize, ContentsTab, BookmarksTab, LibrarySearch, TypoPrev, TypoNext,
    CacheClearConfirm, CacheClearCancel, LibraryFilterNext, LibrarySelect, LibraryDeleteSelected,
    LibraryDeleteConfirm, LibraryDeleteCancel, ContentsHighlights, HighlightSave,
    HighlightDeleteBase = 59500,
    QuickWifi = 60000, QuickHome, QuickSleep, QuickRefresh, QuickPower, QuickMore, QuickClose,
    // Fork (0.17): typography presets and chapter-title font. Kept in their own range: ids below EntryBase are full.
    TypoPresetCompact = 60100, TypoPresetBalanced, TypoPresetAiry, HeadingFontChoice, BookOpeningToggle, PageNumberToggle,
    MarginTopLess, MarginTopMore, MarginBottomLess, MarginBottomMore
};
static_assert(ContentsBookmarks < EntryBase);
// Every unnumbered control must stay below EntryBase, or a tap on it opens a library entry instead.
static_assert(PageNotesToggle < EntryBase);
static_assert(QuickClose < TypoPresetCompact);
struct PageEffectChoice {
    PageEffect effect;
    const char* title;
    const char* description;
};
inline constexpr PageEffectChoice page_effect_choices[] = {
    {PageEffect::Off, "关闭", "沿用当前刷新模式"},
    {PageEffect::Ripple, "水波纹", "条带依次展开，翻页可能更慢"},
    {PageEffect::Diagonal, "斜掠", "从页角斜向展开，翻页可能更慢"},
    {PageEffect::TouchPosition, "随点按位置", "上下斜掠，中部和按键水平展开"},
};
static_assert(std::size(page_effect_choices) == EffectTouchPosition - EffectOff + 1);
inline std::string basename(const std::string &path) {
    const auto i = path.find_last_of('/');
    return path.substr(i == std::string::npos ? 0 : i + 1);
}
inline bool txt_name(std::string name) {
    for (auto &c : name)
        if (c >= 'A' && c <= 'Z') c += 32;
    return name.size() > 4 && name.substr(name.size() - 4) == ".txt";
}
inline const char* revision_for(const std::string& path, const DocumentMetadata& metadata) {
    return txt_name(path) ? txt_content_revision(metadata.txt_encoding) : content_revision;
}
inline std::string snippet(std::u32string_view text, std::size_t limit) {
    std::string result;
    std::size_t count = 0;
    bool space = false;
    for (char32_t c : text) {
        if (count == limit) break;
        if (c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff)) continue;
        if (c < 0x20 || c == 0x7f || c == U' ' || c == 0x3000 || c == 0x2028 || c == 0x2029 || c == 0xa0) {
            space = !result.empty();
            continue;
        }
        if (space) { result += ' '; ++count; space = false; if (count == limit) break; }
        if (c < 0x80) result += static_cast<char>(c);
        else if (c < 0x800) { result += static_cast<char>(0xc0 | (c >> 6)); result += static_cast<char>(0x80 | (c & 0x3f)); }
        else if (c < 0x10000) {
            result += static_cast<char>(0xe0 | (c >> 12)); result += static_cast<char>(0x80 | ((c >> 6) & 0x3f));
            result += static_cast<char>(0x80 | (c & 0x3f));
        } else {
            result += static_cast<char>(0xf0 | (c >> 18)); result += static_cast<char>(0x80 | ((c >> 12) & 0x3f));
            result += static_cast<char>(0x80 | ((c >> 6) & 0x3f)); result += static_cast<char>(0x80 | (c & 0x3f));
        }
        ++count;
    }
    return result;
}
}
using namespace app_detail;

struct ReaderApp::Impl final : DisplayBackend {
    std::string root, writer, book_path, folder, message, last_book;
    FileStore store;
    bool controlled_storage = false;
    struct VerifiedFile { off_t size; time_t modified; ino_t inode; DocumentMetadata identity; };
    std::map<std::string, VerifiedFile> identities;
    bool open_document(const std::string& path, std::string& error) {
        struct stat before{}, after{};
        const auto full = root + "/" + path;
        const bool stat_ok = stat(full.c_str(), &before) == 0;
        const auto found = identities.find(path);
        const bool reuse = controlled_storage && stat_ok && found != identities.end() &&
            found->second.size == before.st_size && found->second.modified == before.st_mtime &&
            found->second.inode == before.st_ino;
        const bool opened = reuse ? document.open_verified(full, found->second.identity, error, {},
            path == book_path ? verified_reader_index() : EpubDocument::VerifiedIndex{}) :
            document.open(full, error, {}, path == book_path ? document.book_index() : EpubDocument::VerifiedIndex{});
        if (!opened) { identities.erase(path); return false; }
        if (controlled_storage && stat_ok && stat(full.c_str(), &after) == 0 &&
            before.st_size == after.st_size && before.st_mtime == after.st_mtime && before.st_ino == after.st_ino) {
            if (identities.size() >= 8 && found == identities.end()) identities.erase(identities.begin());
            identities[path] = {after.st_size, after.st_mtime, after.st_ino, document.metadata()};
        }
        return true;
    }
    graphics::Canvas canvas;
    graphics::Font ui, body;
    /** Fork: serif interface face (Literata subset) with the CJK fallback for missing glyphs. */
    graphics::Font ui_cjk;
    bool ui_serif = false;
    bool open_ui_font();
    graphics::Font& glyph_face(graphics::Font& font, char32_t scalar) {
        return ui_serif && &font == &ui && ui.missing(scalar) ? ui_cjk : font;
    }
    graphics::Font library_font{128U * 1024, 1024};
    std::string library_font_path;
    bool library_uses_body = false, library_font_reload = true;
    Display display{*this};
    Session session{display};
    ReadingStatistics statistics_collector;
    StatisticsOptions statistics_options;
    std::shared_ptr<const StatisticsReport> statistics_report;
    StoreStatus statistics_status = StoreStatus::Ok;
    std::uint64_t statistics_resolved_id = 0;
    bool statistics_loading = false, statistics_save_failed = false;
    bool statistics_redraw = false, statistics_running = false, statistics_flush_requested = false;
    bool statistics_resume_open = false, statistics_confirmed = false;
    bool statistics_serial_transfer = false, statistics_lost_on_handoff = false, statistics_sleep_flushed = false;
    std::uint64_t statistics_writer = 0, statistics_mount = 1, statistics_generation = 0;
    std::uint64_t statistics_book = 0, statistics_session = 0, statistics_layout = 0, statistics_revision = 0;
    std::uint64_t statistics_next_sample_ms = 0, statistics_retry_ms = 0, statistics_commit_after_ms = 0;
    std::map<std::uint64_t, StatisticsBookSource> statistics_sources;
    std::shared_ptr<StatisticsWork> statistics_pending;
    std::optional<std::pair<View, int>> statistics_waiting_control;
    StatisticsQuery statistics_last_query;
    std::optional<StatisticsBookSource> statistics_lookup;
#ifndef ESP_PLATFORM
    std::function<StatisticsClock()> statistics_test_clock;
#endif
    std::uint64_t statistics_milliseconds() const;
    // Fork: progress is saved after a long reading pause, a chapter change or this many page turns.
    static constexpr unsigned kSaveEveryPages = 10;
    unsigned pages_since_save = 0;
    bool save_urgent() const {
        if (view != View::Reading) return true;
        const auto& visible = session.visible_record();
        const auto& saved = session.saved_record();
        // The book just opened is recorded soon, or a sudden restart would bring back the one before it.
        return !visible || !saved || (last_recorded != book_path && !recent_save_failed) || pages_since_save >= kSaveEveryPages || visible->anchor.resource != saved->anchor.resource;
    }
    // Fork: statistics commits wait for a real pause in reading (or a backlog), not one second after a save.
    static constexpr std::int64_t kStatisticsCommitIdleMs = 15000;
    static constexpr std::size_t kStatisticsCommitBacklog = 10;
    std::int64_t runtime_idle_ms = std::numeric_limits<std::int64_t>::max();
    bool statistics_commit_paused_ok() const {
        return runtime_idle_ms >= kStatisticsCommitIdleMs || statistics_collector.pending_count() >= kStatisticsCommitBacklog;
    }
    void defer_statistics_commit() { statistics_commit_after_ms = statistics_milliseconds() + background_idle_ms; }
    StatisticsClock statistics_now() const;
    void adopt_timezone_offset(int offset_minutes);
    void adopt_statistics_options(StatisticsOptions options);
    void open_statistics_book();
    bool statistics_body_visible() const;
    void pause_statistics();
    void resume_statistics();
    void confirm_statistics_body(const Frame& frame);
    void run_statistics(bool allow_start, bool idle);
    bool statistics_worker_idle();
    bool flush_statistics_for_handoff();
    void start_statistics_work(std::shared_ptr<StatisticsWork> work);
    void retire_statistics_mount();
    void complete_statistics_work(StatisticsWork& work);
    std::shared_ptr<StatisticsWork> statistics_batch();
    void request_statistics(StatisticsQuery query, std::optional<StatisticsBookSource> lookup = {});
    void cancel_statistics_query();
    std::optional<StatisticsWork::Kind> statistics_mutation() const;
    bool statistics_mutating() const { return statistics_mutation().has_value(); }
    void save_statistics_options(StatisticsOptions options);
    void clear_statistics(std::uint64_t book_id);
    void redraw_statistics_when_ready();

    InputRouter router;
    EpubDocument document;
    EpubDocument::VerifiedIndex verified_reader_index() const {
        const auto found = identities.find(book_path);
        if (!controlled_storage || found == identities.end() ||
            found->second.identity.book_id != document.metadata().book_id) return {};
        return document.verified_epub_index();
    }
    Chapter chapter;
    graphics::AuthorFonts author_fonts, counting_fonts;
    bool author_fonts_stable = true, author_fonts_released = false;
    void release_author_fonts() {
        author_fonts_released |= !author_fonts.faces.empty();
        author_fonts.clear();
        typography_preview.reset();
    }
    graphics::Page page;
    std::optional<graphics::Canvas> body_canvas;
    bool body_bookmarked = false;
    std::unique_ptr<graphics::Canvas> viewer_original;
    bool image_viewing = false;
    int image_contrast_level = 0;
    graphics::LayoutSpec body_spec;
    std::vector<Hit> body_links;
    void clear_body_cache() {
        body_canvas.reset(); body_links.clear(); viewer_original.reset();
        image_viewing = false; image_contrast_level = 0;
    }
    static bool same_layout(const graphics::LayoutSpec& a, const graphics::LayoutSpec& b) {
        return a.left == b.left && a.top == b.top && a.width == b.width && a.height == b.height &&
               a.font_px == b.font_px && a.line_height == b.line_height &&
               a.indent_chars == b.indent_chars && a.paragraph_gap == b.paragraph_gap && a.justify == b.justify &&
               a.original_weight_adjustment == b.original_weight_adjustment &&
               a.original_epub == b.original_epub && a.txt_reflow == b.txt_reflow &&
               a.bleed_to_screen_top == b.bleed_to_screen_top && a.page_notes == b.page_notes &&
               a.book_opening == b.book_opening && a.heading_font == b.heading_font;
    }
    static bool body_cache_room() {
#ifdef ESP_PLATFORM
        return heap_caps_get_free_size(MALLOC_CAP_SPIRAM) > 1536U * 1024 &&
               heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) > 416U * 1024;
#else
        return true;
#endif
    }
    std::optional<graphics::Page> next_page;
    std::unique_ptr<graphics::Canvas> next_bitmap;
    std::uint64_t bitmap_hits = 0;
    graphics::LayoutSpec next_spec;
    std::size_t warm_cursor = 0;
    bool prefetch_done = false;
    // Fork (C4): background decode of the next page's images into the page image cache.
    std::unique_ptr<ContentJob> image_warm_job;
    std::set<std::string> images_warmed;
    void start_image_warm(const graphics::Page& planned, const graphics::LayoutSpec& spec);
    void clear_prefetch() {
        if (image_warm_job) image_warm_job->cancel();
        next_bitmap.reset();
        next_page.reset();
        warm_cursor = 0;
        prefetch_done = false;
    }
    bool prefetch_due(bool allow_unsaved = false) const {
        return !sleep_cover_deadline && !power_menu_wait && (allow_unsaved || !session.needs_save()) && view == View::Reading && !image_viewing && has_book() && card_available && !usb_prepared &&
               !display.busy() && !deferred && !save_job && !bookmark_job && !foreground_job && !pending_content && !body_images_pending && !prefetch_done;
    }
    void prepare_next(const std::function<bool()>& stop);
    ReaderSettings settings, draft;
    struct TypographyPreview {
        Chapter chapter;
        graphics::AuthorFonts fonts;
        bool fonts_stable = true;
        ContentCacheEntry cache;
    };
    std::optional<TypographyPreview> typography_preview;
    std::size_t typography_preview_offset = 0;
    bool typography_preview_failed = false;
    enum class OnboardingStep { Language, Welcome, Practice, Tools };
    enum class OnboardingTask { Next, Previous, OpenTools, CloseTools, Done };
    OnboardingStep onboarding_step = OnboardingStep::Language;
    OnboardingTask onboarding_task = OnboardingTask::Next;
    int onboarding_page = 0, onboarding_tool = 0;
    bool onboarding_from_help = false, onboarding_tools_open = false;
    bool sleep_onboarding = false, error_onboarding_help = false;
    void draw_onboarding();
    void draw_practice(const std::string& finish);
    void start_onboarding(bool from_help);
    void start_practice();
    void finish_onboarding();
    void onboarding_input(const AppInput& input);
    void draw_turn_regions(int x, int y, int width, int height, int selected, std::uint8_t divider = 1);
    std::size_t help_page = 0;
    int help_zone = HelpTools, help_key = HelpKey2, help_position = 0, help_device = 0;
    SettingsSnapshot edit_snapshot;
    View view = View::Library;
    std::optional<graphics::Canvas> power_return_canvas;
    std::vector<Hit> power_return_hits;
    View power_return_view = View::Library;
    std::optional<View> power_menu_wait;
    std::string power_return_message;
    PowerAction power_selected = PowerAction::None;
    PowerRequest power_request;
    bool power_save_failed = false;
    bool power_progress_saved = false, power_reading = false;
    void draw_power_menu() {
        view = View::PowerMenu;
        hits.clear(); canvas.clear(); header(tr("电源"), 0);
        if (!power_save_failed) {
            text(tr("关机或重启"), 36, 184, 32, 612, 1, true);
            wrapped(tr("菜单出现后松开电源键。选择后保存本地阅读位置，不等待云端同步。"), 36, 276, 612, 24);
            button(PowerShutdown, tr("关机"), 24, 480, 636, 96);
            button(PowerRestart, tr("重启"), 24, 612, 636, 96);
            button(PowerCancel, tr("取消"), 24, 1080, 636, 96);
        } else {
            const bool restart = power_selected == PowerAction::Restart;
            if (picco()) {
                hits.clear();
                picco_dialog(tr("本地保存未完成"), "", "", message + "\n" + tr("继续可能丢失最后一段阅读进度。"),
                             {PowerForce, restart ? tr("仍然重启") : tr("仍然关机")}, {PowerCancel, tr("返回")}, false);
                return;
            }
            text(tr("本地保存未完成"), 36, 184, 32, 612, 1, true);
            wrapped(message, 36, 276, 612, 24);
            wrapped(tr("继续可能丢失最后一段阅读进度。"), 36, 456, 612, 24);
            button(PowerCancel, tr("返回"), 24, 1080, 306, 96, true);
            danger_button(PowerForce, restart ? tr("仍然重启") : tr("仍然关机"), 354, 1080, 306, 96);
        }
    }
    // Fork: pull-down quick panel. It sits over the current screen, whose canvas and touch targets are kept.
    static constexpr const char* kQuickPanelFrame = "quick-panel";
    static constexpr int kQuickPanelHeight = 560;
    bool quick_panel = false, quick_panel_drawing = false, sleep_request = false;
    std::optional<graphics::Canvas> quick_return_canvas;
    std::vector<Hit> quick_return_hits;
    std::string quick_notice;
    bool quick_panel_allowed() const;
    void open_quick_panel();
    void draw_quick_panel();
    void quick_panel_input(const AppInput& input);
    void quick_tile(int id, int x, int y, int w, int h, const std::string& label, const std::string& state, bool on);
    std::string quick_date() const;
    bool quick_toggle_wifi();
    bool quick_toggle_home();
    /** Puts the screen behind the panel back; presents it (redrawn when it is the library) when asked. */
    void close_quick_panel(bool present) {
        if (!quick_panel) return;
        quick_panel = false;
        if (quick_return_canvas) canvas = std::move(*quick_return_canvas);
        quick_return_canvas.reset();
        hits = std::move(quick_return_hits);
        quick_return_hits.clear();
        if (!present) return;
        if (view == View::Library) draw_library();
        overlay();
    }
    /** Another frame replaced the panel: forget it without touching the screen now shown. */
    void drop_quick_panel() {
        quick_panel = false;
        quick_return_canvas.reset();
        quick_return_hits.clear();
    }
    void close_power_menu() {
        if (!power_return_canvas) return;
        canvas = std::move(*power_return_canvas); power_return_canvas.reset();
        hits = std::move(power_return_hits); view = power_return_view;
        message = power_return_message; power_selected = PowerAction::None;
        power_save_failed = false; power_request = {};
        if (view == View::Library) draw_library();
        overlay();
    }
    std::string power_saved_note() const {
        if (!power_reading) return "";
        return power_progress_saved ? tr("阅读位置已保存。") : tr("阅读位置没有完整保存。");
    }
    void draw_power_off(const std::string& detail, bool manual = false) {
        view = View::PowerOff;
        message = detail;
        hits.clear(); canvas.clear(); header(tr("电源"), 0);
        text(manual ? tr("请手动关机") : power_selected == PowerAction::Restart ? tr("正在重启") : tr("已关机"),
             36, 240, 40, 612, 1, true);
        wrapped(detail, 36, 360, 612, 28);
    }
    enum class Origin : std::uint8_t { Reading, Library, Settings };
    Origin error_origin = Origin::Library, sleep_origin = Origin::Library, loading_origin = Origin::Library;
    bool sleep_destination_captured = false;
    bool sleep_waiting_for_dictionary = false;
    bool usb_prepared = false, usb_active = false, usb_confirm = false;
    UsbTransferAction usb_action = UsbTransferAction::None;
    std::optional<View> usb_request_view;
    WifiStatus wifi_status;
    network::Hold manual_hold, sync_hold, wifi_hold, account_hold;
    std::optional<WifiTargets> manual_target, sleep_wifi_target;
    std::optional<WifiOperation> wifi_request;
    std::uint64_t wifi_sequence = 0, wifi_worker = 0;
    WifiOperation::Kind wifi_kind = WifiOperation::Kind::Connect;
    std::vector<provision::SavedWifi> wifi_saved;
    std::vector<provision::NearbyWifi> wifi_nearby;
    std::string pinned_wifi_ssid, wifi_notice, wifi_choice, pending_wifi_record;
    std::int64_t last_clock_sync_at = 0, pending_clock_sync_at = 0;
    std::chrono::steady_clock::time_point clock_sync_retry_at{};
    enum class ClockFeedback { Idle, Success, Cancelled, Failed };
    ClockFeedback clock_feedback = ClockFeedback::Idle;
    std::string clock_notice;
    bool clock_from_sync = false;
    enum class WifiPage { Home, Mode, Saved, Detail, Forget, Add, Joining, JoinFailed, Joined };
    WifiPage wifi_page = WifiPage::Home, wifi_entry_page = WifiPage::Home;
    enum class PresentedWifiAction { Other, Disconnect, ReplacedDisconnect };
    PresentedWifiAction presented_wifi_action = PresentedWifiAction::Other;
    bool wifi_from_sync = false, wifi_from_transfer = false, wifi_scanned = false, account_from_sync = false;
    std::size_t wifi_add_page = 0;
    provision::WifiCredentials join_draft;
    bool join_manual = false, join_open = false, join_secured = false;
    bool join_link = false;
    WifiPage join_origin = WifiPage::Add;
    LinkFailure join_failure = LinkFailure::None;
    std::string join_error;
    bool join_unsaved = false;
    struct TextEntry {
        enum class Field { None, WifiPassword, WifiName, Endpoint, Username, Password, LibrarySearch };
        Field field = Field::None;
        std::string value;
        bool masked = false, shift = false;
        enum class Layer { Letters, Digits, Symbols };
        Layer layer = Layer::Letters;
        bool field_dirty = false, keys_dirty = false;
        bool enter_key_drawn_enabled = true;
    } entry;
    struct AccountDraft {
        std::string endpoint, username, password;
        bool had_saved_config = false;
        bool changed = false;
        enum class Check { None, Accepted, Rejected } check = Check::None;
    } account;
    enum class AccountPage { Form, Verifying, Remove };
    AccountPage account_page = AccountPage::Form;
    std::optional<sync::Config> account_check;
    std::string account_notice;
    PortalAction portal_action = PortalAction::None;
    PortalStatus portal;
    bool portal_closing = false;
    bool portal_live = false, portal_requested = false, portal_open_wifi = false;
    std::uint64_t portal_generation = 0;
    View portal_request_view = View::Import;
    bool portal_station = false;
    bool portal_ready_received = false;
    std::optional<Frame> pending;
    std::optional<NetworkOperation> network_request;
    std::shared_ptr<std::atomic_bool> network_cancel;
    std::optional<Anchor> remote_anchor;
    std::optional<sync::PartPosition> remote_place;
    struct UploadSnapshot {
        ReadingRecord record;
        std::string xpointer;
    };
    std::optional<UploadSnapshot> outgoing_upload, unconfirmed_upload;
    std::optional<ReadingRecord> acknowledged_record;
    sync::Config acknowledged_config, uncertain_config;
    enum class SyncState { Unchecked, NoRecord, Same, Different, Unmapped, Uploaded, Uncertain,
                           Unauthorized, Failed, LinkFailed, ConfigChanged, Uploading, Confirming, Comparing, MissingUpload };
    SyncState sync_state = SyncState::Unchecked;
    enum class SyncSubtab { Progress, Clock };
    SyncSubtab sync_subtab = SyncSubtab::Progress;
    double remote_fraction = -1;
    std::string remote_device;
    bool sync_link_pinned = false;
    std::string sync_link_name;
    sync::Config sync_config, badge_config;
    bool badge_configured = false, tools_save_pending = false;
    void refresh_badge_config() {
        std::string detail;
        badge_configured = sync::load_config(root, badge_config, detail);
    }
    std::uint64_t network_sequence = 0, active_network = 0;
    std::uint64_t network_worker_id = 0;
    int network_after_cancel = 0;
    bool network_closing_upload = false;
    View network_return_view = View::Sync;
    bool sync_checked = false;
    std::string sync_status;
    LibraryListing library_listing;
    /** Fork: library name filter (accent-insensitive), applied to the current folder listing. */
    std::string library_search;
    LibraryFilter library_filter = LibraryFilter::All;
    bool library_selecting = false, library_delete_confirm = false;
    std::set<std::string> library_selected;
    const char* library_filter_label() const {
        switch (library_filter) {
        case LibraryFilter::Reading: return tr("在读");
        case LibraryFilter::Unread: return tr("未读");
        case LibraryFilter::Finished: return tr("已读完");
        default: return tr("全部");
        }
    }
    void library_fork_control(int id);
    void selection_mark(int cx, int cy, bool on) {
        constexpr int radius = 18;
        for (int dy = -radius; dy <= radius; ++dy)
            for (int dx = -radius; dx <= radius; ++dx)
                if (dx * dx + dy * dy <= radius * radius) canvas.pixel(cx + dx, cy + dy, on ? kPiccoSelect : 15);
        ring(cx, cy, radius, 2, 1);
        if (!on) return;
        canvas.line(cx - 8, cy, cx - 2, cy + 7, 1, 3);
        canvas.line(cx - 2, cy + 7, cx + 9, cy - 7, 1, 3);
    }
    void delete_selected_books();
    static std::string fold_search(const std::string& value) {
        static constexpr std::u32string_view from =
            U"àáảãạăằắẳẵặâầấẩẫậèéẻẽẹêềếểễệìíỉĩịòóỏõọôồốổỗộơờớởỡợùúủũụưừứửữựỳýỷỹỵđ"
            U"ÀÁẢÃẠĂẰẮẲẴẶÂẦẤẨẪẬÈÉẺẼẸÊỀẾỂỄỆÌÍỈĨỊÒÓỎÕỌÔỒỐỔỖỘƠỜỚỞỠỢÙÚỦŨỤƯỪỨỬỮỰỲÝỶỸỴĐ";
        static constexpr std::string_view to =
            "aaaaaaaaaaaaaaaaaeeeeeeeeeeeiiiiiooooooooooooooooouuuuuuuuuuuyyyyyd"
            "aaaaaaaaaaaaaaaaaeeeeeeeeeeeiiiiiooooooooooooooooouuuuuuuuuuuyyyyyd";
        static_assert(from.size() == to.size());
        std::string folded;
        for (auto scalar : decode_utf8(value)) {
            if (scalar >= 0x300 && scalar <= 0x36f) continue;
            const auto at = from.find(scalar);
            if (at != std::u32string_view::npos) folded += to[at];
            else if (scalar < 0x80) folded += static_cast<char>(std::tolower(static_cast<unsigned char>(scalar)));
            else if (scalar < 0x800) { folded += static_cast<char>(0xC0 | (scalar >> 6)); folded += static_cast<char>(0x80 | (scalar & 0x3F)); }
            else if (scalar < 0x10000) { folded += static_cast<char>(0xE0 | (scalar >> 12)); folded += static_cast<char>(0x80 | ((scalar >> 6) & 0x3F)); folded += static_cast<char>(0x80 | (scalar & 0x3F)); }
            else { folded += static_cast<char>(0xF0 | (scalar >> 18)); folded += static_cast<char>(0x80 | ((scalar >> 12) & 0x3F)); folded += static_cast<char>(0x80 | ((scalar >> 6) & 0x3F)); folded += static_cast<char>(0x80 | (scalar & 0x3F)); }
        }
        return folded;
    }
    enum class LibraryListingRefresh { Scan, Reorder, ReorderVisible };
    bool library_listing_dirty = false;
    LibraryListingRefresh library_listing_refresh = LibraryListingRefresh::Scan;
    bool library_reorder_retried = false;
    struct CoverThumbnail {
        std::string path;
        off_t size;
        time_t modified;
        std::vector<std::uint8_t> pixels;
    };
    // Fork: enough slots for the home carousel plus a grid page, so returning from a book redraws covers at once.
    static constexpr std::size_t kCoverSlots = 16;
    void release_covers_if_tight() {
#ifdef ESP_PLATFORM
        constexpr std::size_t keep_covers_min_free_bytes = 2U * 1024 * 1024;
        if (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < keep_covers_min_free_bytes) covers.clear();
#endif
    }
    std::vector<CoverThumbnail> covers;
    std::unique_ptr<ContentJob> cover_job;
    std::optional<ContentJob::Request> pending_covers;
    std::set<std::string> covers_warmed;  // Fork: books whose disk thumbnail was prepared in the background.
    bool schedule_cover_warmup();
    std::vector<ContentJob::CoverSource> visible_requests;
    std::optional<std::string> library_resume_position;
    bool library_browse = false;  // Dashboard home: the grid library was opened from the "Books" tile.
    bool home_dashboard_active() const {
        return settings.library_home == "dashboard" && folder.empty() && !library_browse && card_available &&
               !library_scan_failed();
    }
    /** Fork: leaving the grid library for the home screen ends its selection, search and filter. */
    void leave_library_browse() {
        library_browse = false;
        library_selecting = library_delete_confirm = false;
        library_selected.clear();
        if (library_search.empty() && library_filter == LibraryFilter::All) return;
        library_search.clear();
        library_filter = LibraryFilter::All;
        library_page = 0;
        scan_library();
    }
    void draw_home(bool decode);
    /** Fork: home carousel focus; 0 is the current book, k >= 1 the k-th other recently opened book. */
    std::size_t home_focus = 0;
    std::vector<std::size_t> home_recents() const {
        std::vector<std::size_t> found;
        const std::string current = has_book() ? book_path : last_book;
        for (std::size_t i = 0; i < library_listing.entries.size() && found.size() < 12; ++i) {
            const auto& entry = library_listing.entries[i];
            if (!entry.directory && entry.path != current && entry.opened_at > 0) found.push_back(i);
        }
        // Without reading history (or sorted by name), fall back to the next books in the library.
        for (std::size_t i = 0; i < library_listing.entries.size() && found.size() < 6; ++i) {
            const auto& entry = library_listing.entries[i];
            if (!entry.directory && entry.path != current && entry.opened_at <= 0) found.push_back(i);
        }
        return found;
    }
    void fork_control(int id);
    ContentJob::CoverSource& request_library_item(const std::string& path);
    void clear_library_labels() {
        library_resume_position.reset();
        const auto clear_label = [](Entry& entry) {
            entry.described = false;
            entry.status.clear();
        };
        for (auto& entry : library_listing.entries) clear_label(entry);
        if (library_listing.omitted_entry) clear_label(*library_listing.omitted_entry);
    }
    void invalidate_library_metadata() {
        cancel_covers();
        covers.clear();
        covers_warmed.clear();
        library_resume_position.reset();
    }
    std::uint64_t cover_generation = 0;
    static constexpr unsigned kCoverAttempts = 3;
    unsigned cover_attempts = 0;
    std::string cover_notice;
    std::chrono::steady_clock::time_point cover_retry_after{};
    void cancel_covers() {
        ++cover_generation; pending_covers.reset(); visible_requests.clear();
        if (cover_job) cover_job->cancel();
    }
    void stop_covers() { cancel_covers(); cover_job.reset(); image_warm_job.reset(); }
    void poll_covers(bool input_pending);
    void schedule_library_details();
    std::vector<Hit> hits, links;
    std::optional<Anchor> link_return, confirmed_link_return;
    sync::PartPosition confirmed_page_end;
    bool sync_return = false, confirmed_sync_return = false;
    struct PageBoundary {
        std::size_t chapter, start, end;
        std::uint32_t part;
        bool return_bar, part_end, last_part;
    };
    std::vector<PageBoundary> page_history, computed_pages;
    void clear_page_history() { page_history.clear(); computed_pages.clear(); }
    void record_boundary(std::vector<PageBoundary>& entries, std::size_t start, std::size_t end) {
        const auto next = readable_offset(end);
        for (const auto& entry : entries)
            if (entry.chapter == chapter_index && entry.part == chapter.part &&
                entry.return_bar == link_return.has_value() && entry.start == start && entry.end == next) return;
        if (entries.size() == 64) entries.erase(entries.begin());
        entries.push_back({chapter_index, start, next, chapter.part, link_return.has_value(),
                           next == chapter.text.size(), chapter.last_part});
    }
    std::size_t chapter_index = 0, offset = 0, library_page = 0, toc_page = 0;
    std::vector<std::size_t> toc_starts, toc_visible;
    std::set<std::size_t> toc_collapsed;
    bool toc_locate_current = false, library_grid = false;
    std::string library_sort = "recent";
    BookmarkList bookmarks;
    bool contents_bookmarks = false;
    bool contents_highlights = false;  // Fork: bookmark panel shows the highlight tab.
    enum class BookmarkEdit : std::uint8_t { Page, HighlightAdd, HighlightDelete };
    BookmarkEdit bookmark_edit = BookmarkEdit::Page;
    static constexpr std::uint8_t kHighlightTint = 11;  // paper under highlighted text
#ifdef PICO_PAGE_READING_ONLY
    static constexpr bool kKoreaderAndDictionary = false;
#else
    static constexpr bool kKoreaderAndDictionary = true;  // Host keeps upstream flows so their tests still run.
#endif
    bool highlight_mode() const { return picco() || !kKoreaderAndDictionary; }
    void save_highlight();
    void delete_highlight(std::size_t index);
    void submit_bookmark_list(std::vector<Bookmark> list, std::uint64_t next_sequence, BookmarkEdit edit);
    std::vector<std::size_t> bookmark_indices() const {
        std::vector<std::size_t> found;
        if (!bookmarks_usable()) return found;
        for (std::size_t i = 0; i < bookmarks.bookmarks.size(); ++i)
            if (bookmarks.bookmarks[i].end.has_value() == (picco() && contents_highlights)) found.push_back(i);
        return found;
    }
    void draw_highlights() {
        if (!bookmarks_usable()) return;
        for (const auto& item : bookmarks.bookmarks) {
            if (!item.end) continue;
            std::uint32_t begin, end;
            if (!chapter.offset_for(item.anchor, begin) || !chapter.offset_for(*item.end, end) || end <= begin) continue;
            if (end <= page.start || begin >= page.end) continue;
            for (const auto& box : graphics::selection_boxes(page, std::max<std::size_t>(begin, page.start),
                                                             std::min<std::size_t>(end, page.end)))
                for (int y = box.y; y < box.y + box.height; ++y)
                    for (int x = box.x; x < box.x + box.width; ++x)
                        if (canvas.pixel(x, y) == 15) canvas.pixel(x, y, kHighlightTint);
        }
    }
    bool contents_jump_open = false, contents_jump_percent = false;
    bool contents_jump_accepts_queued_keys = false;
    std::string contents_jump_input;
    std::optional<std::size_t> contents_jump_current, contents_jump_located;
    std::optional<chapter_jump::EpubTocIndex> contents_jump_epub_index;
    int contents_jump_current_percent = 0, contents_jump_located_percent = -1;
    struct ContentsJumpPreview {
        std::optional<std::size_t> target_toc, current_toc;
        std::optional<chapter_jump::Position> target_position;
        std::uint64_t value = 0, minimum = 0, maximum = 0;
        int current_percent = 0, target_percent = 0;
        bool out_of_range = false, can_step_down = false, can_step_up = false;
        bool can_jump = false, same_position = false;
    };
    std::size_t bookmark_page = 0;
    mutable std::vector<std::uint32_t> bookmark_offsets;
    mutable std::string bookmark_offsets_resource;
    mutable std::uint32_t bookmark_offsets_part = 0;
    mutable std::uint64_t bookmark_offsets_version = 0;
    std::uint64_t bookmark_version = 1;
    bool bookmarks_usable() const {
        return bookmarks.status == StoreStatus::Ok || bookmarks.status == StoreStatus::Missing;
    }
    void load_bookmarks(BookmarkList* loaded = nullptr) {
        bookmarks = loaded ? std::move(*loaded) :
            store.load_bookmarks(book_path, document.metadata().book_id, revision_for(book_path, document.metadata()));
        ++bookmark_version;
        bookmark_page = 0;
    }
    bool bookmarked(std::size_t start, std::size_t end) const {
        if (!bookmarks_usable() || bookmarks.bookmarks.empty()) return false;
        if (bookmark_offsets_version != bookmark_version || bookmark_offsets_resource != chapter.resource ||
            bookmark_offsets_part != chapter.part) {
            bookmark_offsets.clear();
            for (const auto& bookmark : bookmarks.bookmarks) {
                std::uint32_t position;
                if (bookmark.end) continue;  // highlights do not mark the page
                if (chapter.offset_for(bookmark.anchor, position)) bookmark_offsets.push_back(position);
            }
            std::sort(bookmark_offsets.begin(), bookmark_offsets.end());
            bookmark_offsets_version = bookmark_version;
            bookmark_offsets_resource = chapter.resource;
            bookmark_offsets_part = chapter.part;
        }
        const auto first = std::lower_bound(bookmark_offsets.begin(), bookmark_offsets.end(), start);
        return first != bookmark_offsets.end() && *first < end;
    }
    std::vector<std::size_t> page_bookmarks() const {
        std::vector<std::size_t> found;
        if (!bookmarks_usable()) return found;
        for (std::size_t i = 0; i < bookmarks.bookmarks.size(); ++i) {
            std::uint32_t position;
            if (bookmarks.bookmarks[i].end) continue;
            if (chapter.offset_for(bookmarks.bookmarks[i].anchor, position) && position >= page.start && position < page.end)
                found.push_back(i);
        }
        return found;
    }
    /** Fork: Picco ribbon as one antialiased stroke of constant width with rounded joins; the inside is clean paper or gray. */
    void smooth_ribbon(int cx, int top, int height, bool filled, int half, int notch, int side) {
        const float r = side / 2.0F, left = -half + r, right = half - r, upper = r, lower = height - r;
        const float apex = lower - notch;
        struct Point { float x, y; };
        const std::array<Point, 6> path{{{left, upper}, {right, upper}, {right, lower}, {0, apex}, {left, lower}, {left, upper}}};
        for (int y = 0; y < height; ++y)
            for (int x = -half; x < half; ++x) {
                const float px = x + .5F, py = y + .5F;
                float nearest = 1e6F;
                for (std::size_t i = 0; i + 1 < path.size(); ++i) {
                    const float dx = path[i + 1].x - path[i].x, dy = path[i + 1].y - path[i].y;
                    const float t = std::clamp(((px - path[i].x) * dx + (py - path[i].y) * dy) / (dx * dx + dy * dy), 0.F, 1.F);
                    const float ox = px - path[i].x - t * dx, oy = py - path[i].y - t * dy;
                    nearest = std::min(nearest, ox * ox + oy * oy);
                }
                const float cover = std::clamp(r + .5F - std::sqrt(nearest), 0.F, 1.F);
                const bool inside = px > left && px < right && py > upper && py < apex + std::abs(px) * notch / right;
                if (!inside && cover <= 0) continue;
                const float paper = inside && filled ? kPiccoMark : 15.F;
                canvas.pixel(cx + x, top + y, static_cast<std::uint8_t>(paper + cover * (1.F - paper) + .5F));
            }
    }
    void bookmark_ribbon(int cx, int top, int height, bool filled, int half = 12, int notch = 12, int side = 2) {
        if (picco()) { smooth_ribbon(cx, top, height, filled, half, notch, side); return; }
        // Fork: even outline on every side; the V notch edges are about side*sqrt(2) wide horizontally so that
        // their diagonal stroke matches the straight sides. Filled ribbons keep a gray body inside it.
        const int diagonal = (side * 1414 + 500) / 1000;
        for (int y = 0; y < height; ++y) {
            const int cut = y < height - notch ? -1 : y - (height - notch);
            for (int x = -half; x < half; ++x) {
                const bool inside = cut < 0 || x < -cut || x >= cut;
                if (!inside) continue;
                const bool edge = y < side || x < -half + side || x >= half - side ||
                                  (cut >= 0 && ((x >= -cut - diagonal && x < -cut) || (x >= cut && x < cut + diagonal)));
                if (edge) canvas.pixel(cx + x, top + y, 1);
                else if (filled) canvas.pixel(cx + x, top + y, 1);
            }
        }
    }
    std::string bookmark_problem() const {
        switch (bookmarks.status) {
        case StoreStatus::Ok: case StoreStatus::Missing: return {};
        case StoreStatus::IdentityMismatch:
            return tr("书签文件与当前原书不符，未使用其中的书签。原文件已保留；本书加书签时，旧文件改名后保留在同一目录。");
        case StoreStatus::Invalid:
            return tr("书签文件无法读取，已保留原文件，暂不能添加或删除书签。阅读进度不受影响。");
        case StoreStatus::UnsupportedVersion:
            return tr("书签文件由较新的固件写入，本固件无法读取，原文件未修改。阅读进度不受影响。");
        default:
            return tr("书签文件读取失败，请检查 TF 卡后重新打开本书。阅读进度不受影响。");
        }
    }
    std::unique_ptr<ContentJob> bookmark_job;
    bool bookmark_adding = false;
    void toggle_bookmark();
    void poll_bookmark(bool redraw = true) {
        if (!bookmark_job || !async_content) return;
        if (!bookmark_job->started()) {
            if (image_warm_job) image_warm_job->cancel();
            if ((save_job && save_job->started()) || counting_job || cover_job || image_warm_job ||
                (foreground_job && foreground_job->started() && !foreground_job->done())) return;
            if (!bookmark_job->start()) {
                bookmark_job->result.bookmark_status = StoreStatus::IoError;
                if (!finish_bookmark(redraw) && !redraw) { bookmark_drain_failed = true; bookmark_drain_message = message; }
            }
            return;
        }
        if (!bookmark_job->done() || (redraw && display.busy())) return;
        finish_bookmark(redraw);
    }
    bool bookmark_drain_failed = false;
    std::string bookmark_drain_message;
    std::string bookmark_error;
    void wait_for_foreground() {
        if (!foreground_job || !foreground_job->started()) return;
        foreground_job->resume();
        foreground_job->wait();
    }
    void drain_bookmark() {
        if (!bookmark_job) return;
        if (!bookmark_job->started()) {
            stop_covers(); clear_prefetch(); stop_counting_job();
            wait_for_foreground();
            if (save_job && save_job->started()) { save_job->wait(); poll_save(); }
            poll_bookmark(false);
        }
        if (bookmark_job) {
            bookmark_job->wait();
            if (!finish_bookmark(false)) { bookmark_drain_failed = true; bookmark_drain_message = message; }
        }
    }
    bool bookmark_io_ready() {
        drain_bookmark();
        if (!bookmark_drain_failed) return true;
        bookmark_drain_failed = false;
        bookmark_error.clear();
        error(bookmark_drain_message);
        return false;
    }
    bool finish_bookmark(bool redraw);
    std::string library_home_root;
    bool folder_root = false;
    bool library_scan_failed() const {
        return library_listing.status != LibraryScan::Complete && library_listing.status != LibraryScan::Limited &&
               library_listing.status != LibraryScan::Partial;
    }
    const char* library_scan_notice() const;
    struct LibraryProblem {
        std::string title, summary;
        std::vector<std::string> steps;
        int action = 0;
        const char* action_label = "";
    };
    LibraryProblem library_problem() const;
    void draw_library_problem(int top);
    CardIssue card_issue = CardIssue::Removed;
    reading_footer::Position footer_position = reading_footer::Position::Pages;
    reading_footer::Device footer_device = reading_footer::Device::Battery;
    bool footer_charging = false;
    bool footer_pages_complete = false, footer_pages_failed = false;
    PageEffect page_effect = PageEffect::Off;
    bool refresh_from_settings = false, import_from_settings = false, help_from_settings = false, typography_from_settings = false;
    Origin origin_for(View source) const;
    const char *return_label(Origin origin) const {
        if (view == View::Error && error_onboarding_help) return tr("返回使用说明");
        switch (origin) {
        case Origin::Reading: return card_available ? tr("恢复阅读") : tr("返回书库");
        case Origin::Library: return tr("返回书库");
        case Origin::Settings: return tr("返回设置");
        }
        return tr("返回书库");
    }
    void return_to_origin(Origin origin, bool full = false) {
        if (view == View::Error && error_onboarding_help) {
            error_onboarding_help = false; help_page = 0; draw_help(); overlay(full); return;
        }
        if (origin == Origin::Reading && has_book()) { recover_body(); return; }
        if (origin == Origin::Settings) {
            draft = {}; edit_snapshot = {}; reset_overrides = false;
            leave_join(WifiPage::Home);
            std::fill(account.password.begin(), account.password.end(), '\0');
            account = {}; entry = {};
            draw_settings();
        } else draw_library();
        overlay(full);
    }
    std::string detail_path, detail_position, detail_error;
    BookSnapshot management_snapshot;
    bool delete_original = false, drawing_error = false;
    DocumentMetadata detail_metadata;
    std::unique_ptr<graphics::Canvas> detail_cover;
    ProgressResult detail_progress;
    std::optional<std::uint64_t> detail_size;
    std::uint64_t detail_generation = 0;
    std::optional<std::uint64_t> detail_statistics_ms;
    bool detail_statistics_due = false, detail_statistics_redraw = false;
    std::optional<int> battery_percent;
    std::uint64_t ui_sequence = 0;
    bool book_scope = true, card_available = true, font_fallback = false, builtin_body = false, weight_unavailable = false,
         reset_overrides = false;
    unsigned body_updates = 0;
    std::string cleaned_chapter_path;
    std::size_t cleaned_chapter_index = static_cast<std::size_t>(-1);
    std::string effective_font, effective_weight, last_recorded;
    std::vector<std::string> fonts;
    static constexpr std::size_t fonts_per_screen = 4;
    bool font_picker_open = false, font_entry_reset = false;
    bool heading_picker = false;  // Fork: the open picker chooses the chapter-title font instead of the body font.
    std::size_t font_picker_page = 0;
    std::string font_entry, font_entry_weight, heading_entry;
    std::vector<std::string> picker_fonts() const {
        if (!heading_picker) return fonts;
        std::vector<std::string> choices{"", "builtin"};
        choices.insert(choices.end(), fonts.begin(), fonts.end());
        return choices;
    }
    std::function<void()> deferred;
    bool save_failed = false, notice_shown = false;
    bool turned = false;
    static constexpr const char *kFallbackFontNotice = "所选字体不可用，已使用替代字体";
    static constexpr const char *kWeightUnavailableNotice = "所选字重不可用，保留字体原有字重";
    static constexpr const char *kBuiltinFontNotice = "未找到正文字体，已使用内置字体";
    static constexpr const char *kMissingNotice = "部分字符无法显示，可在排版中更换字体";
    static constexpr const char *kSaveFailed = "进度未保存，请检查 TF 卡后重试";
    static constexpr std::size_t not_counting = static_cast<std::size_t>(-1);
    static constexpr std::size_t max_pages_bytes = kPageIndexBytes;
    PageIndices chapter_pages;
    std::vector<bool> counted;
    std::vector<bool> counted_live;
    // Fork: chapters that cannot be loaded count as one page and are tried again when the book is next opened.
    std::vector<std::size_t> unreadable_chapters;
    std::optional<std::chrono::steady_clock::time_point> pages_unsaved_since;
    std::string pages_name, pages_header, font_identity;
    std::shared_ptr<FileDigest> font_scan;
    static constexpr unsigned font_scan_slices_with_page_index = 16;
    std::optional<unsigned> font_scan_slice_limit;
    unsigned completed_font_scan_slices = 0;
    bool pages_cache_disabled = false;
    std::string body_font_path() const {
        return builtin_body ? "" : root + "/" +
            (font_fallback ? "Fonts/LXGWWenKai-Regular.ttf" : effective_font);
    }
    Chapter counting_chapter;
    bool async_content = false;
    std::uint64_t counting_generation = 0;
    bool allow_pagination_metric_cache = true;
    std::shared_ptr<PaginationSession> counting_session;
    void invalidate_counting() {
        ++counting_generation;
        counting_session.reset();
        font_scan_slice_limit.reset();
        completed_font_scan_slices = 0;
    }
    bool reclaim_counting_session() {
        allow_pagination_metric_cache = false;
        return yield_counting_session();
    }
    bool yield_counting_session() {
        if (!counting_session) return false;
        if (counting_job && counting_job->request.session) counting_job->cancel();
        counting_session.reset();
        return true;
    }
    std::unique_ptr<ContentJob> counting_job;
    std::unique_ptr<ContentJob> foreground_job;
    unsigned mapping_start_attempts = 0;
    std::chrono::steady_clock::time_point mapping_start_retry{};
    std::optional<ContentJob::Request> pending_content;
    std::shared_ptr<DictionarySession> dictionary_session;
    std::chrono::steady_clock::time_point dictionary_panel_due{}, dictionary_slow_due{};
    bool dictionary_slow = false;
    std::vector<DictionaryItem> dictionary_items;
    std::vector<DictionaryItem> dictionary_failed_sources;
    std::size_t dictionary_list_page = 0, dictionary_source = 0, dictionary_entry = 0, dictionary_entry_base = 0;
    bool dictionary_list_complete = true, dictionary_full = false, dictionary_search_all = true;
    bool dictionary_missing_glyphs = false, dictionary_omitted_fields = false;
    bool dictionary_previous_exhausted = false, dictionary_next_exhausted = false;
    int dictionary_retry_direction = 0;
    std::size_t dictionary_layout_anchor = 0, dictionary_picker_page = 0;
    bool dictionary_choosing = false, dictionary_settings_from_lookup = false, dictionary_settings_changed = false;
    std::string dictionary_return_notice, dictionary_settings_source;
    int dictionary_page_move = 0;
    int dictionary_touch_y = 0;
    std::string dictionary_notice, dictionary_headword, dictionary_name, dictionary_matched_word;
    dictionary::Selection dictionary_selection;
    dictionary::Selection dictionary_contact_anchor;
    std::uint64_t dictionary_contact = 0;
    std::size_t dictionary_trigger = 0;
    int dictionary_drag_dx = 0, dictionary_drag_dy = 0;
    bool dictionary_selecting = false, dictionary_manual = false;
    bool dictionary_selection_dirty = false, dictionary_query_pending = false, dictionary_close_pending = false;
    std::vector<dictionary::Candidate> dictionary_candidates;
    std::vector<dictionary::Entry> dictionary_entries;
    bool dictionary_more_entries = false, dictionary_page_end = true;
    std::shared_ptr<const std::vector<dictionary::Field>> dictionary_definition;
    std::vector<dictionary::TextCursor> dictionary_pages;
    dictionary::TextCursor dictionary_next;
    std::uint32_t dictionary_page_number = 0;
    graphics::Page dictionary_page;
    void queue_dictionary(ContentJob::Request request);
    void open_dictionary_settings(bool from_lookup = false);
    void leave_dictionary_settings();
    void draw_dictionary_sources();
    void cancel_dictionary_sources();
    void select_dictionary(std::size_t source);
    void navigate_dictionary(int direction);
    void draw_dictionary_settings();
    void begin_dictionary(int x, int y, bool selecting = false);
    bool dictionary_contact_input(const AppInput& input, bool accepted);
    void submit_dictionary_selection();
    void flush_dictionary_selection();
    void reset_dictionary_contact();
    void query_dictionary(bool retry = false, bool defer_panel = false);
    void poll_dictionary_panel();
    void page_dictionary(int movement = 0, bool redraw = true);
    void draw_dictionary();
    void finish_dictionary(ContentJob& job);
    void dictionary_control(int id, bool by_scalar = false);
    void close_dictionary();
    std::optional<dictionary::Selection> dictionary_range_step(int id, bool by_scalar) const;
    std::pair<int, int> dictionary_bounds(bool full) const;
    graphics::LayoutSpec dictionary_layout(bool full) const;
    std::shared_ptr<const ContentCacheEntry> chapter_cache, recent_chapter_cache;
    bool chapter_cache_write_needed = false, recent_cache_write_needed = false;
    void adopt_chapter_cache(ContentCacheEntry entry) {
        if (entry.bytes.empty()) return;
        chapter_cache_write_needed = !entry.from_disk;
        chapter_cache = std::make_shared<ContentCacheEntry>(std::move(entry));
    }
    std::unique_ptr<ContentJob> prepared_chapter;
    std::shared_ptr<ChapterSession> chapter_session;
    std::size_t chapter_stream_bytes = 0;
    static constexpr std::size_t maximum_library_chapter_stream_bytes = 1024U * 1024;
    bool chapter_session_in_library = false;
    bool has_original_next_part() const {
        return chapter_session && chapter_session.use_count() == 1 && !chapter.last_part &&
            reading_detail() == ChapterLoad::Original &&
            chapter_session->document.has_chapter_stream(chapter_index, ChapterLoad::Original, chapter.part + 1);
    }
    void cancel_chapter_prefetch() {
        if (counting_job && counting_job->request.chapter_prefetch) counting_job->cancel();
        prepared_chapter.reset();
    }
    void release_chapter_session() {
        cancel_chapter_prefetch();
        chapter_session.reset(); chapter_stream_bytes = 0; chapter_session_in_library = false;
    }
    std::uint64_t chapter_prefetch_hits = 0;
    std::size_t prepared_chapter_size_bytes = 0;
    bool chapter_prefetch_attempted = false;
    bool chapter_prefetch_cancelled_for_pressure = false;
    bool chapter_prefetch_due(bool allow_unsaved = false) const;
    void prepare_chapter();
    void finish_chapter(ContentJob& job, PageTurnOrigin origin);
    std::optional<std::chrono::steady_clock::time_point> chapter_feedback_after;
    std::unique_ptr<graphics::Canvas> prepared_image;
    std::vector<std::size_t> prepared_image_failures;
    std::uint64_t foreground_generation = 0;
    PP_DIAGNOSTIC(std::uint64_t diagnostic_session = 0, diagnostic_layout = 0;)
    bool content_loading = false, image_prepared = false;
    bool inline_image_pending = false, body_images_pending = false;
    std::chrono::steady_clock::time_point inline_image_after = std::chrono::steady_clock::time_point::max();
    std::string prepared_image_error;
    enum class ChapterCacheRetention { Discard, Keep };
    void abandon_content(ChapterCacheRetention cache_retention = ChapterCacheRetention::Discard) {
        cancel_covers();
        ++foreground_generation;
        if (foreground_job) foreground_job->cancel();
        pending_content.reset();
        if (cache_retention == ChapterCacheRetention::Discard) {
            chapter_cache.reset(); recent_chapter_cache.reset();
            chapter_cache_write_needed = recent_cache_write_needed = false;
        }
        chapter_prefetch_attempted = false;
        release_chapter_session();
        chapter_feedback_after.reset();
        content_loading = image_prepared = false;
        inline_image_pending = false;
        prepared_image.reset();
        prepared_image_failures.clear();
    }
    Hit loading_cancel{};
    void loading(const std::string &status) {
        loading_origin = origin_for(view);
        const bool panel = view == View::Tools || view == View::Contents || view == View::Typography ||
                           view == View::Refresh || view == View::Sync || view == View::Confirmation;
        if (panel && body_canvas) canvas = *body_canvas;
        else if (panel || view == View::Error) canvas.fill_rect(0, 104, 684, 1112, 15);
        const int top = view == View::StorageSettings ? 1080 :
            panel || view == View::Reading || view == View::Error ? footer_top : footer_zone;
        content_loading = true;
        view = View::Loading;
        hits.clear();
        canvas.fill_rect(0, top, 684, 1216 - top, 15);
        if (top == footer_zone) canvas.line(0, top, 683, top, 1, 2);
        if (picco()) {
            // Fork: clear of the page-turn zones and of the Aa sheet's Apply button, so an impatient second tap never cancels.
            text(status, 36, 1156, 22, 228, 3);
            button(Dismiss, tr("取消"), 272, 1140, 140, 64, false, 24);
        } else {
            text(status, 36, 1156, 24, 400, 3);
            button(Dismiss, tr("取消"), 488, 1140, 160, 64, false, 24);
        }
        loading_cancel = hits.back();
        overlay();
    }
    void close_image_viewer() {
        viewer_original.reset();
        image_viewing = false; image_contrast_level = 0;
        view = View::Reading;
        if (body_canvas && body_bookmarked != bookmarked(page.start, page.end) && render_body(offset)) { overlay(); return; }
        if (body_canvas) canvas = *body_canvas;
        links = body_links;
        overlay();
    }
    void draw_image_viewer(bool full = false);
    const graphics::ImageBox* image_at(int x, int y) const {
        if (view != View::Reading || image_viewing || content_loading || display.busy() ||
            pending || !card_available || usb_prepared || y >= reading_touch_bottom())
            return nullptr;
        for (const auto& link : links)
            if (link.contains(x, y)) return nullptr;
        for (const auto& box : page.images)
            if (!box.resource.empty() && x >= box.x && x < box.x + box.width &&
                y >= box.y && y < box.y + box.height)
                return &box;
        return nullptr;
    }
    void trim_glyph_caches_for_free_memory(std::size_t required_free_bytes) {
#ifdef ESP_PLATFORM
        for (auto* font : {&library_font, &body, &ui}) {
            const auto available = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
            if (available >= required_free_bytes) return;
            const auto cached = font->cached_glyph_bytes();
            font->trim_glyph_cache(cached - std::min(cached, required_free_bytes - available), font->cached_glyphs());
            if (font->cached_glyph_bytes() < cached) ++cache_evictions;
        }
#else
        static_cast<void>(required_free_bytes);
#endif
    }
    void make_room_for_cold_image() {
        trim_glyph_caches_for_free_memory(ContentJob::cold_image_memory_required_bytes + 256U * 1024);
    }
    void begin_image_viewer(const graphics::ImageBox& box) {
        if (!body_canvas && !body_cache_room()) {
            message = tr("内存不足，无法查看图片");
            footer(); overlay();
            return;
        }
        body_canvas = canvas;
        body_spec = reading_layout(settings, link_return.has_value());
        body_links = links;
        body_bookmarked = bookmarked(page.start, page.end);
        abandon_content();
        release_counting(); clear_prefetch(); make_room_for_cold_image();
        const auto request_storage = std::make_unique<ContentJob::Request>(); auto& request = *request_storage;
        request.kind = ContentJob::Kind::ImageViewer;
        request.root = root; request.path = root + "/" + book_path; request.identity = document.metadata();
        request.page.images.push_back({box.begin, viewer_left, viewer_top, viewer_width, viewer_height, box.resource});
        request.image_resource = box.resource;
        request.generation = foreground_generation;
        request.chapter = chapter_index; request.part = chapter.part;
        pending_content = std::move(request);
        loading(tr("正在查看图片…"));
    }
    bool begin_image(std::size_t start, const graphics::Page& planned, bool preview = false, bool progressive = false);
    bool begin_open(const std::string& path, ContentJob::Kind kind = ContentJob::Kind::Open) {
        cancel_sync();
        const auto request_storage = std::make_unique<ContentJob::Request>(); auto& request = *request_storage;
        request.kind = kind;
        if (kind == ContentJob::Kind::Open) {
            if (!chapter_session) chapter_session = std::make_shared<ChapterSession>();
            request.chapter_session = chapter_session;
        } else if (chapter_session_in_library) release_chapter_session();
        request.root = root; request.relative_path = path; request.path = root + "/" + path;
        request.generation = foreground_generation;
        struct stat info{};
        const auto found = identities.find(path);
        if (controlled_storage && found != identities.end() && stat(request.path.c_str(), &info) == 0 &&
            found->second.size == info.st_size && found->second.modified == info.st_mtime && found->second.inode == info.st_ino) {
            request.identity = found->second.identity;
            if (kind == ContentJob::Kind::Open && path == book_path) request.book_index = verified_reader_index();
        } else if (kind == ContentJob::Kind::Open && path == book_path) {
            request.book_index = document.book_index();
        }
        request.content_revision = revision_for(path, request.identity);
        if (kind == ContentJob::Kind::Inspect && stat(request.path.c_str(), &info) == 0) {
            const auto cover = cover_entry(path, info, 120, 160, false);
            request.cache_name = cover.name; request.cache_header = cover.header;
            request.layout.width = 120; request.layout.height = 160;
        }
        pending_content = std::move(request);
        clear_prefetch(); covers.clear();
        loading(tr("正在准备书籍…"));
        if (kind == ContentJob::Kind::Open) { clear_body_cache(); release_author_fonts(); release(chapter); page = {}; }
        return true;
    }
    bool begin_chapter(std::size_t index, std::uint32_t part, ContentJob::Target target,
                       std::size_t position = 0, PageTurnOrigin origin = PageTurnOrigin::Middle,
                       const Anchor& anchor = {}, const std::string& fragment = "");
    bool begin_seek(const Anchor& anchor) {
        std::size_t index;
        if (!document.chapter_index_for(anchor.resource, index)) { error(tr("目标位置不在正文中")); return false; }
        return begin_chapter(index, 0, ContentJob::Target::Anchor, 0, PageTurnOrigin::Middle, anchor);
    }
    void complete_inline_image(const ContentJob& job);
    void poll_content(bool allow_inline = true);

    void stop_counting_job() {
        sleep_cover_deadline.reset();
        if (counting_job) {
            counting_job->cancel();
            if (counting_job->request.kind == ContentJob::Kind::ReadingStatistics) {
                counting_job->wait();
                poll_counting_job();
            } else counting_job.reset();
        }
        counting_session.reset();
        font_scan.reset();
    }
    void poll_counting_job();
    std::size_t counting_index = not_counting, counting_offset = 0;
    std::uint32_t counting_part = 0;
    std::size_t counting_blocked = not_counting;
    std::chrono::steady_clock::time_point counting_retry{};
    void defer_counting() {
        counting_blocked = chapter_index;
        counting_retry = std::chrono::steady_clock::now() + std::chrono::seconds(1);
    }
    bool counting_loaded = false;
    std::optional<std::chrono::steady_clock::time_point> sleep_cover_deadline;
    bool sleep_waiting_for_cover = false;
    std::unique_ptr<graphics::Canvas> sleep_cover_image;
    bool sleep_screen_shows_book() const {
        return card_available && has_book() && (sleep_origin == Origin::Reading || settings.sleep_screen != "cover");
    }
    /** Fork: cover sleep screen uses the open book, or else the most recently read one (also from the library). */
    std::string sleep_cover_path() const {
        if (!card_available) return {};
        if (!picco()) return sleep_screen_shows_book() ? book_path : std::string{};
        const auto& path = has_book() ? book_path : last_book;
        return path.empty() || txt_name(path) || !safe_existing(root, path) ? std::string{} : path;
    }
    void prepare_sleep_cover() {
        if (counting_job) return;
        sleep_cover_image.reset();
        const auto path = sleep_cover_path();
        struct stat info{};
        if (path.empty() || stat((root + "/" + path).c_str(), &info) != 0) return;
        const auto cover = cover_entry(path, info, 684, 1040, true);
        const auto request_storage = std::make_unique<ContentJob::Request>(); auto& request = *request_storage;
        request.kind = ContentJob::Kind::SleepCover; request.root = root; request.path = root + "/" + path;
        request.cache_name = cover.name; request.cache_header = cover.header; request.cover_crop = true;
        request.layout.width = 684; request.layout.height = 1040; request.generation = counting_generation;
        counting_job = std::make_unique<ContentJob>(std::move(request));
        if (!counting_job->start()) counting_job.reset();
    }
    bool pages_complete = false, pages_failed = false, pages_cache_pending = false;
    std::size_t counted_chapters_since_cache_write = 0;

    Impl(std::string card, std::string id)
        : root(std::move(card)), writer(std::move(id)), store(root) {}
    bool start(const Frame &frame) override {
        PP_DIAGNOSTIC(
            if (frame.purpose == FramePurpose::Body) {
                diagnostic_session = frame.token.session;
                diagnostic_layout = frame.token.layout;
            }
        )
        pause_statistics();
        if (frame.purpose == FramePurpose::Body) statistics_confirmed = false;
        if (statistics_collector.pending_count() && (view != View::Reading || image_viewing || content_loading))
            statistics_flush_requested = true;
        pending = frame;
        return true;
    }
    bool has_book() const {
        return !book_path.empty();
    }
    std::unique_ptr<ContentJob> save_job;
    std::optional<SaveRequest> saving_request;
    bool save_error_pending = false, recent_save_failed = false;
    void poll_save();
    void discard_unstarted_saves() {
        if (save_job && !save_job->started()) {
            if (saving_request) session.saved(*saving_request, false);
            saving_request.reset();
            save_job.reset();
        }
        if (bookmark_job && !bookmark_job->started()) {
            finish_bookmark(false);
            bookmark_drain_failed = true;
            bookmark_drain_message = message;
        }
        pending_position.reset();
    }
    void drain_save() {
        drain_bookmark();
        if (!save_job) return;
        stop_covers(); clear_prefetch(); stop_counting_job();
        wait_for_foreground();
        poll_save();
        if (save_job) { save_job->wait(); poll_save(); }
    }
    void schedule_save() {
        if (!card_available) return;
        if (!async_content) { if (!persist()) error(message); return; }
        if (save_job) return;
        saving_request = session.request_save();
        if (saving_request) pages_since_save = 0;
        if (!saving_request && (!session.visible_record() || last_recorded == book_path || recent_save_failed)) return;
        if (cover_job && cover_job->request.generation == cover_generation) {
            ++cover_generation;
            if (cover_job->request.kind == ContentJob::Kind::LibraryCovers && !cover_job->request.book_title_work) {
                pending_covers = cover_job->request;
                pending_covers->generation = cover_generation;
            }
            cover_job->cancel();
        }
        const auto request_storage = std::make_unique<ContentJob::Request>(); auto& request = *request_storage;
        request.kind = ContentJob::Kind::SaveProgress; request.root = root; request.relative_path = book_path;
        request.record = saving_request ? saving_request->record : *session.visible_record();
        if (!saving_request) request.progress_save_policy = ProgressSavePolicy::ReuseConfirmed;
        request.save_last_book = !recent_save_failed && last_recorded != book_path;
        save_job = std::make_unique<ContentJob>(std::move(request));
        if (counting_job) counting_job->cancel();
        poll_save();
    }
    bool persist() {
        drain_save();
        save_error_pending = false;
        const bool bookmark_stored = !std::exchange(bookmark_drain_failed, false);
        if (!bookmark_stored) message = bookmark_drain_message;
        if (!card_available) return !session.needs_save() && bookmark_stored;
        auto request = session.request_save();
        if (!request)
            return !session.needs_save() && bookmark_stored;
        pages_since_save = 0;
        const StageTimer timer{"progress_commit", 0};
        const auto result = store.save_progress(book_path, request->record);
        const bool okay =
            result.status == StoreStatus::Ok && result.record && *result.record == request->record;
        session.saved(*request, okay);
        save_failed = !okay;
        if (okay) defer_statistics_commit();
        else message = tr(kSaveFailed);
        return okay && bookmark_stored;
    }
    const char* tr(const char* source) const { return i18n::text(settings.language, source); }
    std::string trf(const char* source, std::initializer_list<i18n::Argument> arguments) const {
        return i18n::format(settings.language, source, arguments);
    }
    void text(const std::string &value, int x, int top, int size = 28, int max_width = 612,
              std::uint8_t gray = 1, bool bold = false);
    void text(graphics::Font& font, const std::string& value, int x, int top, int size = 28,
              int max_width = 612, std::uint8_t gray = 1, bool bold = false);
    static bool word_scalar(char32_t c) {
        return (c >= U'0' && c <= U'9') || (c >= U'A' && c <= U'Z') || (c >= U'a' && c <= U'z') ||
               (c >= 0x00c0 && c <= 0x024f && c != U'×' && c != U'÷') || (c >= 0x1e00 && c <= 0x1eff) ||
               std::u32string_view(U"._-/%',!?;:«»").find(c) != std::u32string_view::npos;
    }
    static int run_width(graphics::Font& font, const std::u32string &scalars, std::size_t index) {
        if (!word_scalar(scalars[index]) || (index && word_scalar(scalars[index - 1]))) return 0;
        int width = 0;
        for (; index < scalars.size() && word_scalar(scalars[index]); ++index) width += font.advance(scalars[index]);
        return width;
    }
    int wrapped(const std::string &value, int x, int top, int width, int size = 26,
                bool draw = true, std::uint8_t gray = 1) {
        return wrapped(ui, value, x, top, width, size, draw, gray);
    }
    int wrapped(graphics::Font& font, const std::string &value, int x, int top, int width, int size = 26,
                bool draw = true, std::uint8_t gray = 1) {
        const FontSizeRestore restore(font, &font == &body);
        if (!font.set_pixel_size(size)) return 0;
        const auto metrics = font.metrics();
        const int line = metrics.ascender + metrics.descender + 2;
        const auto scalars = decode_utf8(value);
        int used = 0, rows = 1;
        for (std::size_t i = 0; i < scalars.size(); ++i) {
            const int advance = font.advance(scalars[i]), run = run_width(font, scalars, i);
            const bool closing = std::u32string_view(U"，。、；：！？）」』”’》").find(scalars[i]) != std::u32string_view::npos;
            if (used && !closing && (used + advance > width || (run <= width && used + run > width))) {
                used = 0;
                ++rows;
            }
            if (!used && rows > 1 && scalars[i] == U' ') continue;
            if (draw)
                font.draw(canvas, scalars[i], x + used, top + (rows - 1) * line + metrics.ascender, gray);
            used += advance;
        }
        return rows * line;
    }
    int text_width(const std::string &value, int size) { return text_width(ui, value, size); }
    /** Fork: system text size. "small" draws interface text at 7/8 size; reading text is unaffected. */
    int ui_px(const graphics::Font& font, int size) const {
        return settings.ui_size == "small" && (&font == &ui || &font == &library_font) ? std::max(12, (size * 7 + 4) / 8) : size;
    }
    int text_width(graphics::Font& font, const std::string &value, int size) {
        size = ui_px(font, size);
        const FontSizeRestore restore(font, &font == &body);
        if (!font.set_pixel_size(size)) return 0;
        if (ui_serif && &font == &ui) ui_cjk.set_pixel_size(size);
        int length = 0;
        for (auto c : decode_utf8(value))
            length += glyph_face(font, c).advance(c);
        return length;
    }
    int top_for_middle(graphics::Font& font, int size, int middle, bool bold = false) {
        size = ui_px(font, size);
        const FontSizeRestore restore(font, &font == &body);
        if (!font.set_pixel_size(size)) return middle - size / 2;
        int above = 0, rows = 0;
        if (!font.ink_rows(font.contains(U'中') ? U'中' : U'H', above, rows, bold) || !rows) return middle - size / 2;
        return middle + above - rows / 2 - font.metrics().ascender;
    }
    void center(const std::string &value, int x, int top, int w, int size = 28,
                std::uint8_t gray = 1, bool bold = false) {
        text(value, x + std::max(0, (w - text_width(value, size)) / 2), top, size, w, gray, bold);
    }
    /** Fork: Boox Picco look (serif interface). Classic layout stays for the sans interface and upstream tests. */
    bool picco() const { return ui_serif; }
    /** Fork Picco gray scale (0 black .. 15 white; Gray8 page updates keep 8 even steps). */
    static constexpr std::uint8_t kPiccoCharge = 11;  // battery level fill (user: gray level 3 of 8)
    static constexpr std::uint8_t kPiccoSelect = 9;   // selected tab, switch, button fill (user: light gray, level 4 of 8, never black)
    static constexpr std::uint8_t kPiccoBar = 15;     // bar paper stays white; bar_dots() adds the dot screen
    /** Fork: fine dot screen of the reading bars, laid over a finished bar between its edge lines. A dot is left
     *  out where ink is closer than two pixels, so the screen runs right up to the letters and they stay clean. */
    void bar_dots(int top, int bottom) {
        if (!picco()) return;
        const auto paper = [&](int x, int y) { return canvas.pixel(x, y) == 15; };
        for (int y = (top + 6) & ~3; y < bottom - 3; y += 4)
            for (int x = y & 4 ? 4 : 2; x < 682; x += 4) {
                if (!paper(x, y) || !paper(x - 2, y) || !paper(x + 2, y) || !paper(x, y - 2) || !paper(x, y + 2)) continue;
                if (!paper(x - 1, y - 1) || !paper(x, y - 1) || !paper(x + 1, y - 1) || !paper(x - 1, y) || !paper(x + 1, y) ||
                    !paper(x - 1, y + 1) || !paper(x, y + 1) || !paper(x + 1, y + 1)) continue;
                canvas.pixel(x, y, 8);
            }
    }
    /** Lays `gray` over a pixel with 0..1 coverage, for smooth curves. */
    void blend(int x, int y, std::uint8_t gray, float cover) {
        if (cover <= 0) return;
        const float under = canvas.pixel(x, y);
        canvas.pixel(x, y, static_cast<std::uint8_t>(under + std::min(cover, 1.F) * (gray - under) + .5F));
    }
    /** Ink on a selected fill: white on dark selections, black on light ones. */
    std::uint8_t select_ink() const { return picco() && kPiccoSelect > 7 ? 1 : 15; }
    std::uint8_t select_muted() const { return picco() && kPiccoSelect > 7 ? 3 : 15; }
    static constexpr std::uint8_t kPiccoRule = 9;     // dotted separators and bar edges
    static constexpr std::uint8_t kPiccoMark = 7;     // filled bookmark ribbon (user: gray level 5 of 8, never black)
    static constexpr std::uint8_t kPiccoCard = 8;     // card and dialog edges (one even Gray8 step, reads crisp)
    static constexpr std::uint8_t kPiccoEdge = 1;     // button edges: solid ink, the sharpest line e-ink draws
    /** Fork: Picco sub-pages group consecutive list rows into soft rounded cards, drawn at present time. */
    struct GroupRow { int y, h; View view; };
    std::vector<GroupRow> picco_rows;
    View header_view = View::Library;
    void group_row(int y, int h) {
        if (!picco()) return;
        for (const auto& row : picco_rows) if (row.y == y && row.h == h && row.view == view) return;
        picco_rows.push_back({y, h, view});
    }
    void draw_row_groups() {
        if (!picco() || picco_rows.empty() || header_view != view) return;
        std::vector<GroupRow> rows;
        for (const auto& row : picco_rows) if (row.view == view) rows.push_back(row);
        std::sort(rows.begin(), rows.end(), [](const GroupRow& a, const GroupRow& b) { return a.y < b.y; });
        for (std::size_t first = 0; first < rows.size();) {
            std::size_t last = first;
            while (last + 1 < rows.size() && rows[last + 1].y - (rows[last].y + rows[last].h) <= 24) ++last;
            const int top = rows[first].y + std::min(10, rows[first].h / 8);
            const int bottom = rows[last].y + rows[last].h - 1;
            canvas.fill_rect(20, bottom - 4, 644, 5, 15);  // the card edge replaces the last row's rule
            rounded_rect(16, top, 652, bottom - 2 - top, 20, 2, kPiccoCard, false);
            first = last + 1;
        }
    }
    /** Fork: fade what is behind a Picco dialog (black becomes light gray). */
    void fade_canvas() {
        static const auto table = [] {
            std::array<std::uint8_t, 256> values{};
            const auto light = [](int p) { return 15 - (15 - p) / 3; };
            for (int i = 0; i < 256; ++i) values[i] = static_cast<std::uint8_t>(light(i >> 4) << 4 | light(i & 15));
            return values;
        }();
        auto* data = canvas.data();
        const std::size_t count = static_cast<std::size_t>(canvas.stride()) * canvas.height();
        for (std::size_t i = 0; i < count; ++i) data[i] = table[data[i]];
    }
    struct DialogAction { int id = 0; std::string label; };
    /** Fork: Picco dialog. Centered rounded card: icon in a ring, centered title and text, a light gray pill for
     *  the action and a plain text button to cancel. Returns the card top. */
    int picco_dialog(const std::string& title, const std::string& object, const std::string& path,
                     const std::string& body, const DialogAction& action, const DialogAction& cancel,
                     bool fade = true, const std::string& note_text = {}) {
        draw_row_groups();
        picco_rows.clear();
        constexpr int card_x = 48, card_w = 588, pad = 40, inner_x = card_x + pad, inner_w = card_w - 2 * pad;
        constexpr int pill_h = 84, text_button_h = 76;
        auto& object_font = library_text_font();
        const int title_h = title_lines(title, inner_x, 0, inner_w, 30, true, 3, 1, false, true);
        const int object_h = object.empty() ? 0 : title_lines(object_font, object, inner_x, 0, inner_w, 26, true, 2, 1, false, true);
        const int path_h = path.empty() ? 0 : title_lines(object_font, path, inner_x, 0, inner_w, 20, false, 2, 3, false, true);
        const int body_h = body.empty() ? 0 : title_lines(body, inner_x, 0, inner_w, 23, false, 6, 3, false, true);
        const int note_h = note_text.empty() ? 0 : title_lines(note_text, inner_x, 0, inner_w, 20, false, 2, 5, false, true);
        int height = 36 + 64 + 24 + title_h;
        if (object_h) height += 20 + object_h;
        if (path_h) height += 8 + path_h;
        if (body_h) height += 18 + body_h;
        if (note_h) height += 12 + note_h;
        height += 36 + pill_h + (cancel.id ? 8 + text_button_h : 0) + 20;
        const int top = std::max(120, (1216 - height) / 2);
        if (fade) fade_canvas(); else canvas.clear();
        canvas.fill_rect(card_x, top, card_w, height, 15);
        // Clean white corners outside the rounded edge on a faded background.
        rounded_rect(card_x, top, card_w, height, 28, 2, kPiccoCard, false);
        int y = top + 36;
        ring(card_x + card_w / 2, y + 32, 32, 2, 3);
        center("!", card_x + card_w / 2 - 20, top_for_middle(ui, 30, y + 32, true), 40, 30, 3, true);
        y += 64 + 24;
        title_lines(title, inner_x, y, inner_w, 30, true, 3, 1, true, true);
        y += title_h;
        if (object_h) { y += 20; title_lines(object_font, object, inner_x, y, inner_w, 26, true, 2, 1, true, true); y += object_h; }
        if (path_h) { y += 8; title_lines(object_font, path, inner_x, y, inner_w, 20, false, 2, 3, true, true); y += path_h; }
        if (body_h) { y += 18; title_lines(body, inner_x, y, inner_w, 23, false, 6, 3, true, true); y += body_h; }
        if (note_h) { y += 12; title_lines(note_text, inner_x, y, inner_w, 20, false, 2, 5, true, true); y += note_h; }
        y += 36;
        rounded_rect(inner_x, y, inner_w, pill_h, pill_h / 2, 2, kPiccoSelect, true);
        button_label(action.label, inner_x, y, inner_w, pill_h, 27, select_ink(), true);
        hits.push_back({inner_x, y, inner_w, pill_h, action.id});
        y += pill_h + 8;
        if (cancel.id) {
            button_label(cancel.label, inner_x, y, inner_w, text_button_h, 26, 1);
            hits.push_back({inner_x, y, inner_w, text_button_h, cancel.id});
        }
        return top;
    }
    std::size_t typography_page = 0;
    /** Picco list row with round −/+ buttons around the value. */
    void stepper_row(int y, int height, const std::string& label, const std::string& value,
                     int less_id, int more_id, bool can_less, bool can_more) {
        const int cy = y + height / 2;
        text(label, 36, top_for_middle(ui, 26, cy), 26, 380);
        constexpr int less_x = 456, more_x = 624, radius = 24;
        ring(less_x, cy, radius, 2, can_less ? 1 : 5);
        ring(more_x, cy, radius, 2, can_more ? 1 : 5);
        canvas.fill_rect(less_x - 10, cy - 1, 21, 3, can_less ? 1 : 5);
        canvas.fill_rect(more_x - 10, cy - 1, 21, 3, can_more ? 1 : 5);
        canvas.fill_rect(more_x - 1, cy - 10, 3, 21, can_more ? 1 : 5);
        center(value, less_x + radius, top_for_middle(ui, 22, cy), more_x - less_x - 2 * radius, 22, 3);
        if (can_less) hits.push_back({less_x - 44, y, 88, height, less_id});
        if (can_more) hits.push_back({more_x - 44, y, 88, height, more_id});
        dotted_rule(36, 647, y + height - 2);
        group_row(y, height);
    }
    void pill_switch(int right, int cy, bool on) {
        constexpr int w = 92, h = 40;
        const std::uint8_t ink = on ? kPiccoSelect : 8;
        const int x = right - w, y = cy - h / 2;
        rounded_rect(x, y, w, h, h / 2, 2, ink, false);
        // Knob on the left, label on the right, as on the Picco.
        rounded_rect(x + 11, cy - 10, 20, 20, 10, 0, ink, true);
        const std::string label = on ? "ON" : "OFF";
        text(label, x + 40 + (w - 40 - text_width(label, 18)) / 2 - 4, top_for_middle(ui, 18, cy), 18, w - 40, on ? 1 : 3, on);
    }
    void value_row(int id, const std::string &title, const std::string &description,
                   const std::string &value, int y, int height = 104, bool bold_value = false, bool opens = true,
                   bool disabled = false, bool bottom_rule = true, std::uint8_t value_gray = 1,
                   bool wrap_description = false) {
        if (picco()) {
            const std::uint8_t gray = disabled ? 5 : 1;
            const bool toggle = value == tr("开") || value == tr("关");
            const bool chevron = id && opens && !disabled && !toggle;
            int right = 648;
            if (toggle) { pill_switch(648, y + height / 2, value == tr("开")); right = 540; }
            else if (chevron) { ui_icon(ui_icons::kCaretRight, 628, y + height / 2, 3); right = 600; }
            const int value_width = toggle ? 0 : std::min(text_width(value, 22), 300);
            if (value_width) text(value, right - value_width, top_for_middle(ui, 22, y + height / 2), 22, value_width,
                                  disabled ? gray : 3, bold_value);
            const int title_width = right - value_width - 24 - 36;
            if (description.empty() || height < 96) text(title, 36, top_for_middle(ui, 26, y + height / 2), 26, title_width, gray);
            else {
                text(title, 36, y + height / 2 - 38, 26, title_width, gray);
                text(description, 36, y + height / 2 + 6, 20, title_width, disabled ? 5 : 3);
            }
            if (bottom_rule) dotted_rule(36, 647, y + height - 2);
            if (id && !disabled) hits.push_back({24, y, 636, height, id});
            group_row(y, height);
            return;
        }
        const auto shown = !id || !opens || disabled ? value : value.empty() ? "›" : value + " ›";
        const int value_width = std::min(text_width(shown, 24), 400);
        const int title_width = 612 - value_width - 16;
        const std::uint8_t gray = disabled ? 5 : 1;
        if (description.empty()) {
            if (text_width(title, 28) > title_width && height >= 88) {
                const int text_height = title_lines(title, 36, y, title_width, 28, false, 2, gray, false);
                title_lines(title, 36, y + (height - text_height) / 2, title_width, 28, false, 2, gray);
            } else text(title, 36, top_for_middle(ui, 28, y + height / 2), 28, title_width, gray);
        } else if (wrap_description && text_width(description, 24) > title_width) {
            text(title, 36, y + 1, 28, title_width, gray);
            title_lines(description, 36, top_for_middle(ui, 24, y + 53), title_width, 24, false, 2, disabled ? 5 : 3);
        } else {
            text(title, 36, y + height / 2 - 42, 28, title_width, gray);
            text(description, 36, y + height / 2 + 4, 24, title_width, disabled ? 5 : 3);
        }
        text(shown, 648 - value_width, top_for_middle(ui, 24, y + height / 2), 24, value_width,
             disabled ? gray : value_gray, bold_value);
        if (bottom_rule) canvas.line(36, y + height - 1, 647, y + height - 1, 12, 2);
        if (id && !disabled) hits.push_back({24, y, 636, height, id});
    }
    // Phosphor masks (4-bit alpha) composited onto the white panel.
    void ui_icon(const std::uint8_t* mask, int cx, int cy, std::uint8_t gray = 1, int size = ui_icons::kSize,
                 std::uint8_t background = 15) {
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x) {
                const int offset = y * size + x;
                const int alpha = (mask[offset / 2] >> ((offset % 2) * 4)) & 15;
                if (alpha) canvas.pixel(cx - size / 2 + x, cy - size / 2 + y,
                                        static_cast<std::uint8_t>(background + alpha * (gray - background) / 15));
            }
    }
    /** Fork: Boox-style icon tab bar. Active tab is drawn inverted. */
    // Hit positions keep upstream's tab and toolbar order so touch targets stay where they were.
    static constexpr int kPanelTabIds[] = {Contents, Typography, Sync, Refresh};
    // Picco order: Aa, table of contents, bookmarks, adjustments.
    static constexpr int kPiccoTabIds[] = {Typography, ContentsTab, BookmarksTab, Refresh};
    void icon_tab_bar(int top, int active, const int* ids = kPanelTabIds, int count = 4, int height = 100) {
        const std::uint8_t paper = 15;
        canvas.fill_rect(0, top, 684, height, 15);
        for (int i = 0; i < count; ++i) {
            const int x = i * 684 / count, width = (i + 1) * 684 / count - x;
            const bool on = ids[i] == active;
            const std::uint8_t fill = picco() ? kPiccoSelect : 1;
            if (on) canvas.fill_rect(x, top, width, height, fill);
            else if (i && ids[i - 1] != active)
                for (int y = top + 16; y < top + height - 16; y += 4) canvas.fill_rect(x, y, 2, 2, picco() ? kPiccoRule : 3);
            tool_icon(ids[i], x + width / 2, top + height / 2, on ? select_ink() : 1, on ? fill : paper);
            hits.push_back({x, top, width, height, ids[i]});
        }
        if (picco()) {
            // Picco: one light dotted edge instead of two black rules.
            dotted_rule(0, 683, top, kPiccoRule);
            const int bottom = top + height;
            if (bottom < 1200) dotted_rule(0, 683, bottom - 2, kPiccoRule);
            bar_dots(top, bottom < 1200 ? bottom - 2 : 1216);
            return;
        }
        canvas.line(0, top, 683, top, 1, 2);
        canvas.line(0, top + height - 1, 683, top + height - 1, 1, 2);
    }
    void ring(int cx, int cy, int radius, int weight = 2, std::uint8_t gray = 1) {
        const int outer = radius * radius, inner = (radius - weight) * (radius - weight);
        if (picco()) {
            const int near = weight > radius ? -1 : (radius - weight - 1) * (radius - weight - 1), far = (radius + 1) * (radius + 1);
            for (int y = -radius; y <= radius; ++y)
                for (int x = -radius; x <= radius; ++x) {
                    const int d = x * x + y * y;
                    if (d <= near || d >= far) continue;
                    const float distance = std::sqrt(static_cast<float>(d));
                    blend(cx + x, cy + y, gray, std::min({1.F, radius + .5F - distance, distance - (radius - weight) + .5F}));
                }
            return;
        }
        for (int y = -radius; y <= radius; ++y)
            for (int x = -radius; x <= radius; ++x) {
                const int d = x * x + y * y;
                if (d <= outer && d > inner) canvas.pixel(cx + x, cy + y, gray);
            }
    }
    void dotted_rule(int x0, int x1, int y, std::uint8_t gray = 3) {
        if (picco() && gray == 3) gray = kPiccoRule;
        for (int x = x0; x <= x1; x += 4) canvas.fill_rect(x, y, 2, 2, gray);
    }
    // Top status strip: clock on the left, battery percentage and icon on the right.
    void status_strip() {
        // Fork: Picco sits the strip a little lower, away from the bezel.
        const int top = picco() ? 10 : 4, middle = picco() ? 21 : 15;
        text(reading_footer::clock(std::time(nullptr), settings.timezone_offset_minutes), 28, top, 18, 120, 3);
        if (battery_percent && !battery_charging && !picco()) {
            const auto percent = std::to_string(*battery_percent) + "%";
            text(percent, 600 - text_width(percent, 18), top, 18, 80, 3);
        }
        if (battery_percent || battery_charging) draw_battery_icon(636, middle);
    }
    /** Fork: soften a drawn image's corners (paper-white outside a quarter circle) with a hairline edge. */
    void soften_corners(int x, int y, int w, int h, int r = 8, std::uint8_t edge = 10) {
        for (int row = 0; row < r; ++row) {
            const int dy = r - row;
            int inset = 0;
            while (inset < r && (r - inset) * (r - inset) + dy * dy > r * r) ++inset;
            if (!inset) continue;
            canvas.fill_rect(x, y + row, inset, 1, 15);
            canvas.fill_rect(x + w - inset, y + row, inset, 1, 15);
            canvas.fill_rect(x, y + h - 1 - row, inset, 1, 15);
            canvas.fill_rect(x + w - inset, y + h - 1 - row, inset, 1, 15);
        }
        rounded_rect(x, y, w, h, r, 1, edge, false);
    }
    void outline(int x, int y, int w, int h, int weight = 2, std::uint8_t gray = 1) {
        canvas.fill_rect(x, y, w, weight, gray);
        canvas.fill_rect(x, y + h - weight, w, weight, gray);
        canvas.fill_rect(x, y, weight, h, gray);
        canvas.fill_rect(x + w - weight, y, weight, h, gray);
    }
    void button_label(const std::string& title, int x, int y, int width, int height, int size,
                      std::uint8_t gray, bool bold = false) {
        if (text_width(title, size) > width - 24) {
            const int text_height = title_lines(title, x + 12, y, width - 24, size, bold, 2, gray, false);
            if (text_height <= height - 12) {
                title_lines(title, x + 12, y + (height - text_height) / 2, width - 24, size, bold, 2, gray, true, true);
                return;
            }
            const int line_pitch = size + 8;
            if (height >= size + line_pitch + 8) {
                const int first_middle = y + (height - line_pitch) / 2;
                title_lines(title, x + 12, top_for_middle(ui, size, first_middle, bold), width - 24, size, bold, 2,
                            gray, true, true);
                return;
            }
        }
        center(title, x, top_for_middle(ui, size, y + height / 2), width, size, gray, bold);
    }
    /** Fork: rounded rectangle, outlined (weight) or filled. Straight edges are solid ink; corners are smoothed like
     *  the letters, so the stroke keeps one even width without steps. */
    void rounded_rect(int x, int y, int w, int h, int r, int weight, std::uint8_t gray, bool filled) {
        r = std::max(0, std::min({r, w / 2, h / 2}));
        const float inner = static_cast<float>(r - weight);
        const int far = (2 * r + 1) * (2 * r + 1), near = std::max(0, 2 * (r - weight) - 1) * std::max(0, 2 * (r - weight) - 1);
        for (int row = 0; row < h; ++row) {
            const bool top = row < r, bottom = row >= h - r;
            if (!top && !bottom) {
                if (filled || row < weight || row >= h - weight) canvas.fill_rect(x, y + row, w, 1, gray);
                else { canvas.fill_rect(x, y + row, weight, 1, gray); canvas.fill_rect(x + w - weight, y + row, weight, 1, gray); }
                continue;
            }
            // Pixel centres measured from the corner circle centre, in half pixels for symmetry.
            const int cy2 = top ? 2 * (r - row) - 1 : 2 * (row - (h - r)) + 1;
            for (int col = 0; col < r; ++col) {
                const int cx2 = 2 * (r - col) - 1;
                const int d = cx2 * cx2 + cy2 * cy2;
                if (d >= far || (!filled && d <= near)) continue;
                const float distance = std::sqrt(static_cast<float>(d)) / 2;
                const float cover = std::min(r + .5F - distance, filled ? 1.F : distance - inner + .5F);
                blend(x + col, y + row, gray, cover);
                blend(x + w - 1 - col, y + row, gray, cover);
            }
            const bool full_row = filled || row < weight || row >= h - weight;
            if (full_row) canvas.fill_rect(x + r, y + row, w - 2 * r, 1, gray);
        }
    }
    void button(int id, const std::string &title, int x, int y, int w, int h = 88,
                bool selected = false, int size = 28, bool bold = false, bool on_bar = false) {
        if (picco()) {
            // Drawn 6 px inside the touch area so neighbouring buttons keep a clear gap.
            constexpr int inset = 6;
            const int dw = w - 2 * inset, dh = h - 2 * inset;
            if (on_bar) rounded_rect(x + inset - 3, y + inset - 3, dw + 6, dh + 6, dh / 2 + 3, 0, 15, true);  // The dots run up to the pill.
            else canvas.fill_rect(x, y, w, h, 15);
            rounded_rect(x + inset, y + inset, dw, dh, dh / 2, 2, selected ? kPiccoSelect : kPiccoEdge, selected);
            button_label(title, x + inset, y + inset, dw, dh, std::min(size, 27), selected ? select_ink() : 1, bold || selected);
            hits.push_back({x, y, w, h, id});
            return;
        }
        if (selected)
            canvas.fill_rect(x, y, w, h, 1);
        else
            outline(x, y, w, h);
        button_label(title, x, y, w, h, size, selected ? 15 : 1, bold);
        hits.push_back({x, y, w, h, id});
    }
    void header(const std::string &title, int back = Back, const std::string &parent = {}, int right_edge = 660,
                graphics::Font* title_font = nullptr, graphics::Font* parent_font = nullptr, bool wrap_parent = false) {
        canvas.fill_rect(0, 0, 684, 104, 15);
        picco_rows.clear();
        header_view = view;
        status_strip();
        (void)parent_font; (void)wrap_parent;
        int left = 28;
        const bool to_library = parent.empty() || parent == tr("书库");
        if (back) {
            // Round back button: a house when it leads to the library, a caret otherwise. Fork: when the
            // on-screen home button is hidden, a caret back button stays so no screen is a dead end.
            // Picco: smaller ring set lower and further in, clear of the clock above and the bezel.
            const int cx = picco() ? 72 : 64, cy = picco() ? 66 : 62, radius = picco() ? 26 : 30;
            ring(cx, cy, radius, 2, picco() ? 3 : 1);
            if (to_library && screen_home_visible()) ui_icon(ui_icons::kHome, cx, cy, 1);
            else ui_icon(dictionary_icons::kPreviousPage, cx, cy, 1, dictionary_icons::kSize);
            left = 112;
            hits.push_back({0, 0, left, 104, back});
        }
        auto& font = title_font ? *title_font : ui;
        const int width = text_width(font, title, 34);
        const bool centered = right_edge >= 660 && width <= 684 - 2 * 112;
        const int x = centered ? (684 - width) / 2 : left;
        text(font, title, x, top_for_middle(font, 34, picco() ? 66 : 62, true), 34, right_edge - x, 1, true);
    }
    void disabled_button(const std::string &label, int x, int y, int w, int h = 88, int size = 28) {
        button_label(label, x, y, w, h, size, 5);
    }
    void danger_button(int id, const std::string &label, int x, int y, int w, int h = 96) {
        if (picco()) { button(id, label, x, y, w, h); return; }
        outline(x, y, w, h);
        button_label(label, x, y, w, h, 28, 1);
        hits.push_back({x, y, w, h, id});
    }
    const std::string &current_notice() const {
        return view == View::Library && !cover_notice.empty() ? cover_notice : message;
    }
    const std::string &notice() {
        notice_shown = notice_shown || !current_notice().empty();
        return current_notice();
    }
    static constexpr int footer_zone = 1120;
    void footer_bar(const std::string &hint, std::size_t index = 0, std::size_t total = 1) {
        if (total > 1) {
            footer_bar(index ? tr("‹ 上一屏") : "",
                       hint.empty() ? std::to_string(index + 1) + " / " + std::to_string(total) : hint,
                       index + 1 < total ? tr("下一屏 ›") : "", !hint.empty());
            return;
        }
        constexpr int width = 684, height = 96, size = 24;
        canvas.fill_rect(0, footer_zone, width, height, 15);
        if (hint.empty()) return;
        canvas.line(0, footer_zone, width - 1, footer_zone, 1, 2);
        if (text_width(hint, size) <= 612) text(hint, 36, footer_zone + 34, size, 612);
        else {
            const int text_height = title_lines(hint, 36, 0, 612, size, false, 2, 1, false);
            title_lines(hint, 36, footer_zone + (height - text_height) / 2, 612, size);
        }
    }
    void footer_bar(const std::string &previous, const std::string &middle, const std::string &next, bool center_hint = false) {
        constexpr int width = 684, height = 96, side_width = 205, next_left = width - side_width, size = 24;
        canvas.fill_rect(0, footer_zone, width, height, 15);
        if (picco()) dotted_rule(36, width - 37, footer_zone);
        else canvas.line(0, footer_zone, width - 1, footer_zone, 1, 2);
        const bool library = view == View::Library;
        const int text_top = library || view == View::Statistics
            ? top_for_middle(ui, size, footer_zone + height / 2) : footer_zone + 34;
        // Pager: caret icons for the standard previous/next screen labels, text for anything else.
        const bool previous_caret = previous == tr("‹ 上一屏"), next_caret = next == tr("下一屏 ›");
        if ((!previous_caret || !next_caret) && !picco())
            for (int x : {side_width, next_left}) canvas.line(x, footer_zone, x, footer_zone + height - 1, 1, 2);
        if (!previous.empty()) {
            if (previous_caret) ui_icon(ui_icons::kCaretUp, 72, footer_zone + height / 2, 1);
            else if (library) center(previous, 0, text_top, side_width, size);
            else text(previous, 36, text_top, size, 160);
            hits.push_back({0, footer_zone, side_width, height, Prev});
        }
        if (!next.empty()) {
            if (next_caret) ui_icon(ui_icons::kCaretDown, 612, footer_zone + height / 2, 1);
            else if (library) center(next, next_left, text_top, side_width, size);
            else text(next, 648 - std::min(text_width(next, size), 160), text_top, size, 160);
            hits.push_back({next_left, footer_zone, side_width, height, Next});
        }
        if (center_hint && view == View::TimezoneSettings) {
            constexpr int middle_width = next_left - side_width - 16;
            const int text_height = title_lines(middle, side_width + 8, 0, middle_width, size, false, 3, 1, false);
            title_lines(middle, side_width + 8, footer_zone + (height - text_height) / 2, middle_width, size,
                        false, 3, 1, true, true);
        } else if (center_hint) center(middle, side_width + 8, text_top, next_left - side_width - 16, size);
        else center(middle, side_width, text_top, next_left - side_width, size, 3);
    }
    int title_lines(const std::string &value, int x, int y, int width, int size, bool bold = false, int max_rows = 2,
                    std::uint8_t gray = 1, bool draw = true, bool centered = false);
    int title_lines(graphics::Font& font, const std::string &value, int x, int y, int width, int size,
                    bool bold = false, int max_rows = 2, std::uint8_t gray = 1, bool draw = true, bool centered = false);
    bool typography_changed() const {
        const auto &applied = edit_snapshot.config.settings;
        return reset_overrides || draft.original_epub != applied.original_epub || draft.txt_reflow != applied.txt_reflow ||
            draft.original_weight_adjustment != applied.original_weight_adjustment || draft.justify != applied.justify ||
            draft.fullscreen_reading != applied.fullscreen_reading || draft.page_notes != applied.page_notes || draft.book_opening != applied.book_opening || draft.page_number != applied.page_number || draft.heading_font != applied.heading_font || draft.font != applied.font || draft.font_weight != applied.font_weight || draft.font_size_px != applied.font_size_px ||
            draft.line_height != applied.line_height || draft.margin_x_px != applied.margin_x_px ||
            draft.margin_top_px != applied.margin_top_px || draft.margin_bottom_px != applied.margin_bottom_px ||
            draft.paragraph_gap_lines != applied.paragraph_gap_lines || draft.indent_chars != applied.indent_chars;
    }
    /** Fork: chapter text as the page shows it, without the footnote signs it hides. */
    std::u32string shown_text(std::size_t begin, std::size_t end) const {
        std::u32string text;
        for (const auto& range : chapter.notes.hidden) {
            if (range.second <= begin) continue;
            if (range.first >= end) break;
            if (range.first > begin) text.append(chapter.text, begin, range.first - begin);
            begin = range.second;
        }
        if (begin < end) text.append(chapter.text, begin, end - begin);
        return text;
    }
    std::string chapter_label() const {
        if (txt_name(book_path) && document.metadata().txt_headings.empty()) return tr("正文");
        if (!document.metadata().txt_headings.empty()) {
            const auto current = current_toc();
            return current < document.toc().size() ?
                reading_footer::chapter_label(document.toc()[current].label, current) : tr("正文");
        }
        // Fork: a file can hold several chapters; name the one on this page, not the first one in the file.
        const auto& toc = document.toc();
        if (auto current = current_toc(); current < toc.size()) {
            for (auto i = current; i-- > 0 && toc[i].resource == chapter.resource;)
                if (toc[i].depth < toc[current].depth && !toc[i].label.empty()) current = i;
            if (toc[current].resource == chapter.resource && !toc[current].label.empty())
                return reading_footer::chapter_label(toc[current].label, chapter_index);
        }
        for (const auto &item : document.toc())
            if (item.resource == chapter.resource && !item.label.empty()) return reading_footer::chapter_label(item.label, chapter_index);
        return trf("第 {chapter} 章", {{"chapter", std::to_string(chapter_index + 1)}});
    }
    std::uint32_t total_pages() const {
        std::size_t total = 0;
        for (const auto &item : chapter_pages)
            for (const auto &starts : item) total += starts.size();
        return static_cast<std::uint32_t>(total);
    }
    std::uint32_t current_page() const {
        return current_page(page.start);
    }
    std::uint32_t current_page(std::size_t start) const {
        return counted_page(chapter_index, chapter.part, start);
    }
    std::uint32_t counted_page(std::size_t index, std::uint32_t in_part, std::size_t start) const {
        const auto &spine = document.spine();
        if (!pages_complete || index >= spine.size() || !spine[index].linear) return 0;
        const auto &parts = chapter_pages[index];
        if (in_part >= parts.size() || parts[in_part].empty()) return 0;
        std::size_t before = 0;
        for (std::size_t i = 0; i < index; ++i)
            for (const auto &starts : chapter_pages[i]) before += starts.size();
        for (std::uint32_t part = 0; part < in_part; ++part) before += parts[part].size();
        const auto &starts = parts[in_part];
        const auto within = std::upper_bound(starts.begin(), starts.end(), static_cast<std::uint32_t>(start)) - starts.begin();
        return static_cast<std::uint32_t>(before + std::max<std::ptrdiff_t>(1, within));
    }
    struct Folio {
        std::uint32_t page = 0, total = 0;
        bool exact = false, exact_total = false;
        std::string page_text() const { return (exact ? "" : "~") + std::to_string(page); }
        std::string total_text() const { return (exact_total ? "" : "~") + std::to_string(total); }
    };
    /** Fork: the page number before the whole book is counted. Chapters not counted yet are estimated from their size. */
    Folio folio() const;
    std::pair<std::uint64_t, std::uint64_t> estimated_position(std::size_t end) const {
        return estimated_position(chapter_index, loaded_part(end));
    }
    sync::PartPosition loaded_part(std::size_t offset) const {
        return {chapter.part, static_cast<std::uint32_t>(offset), static_cast<std::uint32_t>(chapter.text.size()),
                chapter.last_part};
    }
    std::pair<std::uint64_t, std::uint64_t> estimated_position(std::size_t index, const sync::PartPosition &at) const;
    double estimated_fraction(std::size_t end) const {
        const auto [read, total] = estimated_position(end);
        return total ? static_cast<double>(read) / total : 0;
    }
    int book_percent_value(std::size_t start, std::size_t end) const {
        return book_percent_value(chapter_index, loaded_part(end), start);
    }
    int book_percent_value(std::size_t index, const sync::PartPosition &at, std::size_t start) const {
        if (const auto current = counted_page(index, at.part, start))
            return static_cast<int>(static_cast<std::uint64_t>(current) * 100 / total_pages());
        const auto [read, total] = estimated_position(index, at);
        return total ? static_cast<int>(read * 100 / total) : 0;
    }
    std::string book_percent(std::size_t start, std::size_t end) const {
        return std::to_string(book_percent_value(start, end)) + "%";
    }
    std::string book_percent() const {
        return book_percent(page.start, page.end);
    }
    std::string confirmed_book_position() const {
        const auto end = session.visible_record() ? confirmed_page_end : loaded_part(offset);
        const auto percent = std::to_string(book_percent_value(chapter_index, end, offset)) + "%";
        if (const auto current = counted_page(chapter_index, end.part, offset))
            return std::to_string(current) + " / " + std::to_string(total_pages()) + " · " + percent;
        if (pages_complete) return trf("共 {count} 页 · {percent}", {{"count", std::to_string(total_pages())}, {"percent", percent}});
        return percent;
    }
    std::string footer_position_text() const {
        switch (footer_position) {
        case reading_footer::Position::Hidden:
            return {};
        case reading_footer::Position::Chapters:
            if (!document.metadata().txt_headings.empty()) {
                const auto current = current_toc();
                const auto total = std::to_string(document.toc().size());
                return current < document.toc().size() ?
                    trf("第 {chapter} 章 / 共 {total} 章", {{"chapter", std::to_string(current + 1)}, {"total", total}}) : trf("正文 · 共 {total} 章", {{"total", total}});
            }
            return trf("第 {chapter} 章 / 共 {total} 章", {{"chapter", std::to_string(chapter_index + 1)}, {"total", std::to_string(document.spine().size())}});
        case reading_footer::Position::ChapterName:
            return chapter_label();
        case reading_footer::Position::Percent:
            if (const auto current = current_page())
                return reading_footer::percent(static_cast<double>(current) / total_pages());
            return reading_footer::percent(estimated_fraction(page.end), pages_complete);
        case reading_footer::Position::Pages:
            if (const auto current = current_page())
                return std::to_string(current) + " / " + std::to_string(total_pages());
            if (pages_complete) return trf("共 {count} 页", {{"count", std::to_string(total_pages())}});
            if (picco())
                if (const auto at = folio(); at.page) return at.page_text() + " / " + at.total_text();
            if (pages_failed) return tr("页数未知");
            return counting_blocked == chapter_index ? tr("等待统计页数") : tr("正在统计页数");
        }
        return {};
    }
    bool needs_confirmation(const sync::Config& config) const {
        return unconfirmed_upload && unconfirmed_upload->record.book_id == document.metadata().book_id &&
               same_account(config, uncertain_config);
    }
    std::string sync_badge() const {
        if (txt_name(book_path)) return tr("仅本地");
        if (session.needs_save()) return tr("尚未保存");
        if (active_network) return tr("同步中");
        if (!badge_configured) return tr("未配置");
        const auto& config = badge_config;
        if (needs_confirmation(config)) return tr("同步未完成");
        if (acknowledged_record && session.saved_record() && *acknowledged_record == *session.saved_record() && same_account(config, acknowledged_config))
            return tr("已同步");
        return tr("待上传");
    }
    void reading_header(bool panel = false);
    static constexpr int bookmark_cell_left = 584;
    static constexpr int panel_strip = 56;
    static constexpr int typography_card_height = 88, typography_card_pitch = 100;
    static constexpr int typography_actions_top = 1128, typography_action_height = 72;
    static constexpr int panel_card_left = 24, panel_card_right = 348, panel_card_width = 312;
    int typography_card_rows() const { return txt_name(book_path) || !draft.original_epub ? 4 : 3; }
    int typography_cards_top() const {
        const int last_row_top = txt_name(book_path) || !draft.original_epub ? 1024 : 980;
        return last_row_top - (typography_card_rows() - 1) * typography_card_pitch;
    }
    int typography_style_top() const { return typography_cards_top() - 16 - 72; }
    int typography_tabs_top() const {
        return typography_style_top() - 16 - 100;
    }
    int typography_strip_top() const { return typography_tabs_top() - panel_strip; }
    /** Fork: a tap on the page above an open sheet closes the sheet. The reading header keeps its own buttons. */
    void close_outside(int top) {
        const int from = view == View::Typography ? 0 : 104;
        hits.push_back({0, from, 684, top - from, Back});
    }
    void tabs(int top, int active) {
        canvas.fill_rect(0, top - panel_strip, 684, panel_strip, 15);
        if (picco()) canvas.line(0, top - panel_strip, 683, top - panel_strip, kPiccoRule, 2);  // Fork: soft sheet edge.
        else canvas.line(0, top - panel_strip, 683, top - panel_strip, 1, 3);
        // Collapse handle: a caret centred in the strip.
        // Fork: the typography strip carries words instead, and draws its own screen after them.
        if (!picco() || active != Typography) {
            ui_icon(ui_icons::kCaretDown, 342, top - panel_strip / 2, 3, ui_icons::kSize, picco() ? kPiccoBar : 15);
            bar_dots(top - panel_strip + 1, top);
        }
        hits.push_back({0, top - panel_strip, 684, panel_strip, Back});
        if (picco()) {
            close_outside(top - panel_strip);
            if (active == Contents) active = contents_bookmarks ? BookmarksTab : ContentsTab;
            icon_tab_bar(top, active, kPiccoTabIds, 4);
        } else icon_tab_bar(top, active);
    }
    void tool_icon(int id, int cx, int cy, std::uint8_t gray = 1, std::uint8_t background = 15);
    void note(const std::string &value, int y = 1020) {
        text(value, 36, y, 24, 612, 3);
    }
    void force_refresh() {
        if (view == View::TimezoneSettings) draw_timezone_settings();
        else if (view == View::LanguageTimezoneSettings) draw_language_timezone_settings();
        const auto &visible = session.visible_record();
        display.present({{"ui", 0, 0, ++ui_sequence}, visible ? visible->anchor : Anchor{},
                         FramePurpose::ManualRefresh, RefreshIntent::FullClean});
    }
    void overlay(bool full = false) {
        if (quick_panel && !quick_panel_drawing) {
            // Fork: the screen behind the quick panel changed; keep it as the new background and redraw the panel.
            if (!quick_panel_allowed()) drop_quick_panel();
            else {
                draw_row_groups();
                quick_return_canvas = canvas;
                quick_return_hits = hits;
                draw_quick_panel();
                return;
            }
        }
        draw_row_groups();
        display.present({{"ui", 0, 0, ++ui_sequence},
                         {},
                         FramePurpose::Overlay,
                         full ? RefreshIntent::FullClean : RefreshIntent::Content});
    }
    void defer(const std::string &status, std::function<void()> work) {
        if (display.busy())
            return;
        if (view == View::Reading) {
            canvas.fill_rect(0, footer_top, 684, 88, 15);
            text(status, 36, 1156, 24, 612, 3);
        } else footer_bar(status);
        deferred = std::move(work);
        overlay();
    }
    int page_bookmark_height() const { return settings.fullscreen_reading ? std::min(fullscreen_margin_y_px, settings.margin_top_px) - 2 : 44; }
    int reading_touch_bottom() const { return settings.fullscreen_reading ? 1216 : footer_top; }
    int reading_status_top() const { return settings.fullscreen_reading ? fullscreen_status_top(settings) : footer_top; }
    static int fullscreen_status_top(const ReaderSettings& cfg) { return fullscreen_notice_top - (cfg.page_number ? fullscreen_number_px : 0); }
    static int reading_top(const ReaderSettings& cfg) { return cfg.fullscreen_reading ? cfg.margin_top_px : 64 + std::max(0, cfg.margin_top_px - fullscreen_margin_y_px); }
    /** Fork: a wider bottom margin lifts the text; the page number and the status line stay at the edge. */
    static int reading_bottom(const ReaderSettings& cfg) {
        return (cfg.fullscreen_reading ? fullscreen_status_top(cfg) - 2 : footer_top) - std::max(0, cfg.margin_bottom_px - fullscreen_margin_y_px);
    }
    graphics::LayoutSpec reading_layout(const ReaderSettings& cfg, bool return_bar = false) {
        auto spec = layout(cfg, return_bar ? std::max(144, reading_top(cfg)) : reading_top(cfg), reading_bottom(cfg));
        spec.bleed_to_screen_top = cfg.fullscreen_reading && !return_bar;
        spec.hanging_punctuation = true;  // Fork (B3): drawing only, page breaks are unchanged.
        spec.opening_drop = spec.height / 5;  // Fork (B1): fixed here, so notes that shorten a page do not move its title.
        const auto heading = heading_font_path(cfg);
        set_heading_font(heading);
        if (author_fonts.heading_key != heading && !author_fonts_released) refresh_heading_face(author_fonts);
        if (typography_preview && typography_preview->fonts.heading_key != heading) refresh_heading_face(typography_preview->fonts);
        spec.heading_font = heading;
        return spec;
    }
    std::string heading_font_path(const ReaderSettings& cfg) const {
        if (txt_name(book_path)) return {};
        if (cfg.heading_font.empty()) return cfg.book_opening && !cfg.original_epub ? std::string(kBuiltinTitleFont) : std::string{};
        if (cfg.heading_font == "builtin") return kBuiltinHeadingFont;
        return root + "/" + cfg.heading_font;
    }
    graphics::LayoutSpec layout(const ReaderSettings &cfg, int top, int bottom) {
        graphics::LayoutSpec spec;
        spec.left = cfg.margin_x_px;
        spec.top = top;
        spec.width = 684 - 2 * spec.left;
        spec.height = bottom - top;
        spec.font_px = cfg.font_size_px;
        spec.original_epub = cfg.original_epub && !txt_name(book_path);
        spec.original_weight_adjustment = spec.original_epub ? cfg.original_weight_adjustment : 0;
        spec.justify = !spec.original_epub && cfg.justify;
        spec.limit_english_justification = spec.justify;
        spec.txt_reflow = cfg.txt_reflow && txt_name(book_path);
        spec.page_notes = cfg.page_notes && !txt_name(book_path);
        spec.book_opening = cfg.book_opening && !spec.original_epub && !txt_name(book_path);
        body.set_pixel_size(spec.font_px);
        spec.indent_chars = cfg.indent_chars;
        spec.paragraph_gap = static_cast<int>(
            std::lround(cfg.paragraph_gap_lines * cfg.font_size_px * cfg.line_height));
        spec.line_height = std::max(static_cast<int>(std::lround(cfg.line_height * spec.font_px)),
                                    body.metrics().ascender + body.metrics().descender);
        return spec;
    }
    void load_fonts(const ReaderSettings *preview = nullptr);
    /** Fork: writes the bundled reading font to the card; false for any other path or on a write error. */
    void load_library_font(const std::string& path);
    graphics::Font& library_text_font() {
        auto& font = library_uses_body ? body : library_font;
        return font.valid() ? font : ui;
    }
    /** Fork: once per card, the bundled Vollkorn becomes the default reading font. Books with a font of their own keep it. */
    void adopt_bundled_font_default() {
        if (settings.bundled_font_adopted || !card_available || !picco()) return;
        const auto snapshot = store.settings_snapshot();
        auto values = snapshot.global_settings;
        values.font = kBundledReadingFont;
        values.bundled_font_adopted = true;
        std::string detail;
        if (snapshot.config.diagnostics.empty() && store.apply_settings(snapshot, values, false, detail) == StoreStatus::Ok) settings = values;
    }
    void scan_fonts() {
        fonts.clear();
        DIR *dir = opendir((root + "/Fonts").c_str());
        if (dir) {
            for (int visited = 0; visited < 2048 && fonts.size() < kMaxScannedFonts; ++visited) {
                const auto *item = readdir(dir);
                if (!item) break;
                const std::string name = item->d_name;
                if (name.size() <= 4 || name.front() == '.') continue;
                auto extension = name.substr(name.size() - 4);
                for (auto &c : extension) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
                if (extension == ".ttf" || extension == ".otf") fonts.push_back("Fonts/" + name);
            }
            closedir(dir);
        }
        if (picco() && std::find(fonts.begin(), fonts.end(), kBundledReadingFont) == fonts.end()) fonts.push_back(kBundledReadingFont);
        std::sort(fonts.begin(), fonts.end());
        if (std::find(fonts.begin(), fonts.end(), settings.font) == fonts.end())
            fonts.push_back(settings.font);
    }
    bool initialize() {
        const bool first_boot = store.needs_onboarding();
        last_clock_sync_at = store.last_clock_sync();
        refresh_badge_config();
        if (!ui.open_fallback()) return false;
        const auto configuration = store.load_settings();
        settings = configuration.settings;
        open_ui_font();
        if (configuration.diagnostics.empty()) adopt_bundled_font_default();  // after open_ui_font(): picco() reads its result
        if (!configuration.diagnostics.empty()) settings.statistics.enabled = false;
        adopt_statistics_options(settings.statistics);
        library_grid = settings.library_view == "grid";
        library_sort = settings.library_sort;
        std::string detail;
        const auto recent = store.load_last_book(detail);
        if (recent) {
            last_book = *recent;
            last_recorded = *recent;
        }
        scan_fonts();
        load_fonts();
        if (card_available) {
            adopt_library_listing(scan_library_directory(store, root, settings, folder, last_book), settings);
            for (const auto* directory : {"Fonts", "LockScreens", "Dictionaries"}) {
                int error_number = 0;
                store.create_top_level_directory(directory, error_number);
            }
        }
        draw_library();
        update_boot();
        if (first_boot && view == View::Library) start_onboarding(false);
        overlay(true);
        return true;
    }
    enum class LibraryScanMode { Reload, Navigate, ReuseEntries, ReturnFromReading };
    void scan_library(LibraryScanMode mode = LibraryScanMode::Reload);
    void adopt_library_listing(LibraryListing listing, const ReaderSettings& options);
    bool library_work_allowed() const {
        return view == View::Library && card_available && !usb_prepared && !portal_live &&
               !statistics_serial_transfer && !sleep_destination_captured;
    }
    bool poll_library_scan(bool input_pending);
    static constexpr int library_list_row_height = 110;
    bool library_resume() const { return (folder.empty() || folder_root) && (has_book() || !last_book.empty()); }
    std::size_t library_page_size() const { return library_grid || library_resume() ? 6 : 8; }
    std::size_t library_begin() const { return library_page * library_page_size(); }
    std::size_t library_pages() const {
        const auto size = library_page_size();
        return library_listing.entries.empty() ? 1 : 1 + (library_listing.entries.size() - 1) / size;
    }
    std::string recent_date(std::int64_t utc) const {
        const auto now = static_cast<std::int64_t>(std::time(nullptr));
        if (now < provision::clock_floor || utc < provision::clock_floor || utc > now) return "";
        const auto today = clock_time::local_day(now, settings.timezone_offset_minutes);
        const auto date = clock_time::local_day(utc, settings.timezone_offset_minutes);
        if (!today || !date) return "";
        const auto days = *today - *date;
        if (days == 0) return tr("今天");
        if (days == 1) return tr("昨天");
        if (days < 30) return trf("{count} 天前", {{"count", std::to_string(days)}});
        return clock_panel::local_date(utc, settings.timezone_offset_minutes);
    }
    std::string entry_title(const Entry &entry) {
        if (!entry.directory && picco()) return book_label(entry.path);
        return entry.directory ? entry.name : entry.name.substr(0, entry.name.size() - (txt_name(entry.name) ? 4 : 5));
    }
    // Fork: lists show the title written inside the book; the file name stands in until it has been read.
    std::shared_ptr<const app_detail::BookTitles> book_titles;
    std::set<std::string> titles_tried;       // Read (or given up) since the card was mounted.
    std::set<std::string> titles_outdated;    // Books replaced by another file of the same name.
    void note_outdated_titles(const ContentJob& job);
    std::vector<std::string> untitled_drawn;  // Drawn by file name on this screen because the title is not known yet.
    const app_detail::BookTitles& titles() {
        static const app_detail::BookTitles none;
        if (!book_titles && card_available) book_titles = app_detail::BookTitles::load(store);
        return book_titles ? *book_titles : none;
    }
    void forget_titles() { book_titles.reset(); titles_tried.clear(); titles_outdated.clear(); untitled_drawn.clear(); }
    std::string book_label(const std::string& path) {
        auto name = basename(path);
        const auto dot = name.rfind('.');
        if (dot != std::string::npos && dot) name.resize(dot);
        if (!picco() || txt_name(path)) return name;
        if (async_content && titles_outdated.count(path)) untitled_drawn.push_back(path);
        if (const auto title = titles().title(path); !title.empty()) {
            auto& face = library_text_font();
            const auto scalars = decode_utf8(title);
            // A title in a script this font lacks would be a row of boxes.
            const bool drawable = std::all_of(scalars.begin(), scalars.end(), [&](auto scalar) { return face.contains(scalar); });
            return drawable ? std::string(title) : name;
        }
        if (!titles().contains(path)) {
            if (async_content) untitled_drawn.push_back(path);
            else if (book_titles) {
                app_detail::BookTitleWork work{book_titles, {path}, true, {}, 0};
                work.run(root, {});
                if (work.titles) { book_titles = work.titles; return book_label(path); }
            }
        }
        return name;
    }
    /** The open book, or the last one read. */
    std::string current_book_label() {
        const auto& path = has_book() ? book_path : last_book;
        if (!picco()) return has_book() ? document.metadata().title : basename(path);
        if (has_book() && titles().title(path).empty()) return document.metadata().title;
        return book_label(path);
    }
    bool schedule_title_work(bool on_screen);
    bool titles_redraw = false;  // New titles wait for the redraw that brings the covers.
    bool titles_due() const {
        return async_content && library_work_allowed() && std::any_of(untitled_drawn.begin(), untitled_drawn.end(),
            [&](const auto& path) { return !titles_tried.count(path); });
    }
    bool adopt_titles(ContentJob& job);
    struct PendingPosition {
        std::string name, bytes, book_id;
        Anchor anchor;
    };
    std::optional<PendingPosition> pending_position;
    void remember_position() {
        if (!has_book() || !card_available || !session.visible_record() || page.end <= page.start) return;
        const auto name = FileStore::position_cache_name(book_path);
        auto bytes = store.encode_cached_position(book_path, *session.visible_record(), chapter_label(), book_percent(), settings.language);
        if (bytes.empty()) return;
        if (session.needs_save()) {
            pending_position = PendingPosition{name, std::move(bytes), document.metadata().book_id, session.visible_record()->anchor};
            return;
        }
        pending_position.reset();
        store.save_cache(name, bytes);
    }
    void describe(Entry &entry);
    bool cached_cover(const CoverEntry &entry, std::vector<std::uint8_t> &pixels) {
        std::string cached;
        if (store.load_cache(entry.name, entry.header.size() + entry.bytes, cached) != StoreStatus::Ok ||
            cached.compare(0, entry.header.size(), entry.header) != 0 ||
            cached.size() != entry.header.size() + entry.bytes)
            return false;
        pixels.assign(cached.begin() + static_cast<std::ptrdiff_t>(entry.header.size()), cached.end());
        return true;
    }
    std::optional<std::vector<std::uint8_t>> decode_cover(const std::string &relative, const CoverEntry &entry,
                                           int width, int height, bool crop) {
        std::vector<std::uint8_t> encoded;
        std::string detail;
        ContentFailureKind failure_kind;
        if (!EpubDocument::read_cover(root + "/" + relative, encoded, detail, {}, &failure_kind)) {
            if (content_failure_is_permanent(failure_kind)) return std::vector<std::uint8_t>{};
            return std::nullopt;
        }
        graphics::Canvas thumbnail(width, height);
        if (!graphics::render_image(thumbnail, encoded, 0, 0, width, height, detail, crop, {}, &failure_kind)) {
            if (content_failure_is_permanent(failure_kind)) return std::vector<std::uint8_t>{};
            return std::nullopt;
        }
        store.save_cache(entry.name, entry.header, {},
                         {reinterpret_cast<const char*>(thumbnail.data()), thumbnail.pixels().size()});
        return thumbnail.pixels();
    }
    std::vector<std::uint8_t> cover_pixels(const std::string &relative, const struct stat &info,
                                           int width, int height, bool crop) {
        const auto entry = cover_entry(relative, info, width, height, crop);
        std::vector<std::uint8_t> pixels;
        return cached_cover(entry, pixels) ? pixels : decode_cover(relative, entry, width, height, crop).value_or(std::vector<std::uint8_t>{});
    }
    void blit(const std::vector<std::uint8_t> &pixels, int x, int y, int width, int height) {
        const int stride = (width + 1) / 2;
        for (int row = 0; row < height; ++row)
            for (int column = 0; column < width; ++column) {
                const auto packed = pixels[row * stride + column / 2];
                canvas.pixel(x + column, y + row, column % 2 ? packed >> 4 : packed & 15);
            }
    }
    static constexpr int kRowCoverWidth = 59, kRowCoverHeight = 80;
    static constexpr int kContinueCoverWidth = 96, kContinueCoverHeight = 128;
    void blit_reduced(const std::vector<std::uint8_t> &pixels, int source_width, int source_height,
                      int x, int y, int width, int height) {
        const int stride = (source_width + 1) / 2;
        for (int row = 0; row < height; ++row) {
            const int top = row * source_height / height, bottom = std::max(top + 1, (row + 1) * source_height / height);
            for (int column = 0; column < width; ++column) {
                const int left = column * source_width / width, right = std::max(left + 1, (column + 1) * source_width / width);
                int sum = 0;
                for (int v = top; v < bottom; ++v)
                    for (int u = left; u < right; ++u) {
                        const auto packed = pixels[v * stride + u / 2];
                        sum += u % 2 ? packed >> 4 : packed & 15;
                    }
                canvas.pixel(x + column, y + row, static_cast<std::uint8_t>(sum / ((bottom - top) * (right - left))));
            }
        }
    }
    enum class Cover { Drawn, None, Undecoded };
    Cover draw_cover(const Entry &entry, int x, int y, bool decode,
                     int width = kLibraryCoverWidth, int height = kLibraryCoverHeight);
    std::string library_location() const {
        return library_home_root.empty() ? tr("已设置的书库目录") : " " + library_home_root + "/";
    }
    std::string direct_copy_hint() {
        auto path = library_home_root;
        bool cut = false;
        const auto line = [&] { return tr("拷到卡上 ") + std::string(cut ? "…/" : "") + path + tr("/，插回后重启设备"); };
        for (auto slash = path.find('/'); text_width(line(), 22) > 554 && slash != std::string::npos; slash = path.find('/')) {
            path.erase(0, slash + 1);
            cut = true;
        }
        return path.empty() || text_width(line(), 22) > 554 ? tr("拷到卡上已设置的书库目录，插回后重启设备") : line();
    }
    static constexpr int kSectionGap = 56;
    void draw_first_use() {
        text(tr("书库里还没有书"), 36, 160, 40, 612, 1, true);
        text(tr("选一种方式放入 EPUB 或 TXT"), 36, 222, 26, 612, 3);
        canvas.line(24, 288, 660, 288, 1, 2);
        settings_row(UsbStart, tr("USB 连接电脑"), tr("电脑直接管理 TF 卡，退出时重启"), 288, 1);
        settings_row(WifiUpload, tr("Wi-Fi 传书"), tr("经设备热点，手机扫码上传，不需要路由器"), 420, 1);
        settings_row(0, tr("直接放入 TF 卡"), direct_copy_hint(), 552, 1);
        button(Help, tr("查看使用说明"), 24, 684 + kSectionGap, 636, 96, false, 30);
        wrapped(std::string(tr("内置字体只含 3,500 个常用字，生僻字会显示为方框。官网 ")) + kProjectHome +
                tr(" 可下载完整的文楷字体，放入 TF 卡 Fonts/，重启后在「排版」中选择。"), 36, 684 + kSectionGap + 96 + 40, 612, 22, true, 3);
    }
    void draw_library(bool decode = false, bool keep_cover_attempts = false);
    bool open(std::string path);
    bool finish_open(const std::string& path, ContentJob::Result* loaded = nullptr);
    bool restore_confirmed_position() {
        const auto record =
            session.visible_record() ? session.visible_record() : session.saved_record();
        if (!record) {
            draw_library();
            overlay();
            return false;
        }
        std::uint32_t position;
        if (!seek(record->anchor, position, tr("已显示位置无法恢复")))
            return false;
        offset = position;
        return true;
    }
    bool recover_body() {
        if (!card_available) {
            draw_library(); overlay();
            return false;
        }
        const auto record = session.visible_record() ? session.visible_record() : session.saved_record();
        std::uint32_t position;
        if (async_content && record && (author_fonts_released || !chapter.offset_for(record->anchor, position)))
            return begin_seek(record->anchor);
        if (author_fonts_released && !async_content) {
            author_fonts = prepare_embedded_fonts(store, document, chapter, author_fonts_stable);
            author_fonts_released = false;
        }
        return restore_confirmed_position() && show_page(offset);
    }
    std::uint32_t restored_offset = 0;
    static bool memory_error(const std::string &detail) {
        return detail.rfind(kChapterMemoryError, 0) == 0;
    }
    std::string chapter_error(const std::string &detail) const {
        return memory_error(detail) ? tr("本章内容过大，设备内存不足，无法显示。") : trf("章节读取失败。{reason}。", {{"reason", reason(detail, tr("无法解析文件内容"))}});
    }
    bool load_with(std::size_t index, const std::function<bool(Chapter &, std::string &)> &load,
                   const std::string &missing = "") {
        clear_body_cache();
        clear_prefetch();
        std::string detail;
        Chapter candidate;
        bool loaded = load(candidate, detail);
        if (!loaded && memory_error(detail) && !chapter.text.empty()) {
            release(chapter);
            loaded = load(candidate, detail);
        }
        if (!loaded) {
            error(!missing.empty() && detail.rfind("Chapter part is not available", 0) == 0 ? missing : chapter_error(detail));
            return false;
        }
        chapter = std::move(candidate);
        author_fonts = prepare_embedded_fonts(store, document, chapter, author_fonts_stable);
        author_fonts_released = false;
        chapter_index = index;
        offset = 0;
        return true;
    }
    ChapterLoad reading_detail() const {
        return settings.original_epub && !txt_name(book_path) ? ChapterLoad::Original : ChapterLoad::Reading;
    }
    bool load_chapter(std::size_t index, std::uint32_t part = 0) {
        const StageTimer timer{"chapter_reading", 0};
        return load_with(index, [&](Chapter &loaded, std::string &detail) {
            return load_content(store, document, index, loaded, detail, reading_detail(), part);
        });
    }
    bool seek(const Anchor &anchor, std::uint32_t &position, const std::string &missing) {
        std::size_t index;
        if (!document.chapter_index_for(anchor.resource, index)) {
            error(missing);
            return false;
        }
        if (index == chapter_index && chapter.resource == anchor.resource && chapter.offset_for(anchor, position))
            return true;
        return load_with(index, [&](Chapter &loaded, std::string &detail) {
            return load_anchored_content(store, document, index, loaded, detail, reading_detail(), anchor, position);
        }, missing);
    }
    bool seek_fragment(std::size_t index, const std::string &fragment, std::uint32_t &position,
                       const std::string &missing) {
        position = 0;
        if (fragment.empty()) return load_chapter(index);
        const auto holds = [&](const Chapter &part) {
            std::uint32_t ignored;
            return part.fragment_offset(fragment, ignored);
        };
        if (!load_with(index, [&](Chapter &loaded, std::string &detail) {
                return find_content(store, document, index, loaded, detail, reading_detail(), holds);
            }, missing) || !chapter.fragment_offset(fragment, position))
            return false;
        if (position >= chapter.text.size() && !chapter.last_part) {
            position = 0;
            return load_chapter(index, chapter.part + 1);
        }
        return true;
    }
    void footer();
    void draw_footer_position();
    void refresh_pagination_footer();
    void draw_battery_icon(int center_x, int center_y);
    std::size_t readable_offset(std::size_t start) const {
        return pico_page::readable_offset(chapter, start, settings.original_epub);
    }
    const DocumentImage* image_at(std::size_t start) const {
        return pico_page::image_at(chapter, start);
    }
    graphics::Page plan_page(std::size_t start, const graphics::LayoutSpec& spec) {
        return plan_page(chapter, start, spec);
    }
    graphics::Page plan_page(const Chapter &source, std::size_t start, const graphics::LayoutSpec& spec,
                             bool collect = true, const std::function<bool()>& stop = {}) {
        const StageTimer timer{"page_layout", 0};
        return plan_content(body, source, start, spec, collect, stop, &fonts_for(source));
    }
    const graphics::AuthorFonts& fonts_for(const Chapter& source) const {
        if (typography_preview && &source == &typography_preview->chapter) return typography_preview->fonts;
        return &source == &counting_chapter ? counting_fonts : author_fonts;
    }

    void reset_pages(bool keep_prepared_frames = false) {
        invalidate_counting();
        if (!keep_prepared_frames) { clear_body_cache(); clear_prefetch(); }
        const auto &spine = document.spine();
        chapter_pages.assign(spine.size(), {});
        counted.assign(spine.size(), false);
        counted_live.assign(spine.size(), false);
        unreadable_chapters.clear();
        pages_unsaved_since.reset();
        for (std::size_t i = 0; i < spine.size(); ++i) counted[i] = !spine[i].linear;
        counting_index = counting_blocked = not_counting;
        release_counting();
        pages_failed = pages_cache_pending = false;
        allow_pagination_metric_cache = true;
        counted_chapters_since_cache_write = 0;
        pages_cache_disabled = false;
        pages_complete = std::find(counted.begin(), counted.end(), false) == counted.end();
        pages_name.clear();
        if (reading_detail() == ChapterLoad::Original && !author_fonts_stable) { pages_cache_disabled = true; return; }
        if (builtin_body) font_identity = graphics::Font::fallback_identity();
        else if (!font_fallback && is_bundled_reading_font(effective_font)) font_identity = bundled_reading_font_identity();
        if (!async_content && font_identity.empty()) font_identity = sha256_file(body_font_path());
        if (!font_identity.empty()) load_pages_cache();
    }
    std::string page_index_cache_name() const {
        char name[32];
        const char* directory = reading_detail() == ChapterLoad::Original ? "pages-original" : "pages";
        std::snprintf(name, sizeof(name), "%s/%016llx", directory, path_hash(book_path));
        return name;
    }
    void load_pages_cache() {
        const auto& spine = document.spine();
        struct stat book {}, font {};
        const std::string font_file = builtin_body ? "" : font_fallback ? "Fonts/LXGWWenKai-Regular.ttf" : effective_font;
        if (stat((root + "/" + book_path).c_str(), &book) != 0 ||
            (!font_file.empty() && !is_bundled_reading_font(font_file) && stat((root + "/" + font_file).c_str(), &font) != 0)) {
            pages_cache_disabled = true;
            return;
        }
        const auto spec = reading_layout(settings);
        char geometry[160];
        std::snprintf(geometry, sizeof(geometry), "%lld %lld\n%lld %lld\n%d %d %d %d %d %d %d %d %d %d %zu\n",
                      static_cast<long long>(book.st_size), static_cast<long long>(book.st_mtime),
                      static_cast<long long>(font.st_size), static_cast<long long>(font.st_mtime),
                      spec.left, spec.top, spec.width, spec.height, spec.font_px, spec.line_height,
                      spec.indent_chars, spec.paragraph_gap, spec.bleed_to_screen_top, spec.txt_reflow, spine.size());
        pages_name = page_index_cache_name();
        // Fork v10: book-style chapter openings and flush paragraphs. v11: chapter labels stay with their title.
        // v12: centred scene breaks. v13: chapter numbers split from names in more forms. v14: notes that end in a back-link, notes on words.
        // v15: footnote signs give way to bold words. v16: notes of several paragraphs. v17: numbered notes too. v18: any note sign, verses below titles.
        const auto revision = spec.original_epub ? ":original-pagination-v11\n" :
            txt_name(book_path) ? ":txt-pagination-v8\n" : ":pagination-v18\n";
        pages_header = std::string(kPageIndexSignature) + revision_for(book_path, document.metadata()) + revision + book_path + "\n" + font_file + "\n" + geometry +
            document.metadata().book_id + "\n" + font_identity + "\n";
        if (spec.justify) pages_header += "justify\n";
        if (spec.page_notes) pages_header += "page-notes\n";
        if (spec.book_opening) pages_header += "book-opening\n";
        if (!settings.heading_font.empty() && !txt_name(book_path)) pages_header += "heading-font " + settings.heading_font + "\n";
        if (async_content) { pages_cache_pending = true; return; }
        if (auto cached = read_page_cache(store, pages_name, pages_header, spine)) adopt_pages(std::move(*cached));
    }
    void adopt_pages(PageCache cached) {
        std::size_t combined = page_index_bytes() + cached.pages.capacity() * sizeof(PageIndices::value_type);
        for (const auto& parts : cached.pages) {
            combined += parts.capacity() * sizeof(std::vector<std::uint32_t>);
            for (const auto& starts : parts) combined += starts.capacity() * sizeof(std::uint32_t);
        }
        if (combined > max_pages_bytes) return;
        for (std::size_t i = 0; i < counted.size(); ++i) {
            if (counted[i] || (i == counting_index && !cached.counted[i])) {
                cached.pages[i] = std::move(chapter_pages[i]);
                cached.counted[i] = counted[i];
            }
        }
        chapter_pages = std::move(cached.pages); counted = std::move(cached.counted);
        counted_live = counted;
        if (counting_index != not_counting && counted[counting_index]) {
            release_counting(); counting_index = not_counting;
        }
        pages_complete = std::find(counted.begin(), counted.end(), false) == counted.end();
        if (pages_complete) counting_session.reset();
    }

    static std::size_t chapter_page_bytes(const PageIndices::value_type& parts) {
        PP_HOST_WORK(host_work::add(host_work::PageIndexVisits);)
        std::size_t bytes = parts.capacity() * sizeof(std::vector<std::uint32_t>);
        for (const auto& starts : parts) {
            PP_HOST_WORK(host_work::add(host_work::PageIndexVisits);)
            bytes += starts.capacity() * sizeof(std::uint32_t);
        }
        return bytes;
    }
    std::size_t page_index_bytes() const {
        std::size_t bytes = chapter_pages.capacity() * sizeof(decltype(chapter_pages)::value_type);
        for (const auto& parts : chapter_pages) bytes += chapter_page_bytes(parts);
        return bytes;
    }
    bool add_counting_part() {
        auto& parts = chapter_pages[counting_index];
        if (parts.size() == parts.capacity()) {
            const auto bytes = page_index_bytes();
            const auto unit = sizeof(std::vector<std::uint32_t>);
            if (bytes > max_pages_bytes || max_pages_bytes - bytes < unit) {
                pages_failed = true; release_counting(); counting_session.reset(); return false;
            }
            const auto desired = std::max<std::size_t>(1, parts.capacity() * 2);
            parts.reserve(std::min(desired, parts.capacity() + (max_pages_bytes - bytes) / unit));
        }
        parts.emplace_back();
        return true;
    }
    bool reserve_page_starts(std::vector<std::uint32_t>& starts, std::size_t extra) {
        const auto required = starts.size() + extra;
        if (required <= starts.capacity()) return true;
        const auto bytes = page_index_bytes();
        const auto growth = required - starts.capacity();
        if (bytes > max_pages_bytes || growth > (max_pages_bytes - bytes) / sizeof(std::uint32_t)) {
            pages_failed = true;
            release_counting();
            counting_session.reset();
            return false;
        }
        const auto spare = (max_pages_bytes - bytes) / sizeof(std::uint32_t);
        const auto desired = std::max(required, starts.capacity() * 2);
        starts.reserve(std::min(desired, starts.capacity() + spare));
        return true;
    }
    bool page_cache_io_due() const {
        constexpr std::size_t chapters_per_cache_write = 32;
        // Fork: a book closed or put to sleep before it is fully counted keeps most of the work.
        constexpr auto longest_unsaved = std::chrono::seconds(60);
        return !pages_cache_disabled && !font_identity.empty() &&
            (pages_cache_pending || (counted_chapters_since_cache_write &&
                (pages_complete || counted_chapters_since_cache_write >= chapters_per_cache_write ||
                 (pages_unsaved_since && std::chrono::steady_clock::now() - *pages_unsaved_since >= longest_unsaved))));
    }
    std::vector<bool> counted_for_cache() const {
        auto finished = counted;
        for (const auto index : unreadable_chapters) finished[index] = false;
        return finished;
    }
    void save_pages() {
        if (!card_available || async_content || !counted_chapters_since_cache_write || pages_name.empty() || pages_cache_disabled) return;
        if (!write_page_cache(store, pages_name, pages_header, chapter_pages, counted_for_cache())) pages_cache_disabled = true;
        counted_chapters_since_cache_write = 0;
    }
    static constexpr std::size_t cache_target = 4U * 1024 * 1024;
    std::uint64_t cache_evictions = 0;
#ifdef ESP_PLATFORM
    std::chrono::steady_clock::time_point next_fragmentation_check{};
#endif
    CacheUsage cache_usage(std::size_t page_index_size) const {
        CacheUsage usage;
        usage.body_bitmap = body_canvas ? body_canvas->pixels().capacity() : 0;
        if (next_page) usage.next_layout = next_page->glyphs.capacity() * sizeof(graphics::PositionedGlyph) +
            next_page->lines.capacity() * sizeof(graphics::TextLine);
        usage.next_bitmap = next_bitmap ? next_bitmap->pixels().capacity() : 0;
        usage.bitmap_hits = bitmap_hits;
        usage.next_chapter = prepared_chapter ? prepared_chapter_size_bytes : 0;
        usage.chapter_prefetch_hits = chapter_prefetch_hits;
        usage.chapter_stream = chapter_session ? chapter_stream_bytes : 0;
        usage.page_index = page_index_size;
        for (const auto& cover : covers) usage.cover_pixels += cover.pixels.capacity();
        if (detail_cover) usage.cover_pixels += detail_cover->pixels().capacity();
        if (custom_sleep_image) usage.cover_pixels += custom_sleep_image->pixels().capacity();
        if (sleep_cover_image) usage.cover_pixels += sleep_cover_image->pixels().capacity();
        usage.cover_pixels += sleep_wait_footer ? kSleepWaitFooterBytes : 0;
        usage.ui_glyph_bytes = ui.cached_glyph_bytes(); usage.body_glyph_bytes = body.cached_glyph_bytes();
        usage.ui_glyphs = ui.cached_glyphs(); usage.body_glyphs = body.cached_glyphs();
        usage.ui_advances = ui.cached_advances(); usage.body_advances = body.cached_advances();
        for (const auto& face : author_fonts.faces) if (face) {
            usage.body_glyph_bytes += face->cached_glyph_bytes();
            usage.body_glyphs += face->cached_glyphs();
            usage.body_advances += face->cached_advances();
        }
        usage.library_glyph_bytes = library_font.cached_glyph_bytes();
        usage.library_glyphs = library_font.cached_glyphs(); usage.library_advances = library_font.cached_advances();
        usage.evictions = cache_evictions; usage.target = cache_target;
        usage.retained = (chapter_cache ? chapter_cache->bytes.capacity() : 0) +
            (recent_chapter_cache ? recent_chapter_cache->bytes.capacity() : 0) + usage.next_chapter + usage.chapter_stream +
            usage.body_bitmap + usage.next_layout + usage.next_bitmap +
            usage.page_index + usage.cover_pixels + usage.ui_glyph_bytes + usage.body_glyph_bytes + usage.library_glyph_bytes +
            (usage.ui_advances + usage.body_advances + usage.library_advances) * (sizeof(std::uint64_t) + sizeof(int));
        return usage;
    }
    CacheUsage cache_usage() const { return cache_usage(page_index_bytes()); }
    void reclaim_caches();
    bool background_content_ready(bool allow_unsaved = false) const {
        return !sleep_cover_deadline && !power_menu_wait && (allow_unsaved || !session.needs_save()) && view == View::Reading && !image_viewing && has_book() && card_available && !usb_prepared &&
               !display.busy() && !deferred && !save_job && !bookmark_job && !foreground_job && !pending_content && !body_images_pending &&
               !cover_job && !pending_covers && !image_warm_job;
    }
    bool chapter_cache_due() const {
        return chapter_cache_write_needed && chapter_cache && background_content_ready() && !counting_job;
    }
    void write_chapter_cache() {
        const auto request_storage = std::make_unique<ContentJob::Request>(); auto& request = *request_storage;
        request.kind = ContentJob::Kind::ContentCacheWrite;
        request.root = root; request.generation = counting_generation;
        request.content_cache = chapter_cache;
        chapter_cache_write_needed = false;
        counting_job = std::make_unique<ContentJob>(std::move(request));
        if (!counting_job->start()) counting_job.reset();
    }
    bool counting_due() const {
        // Fork: a save held back while reading does not hold back counting; an urgent one still goes first.
        return background_content_ready(!save_urgent()) &&
               (!pages_complete || page_cache_io_due() || (async_content && !pages_cache_disabled && font_identity.empty())) && !pages_failed &&
               (counting_blocked != chapter_index || std::chrono::steady_clock::now() >= counting_retry);
    }
    void release_counting() {
        if (counting_job) counting_job->cancel();
        else if (counting_session) {
            release(counting_session->chapter); counting_session->author_fonts.clear(); counting_session->loaded = false;
        }
        release(counting_chapter);
        counting_fonts.clear();
        counting_loaded = false;
    }
    static bool counting_memory(std::uint32_t bytes) {
#ifdef ESP_PLATFORM
        const std::size_t text = 4U * (std::min<std::uint32_t>(bytes, 2 * kChapterPartScalars) + 1024);
        return heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) >= text + 64U * 1024 &&
               heap_caps_get_free_size(MALLOC_CAP_SPIRAM) >= text + 1408U * 1024;
#else
        static_cast<void>(bytes);
        return true;
#endif
    }
    void finish_counting() {
        counted[counting_index] = true;
        counted_live[counting_index] = true;
        counting_index = not_counting;
        release_counting();
        ++counted_chapters_since_cache_write;
        if (!pages_unsaved_since) pages_unsaved_since = std::chrono::steady_clock::now();
        pages_complete = std::find(counted.begin(), counted.end(), false) == counted.end();
        if (pages_complete) {
            counting_session.reset();
            if (!async_content) save_pages();
        }
    }
    /** Fork: one damaged chapter must not leave the whole book without page numbers. False when counting has to stop. */
    bool skip_unreadable_chapter() {
        if (counting_index == not_counting || counting_index == chapter_index) return false;
        unreadable_chapters.push_back(counting_index);
        chapter_pages[counting_index].assign(1, {0});
        counted[counting_index] = true;
        counting_index = not_counting;
        release_counting();
        pages_complete = std::find(counted.begin(), counted.end(), false) == counted.end();
        if (pages_complete) {
            counting_session.reset();
            if (!async_content) save_pages();
        }
        return true;
    }
    void count_pages(const std::function<bool()>& stop);
    void draw_image_error(const graphics::ImageBox& box) {
        outline(box.x, box.y + 12, box.width, box.height - 24, 2);
        center(tr("图片无法显示"), box.x + 8, box.y + box.height / 2 - 14, box.width - 16, 28);
    }
    bool draw_page_content(const graphics::Page& planned, const graphics::LayoutSpec& spec, bool progressive = false,
                           const graphics::AuthorFonts* fonts = nullptr);
    // Fork (B3): page-bottom footnotes and the note card opened by tapping a note or its reference.
    bool render_text(const graphics::Page& planned, const graphics::AuthorFonts* fonts, const graphics::LayoutSpec& spec);
    bool render_notes(const graphics::Page& planned, const graphics::LayoutSpec& spec);
    static constexpr const char* kNotePopupFrame = "note-popup";
    bool note_popup = false;
    std::size_t note_popup_link = 0, note_popup_page = 0;
    std::vector<std::size_t> note_popup_pages;  // Where each card of the open note starts.
    int note_popup_top = 0, note_popup_height = 0;
    static constexpr int note_card_x = 40, note_card_width = 604, note_card_pad = 36;
    const std::u32string* note_text(std::size_t link) const;
    graphics::Page lay_note_card(const std::u32string& note, std::size_t start, bool collect);
    bool draw_note_card();
    void note_popup_input(const AppInput& input);
    std::optional<graphics::Canvas> note_return_canvas;
    bool open_note_popup(std::size_t link);
    void close_note_popup(bool present);
    void drop_note_popup() { note_popup = false; note_return_canvas.reset(); }
    bool body_reusable(std::size_t start, const graphics::LayoutSpec& spec) const {
        return body_canvas && start == page.start && same_layout(body_spec, spec);
    }
    bool render_body(std::size_t start);
    bool show_page(std::size_t start, bool reverse_page_effect = false, PageTurnOrigin origin = PageTurnOrigin::Middle);
    void remember_page() {
        confirmed_page_end = loaded_part(page.end);
        if (author_fonts_stable) record_boundary(page_history, page.start, page.end);
    }
    std::optional<std::size_t> previous_page(std::size_t limit) const {
        for (const auto* entries : {&page_history, &computed_pages})
            for (auto i = entries->rbegin(); i != entries->rend(); ++i)
                if (i->chapter == chapter_index && i->part == chapter.part &&
                    i->return_bar == link_return.has_value() && i->end == limit && i->start < limit)
                    return i->start;
        if (link_return || chapter_index >= counted_live.size() || !counted_live[chapter_index] ||
            chapter.part >= chapter_pages[chapter_index].size()) return std::nullopt;
        const auto& starts = chapter_pages[chapter_index][chapter.part];
        const auto i = std::lower_bound(starts.begin(), starts.end(), limit);
        if (i == starts.begin() || (limit != chapter.text.size() && (i == starts.end() || *i != limit)))
            return std::nullopt;
        return *std::prev(i);
    }
    bool paginate(std::size_t limit, std::size_t &previous) {
        if (const auto cached = previous_page(limit)) { previous = *cached; return true; }
        const auto spec = reading_layout(settings, link_return.has_value());
        std::size_t start = 0;
        previous = 0;
        while (start < limit) {
            const auto planned = plan_page(chapter, start, spec, false);
            if (planned.start >= limit)
                break;
            if (planned.end <= start || !planned.error.empty())
                return false;
            record_boundary(computed_pages, planned.start, planned.end);
            previous = planned.start;
            start = planned.end;
        }
        return true;
    }
    void show_page_before(std::size_t limit, PageTurnOrigin origin) {
        std::size_t previous = 0;
        if (!paginate(limit, previous)) {
            error(tr("上一页无法排版"));
            return;
        }
        show_page(previous, true, origin);
    }
    void turn_back_to(std::size_t limit, PageTurnOrigin origin) {
        if (const auto cached = previous_page(limit)) { show_page(*cached, true, origin); return; }
        if (async_content) { begin_chapter(chapter_index, chapter.part, ContentJob::Target::Before, limit, origin); return; }
        constexpr std::size_t announced_scalars = 10000;
        if (limit > announced_scalars)
            defer(tr("正在排版…"), [this, limit, origin] { show_page_before(limit, origin); });
        else
            show_page_before(limit, origin);
    }
    static constexpr std::uint32_t announced_bytes = 150000;
    void change_part(std::size_t index, std::function<void()> work) {
        if (document.spine()[index].bytes > announced_bytes) defer(tr("正在排版…"), std::move(work));
        else work();
    }
    Action queued_page_turn(const AppInput& input) const;
    void turn(bool forward, PageTurnOrigin origin);
    void expire_sync_return() {
        if (!sync_return) return;
        link_return.reset();
        sync_return = false;
    }
    static constexpr int kToolbarIds[] = {Contents, Typography, Sync, Refresh, FullRefresh};
    static constexpr const char* kToolbarLabels[] = {"目录", "排版", "同步", "刷新模式", "全刷"};
    void draw_toolbar();
    void draw_tools();
    std::size_t current_toc() const {
        const auto &toc = document.toc();
        std::size_t current = toc.size();
        const auto& txt_headings = document.metadata().txt_headings;
        if (!txt_headings.empty()) {
            const auto next = std::upper_bound(txt_headings.begin(), txt_headings.end(),
                std::make_pair(chapter.part, offset), [](const auto& position, const TxtHeading& heading) {
                    return position.first < heading.part ||
                        (position.first == heading.part && position.second < heading.offset);
                });
            return next == txt_headings.begin() ? toc.size() : static_cast<std::size_t>(next - txt_headings.begin() - 1);
        }
        std::size_t resource_entry = toc.size();
        std::uint32_t best = 0;
        for (std::size_t i = 0; i < toc.size(); ++i) {
            if (toc[i].resource != chapter.resource) continue;
            if (toc[i].fragment.empty()) { resource_entry = i; continue; }
            std::uint32_t target = 0;
            if (!chapter.fragment_offset(toc[i].fragment, target)) continue;
            if (target <= offset && (current == toc.size() || target >= best)) { current = i; best = target; }
        }
        if (current < toc.size()) return current;
        const auto preceding = chapter.preceding_toc_entry.value_or(toc.size());
        if (preceding < toc.size() && toc[preceding].resource == chapter.resource && !toc[preceding].fragment.empty())
            return preceding;
        return resource_entry;
    }
    bool toc_parent(std::size_t index) const {
        const auto &toc = document.toc();
        return index + 1 < toc.size() && toc[index+1].depth > toc[index].depth;
    }
    int toc_percent(std::size_t index) const {
        const auto &toc = document.toc();
        const auto &spine = document.spine();
        const auto& txt_headings = document.metadata().txt_headings;
        if (index < txt_headings.size()) {
            const auto& heading = txt_headings[index];
            return spine.empty() || !spine[0].bytes ? -1 :
                static_cast<int>(static_cast<std::uint64_t>(heading.byte_offset) * 100 / spine[0].bytes);
        }
        std::size_t target;
        if (!document.chapter_index_for(toc[index].resource, target) || target >= spine.size()) return -1;
        if (!toc[index].fragment.empty())
            for (std::size_t i = 0; i < index; ++i)
                if (toc[i].resource == toc[index].resource) return -1;
        std::uint64_t before = 0, total = 0;
        for (std::size_t i = 0; i < spine.size(); ++i) {
            if (!spine[i].linear) continue;
            std::uint64_t weight = spine[i].bytes;
            if (pages_complete) {
                weight = 0;
                for (const auto &starts : chapter_pages[i]) weight += starts.size();
            }
            total += weight;
            if (i < target) before += weight;
        }
        return total ? static_cast<int>(before * 100 / total) : -1;
    }
    static constexpr int contents_top = 350, contents_switch_height = 88, bookmark_row = 112;
    static constexpr std::size_t bookmarks_per_screen =
        (footer_zone - contents_top - 100 - contents_switch_height) / bookmark_row;
    std::size_t contents_jump_toc_count() const { return document.has_chapter_toc() ? document.toc().size() : 0; }
    int contents_jump_entry_percent(std::size_t index) const;
    bool at_toc_target(std::size_t index) const;
    ContentsJumpPreview contents_jump_preview() const;
    void reset_contents_jump();
    void contents_jump_control(int id);
    void jump_to_toc(std::size_t index, bool reversible);
    void jump_to_position(const chapter_jump::Position& position);
    void show_source_byte_jump(std::size_t start);
    void contents_switch(int top);
    void draw_contents_jump(int top);
    void draw_bookmarks(int list_top);
    void draw_contents();
    void draw_font_picker();
    void open_heading_picker() {
        heading_entry = draft.heading_font;
        font_entry_reset = reset_overrides;
        font_picker_open = heading_picker = true;
        auto choices = picker_fonts();
        auto at = std::find(choices.begin(), choices.end(), draft.heading_font);
        font_picker_page = at == choices.end() ? 0 : static_cast<std::size_t>(at - choices.begin()) / fonts_per_screen;
    }
    void cancel_font_picker() {
        abandon_content();
        if (heading_picker) draft.heading_font = heading_entry;
        else {
            draft.font = font_entry;
            draft.font_weight = font_entry_weight;
        }
        reset_overrides = font_entry_reset;
        font_picker_open = heading_picker = false;
        draw_typography(false);
    }
    void font_picker_control(int id);
    void draw_typography(bool prepare_images = true);
    void change_epub_layout();
    std::string weight_name(const std::string &weight) const {
        return weight == "light" ? tr("细") : weight == "medium" ? tr("中粗") : weight == "bold" ? tr("粗") : tr("常规");
    }
    std::string weight_font(const ReaderSettings &values) const {
        if (values.font_weight == "regular") return values.font;
        const auto dot = values.font.find_last_of('.');
        const auto dash = values.font.find_last_of('-');
        if (dot == std::string::npos || dash == std::string::npos || dash > dot) return values.font;
        const auto suffix = values.font.substr(dash + 1, dot - dash - 1);
        if (suffix != "Regular" && suffix != "Light" && suffix != "Medium" && suffix != "Bold") return values.font;
        const auto weight = values.font_weight == "light" && values.font_size_px >= 34 ? "Light" : values.font_weight == "medium" ? "Medium" :
                            values.font_weight == "bold" ? "Bold" : "Regular";
        const auto path = values.font.substr(0, dash + 1) + weight + values.font.substr(dot);
        if (std::find(fonts.begin(), fonts.end(), path) != fonts.end()) return path;
        if (values.font_weight == "medium" || values.font_weight == "bold") {
            const auto regular = values.font.substr(0, dash + 1) + "Regular" + values.font.substr(dot);
            if (std::find(fonts.begin(), fonts.end(), regular) != fonts.end()) return regular;
        }
        return values.font;
    }
    bool light_available(const ReaderSettings &values) const {
        auto light = values; light.font_weight = "light";
        return values.font_size_px >= 34 && (weight_font(light) != values.font || values.font.find("-Light.") != std::string::npos);
    }
    // Fork (C1): three typography presets. "Balanced" is the owner's own reading setup on the device.
    struct TypoPreset { int font_px; double line_height; int margin_px; double gap_lines; };
    static constexpr std::array<TypoPreset, 3> kTypoPresets{{{23, 1.45, 12, 0.2}, {25, 1.6, 18, 0.4}, {28, 1.65, 28, 0.6}}};
    static bool preset_matches(const ReaderSettings& cfg, const TypoPreset& preset, bool original) {
        return cfg.font_size_px == preset.font_px && cfg.margin_x_px == preset.margin_px &&
               (original || (std::abs(cfg.line_height - preset.line_height) < 0.001 &&
                             std::abs(cfg.paragraph_gap_lines - preset.gap_lines) < 0.001));
    }
    static void apply_preset(ReaderSettings& cfg, const TypoPreset& preset) {
        cfg.font_size_px = preset.font_px; cfg.line_height = preset.line_height;
        cfg.margin_x_px = preset.margin_px; cfg.paragraph_gap_lines = preset.gap_lines;
    }
    std::string heading_font_name(const std::string& font) const {
        return font.empty() ? (draft.book_opening && !draft.original_epub ? std::string("EB Garamond") : tr("同正文")) : font == "builtin" ? std::string("Literata") : font_name(font);
    }
    std::string font_name(const std::string &font) const {
        return font.find("WenKai") != std::string::npos     ? tr("文楷")
               : font == kBundledReadingFont                ? std::string("Vollkorn")
               : font.find("NotoSans") != std::string::npos ? tr("思源黑体")
                                                            : basename(font);
    }
    static std::string decimal(double value) {
        char buf[24];
        std::snprintf(buf, sizeof(buf), "%.2f", value);
        return buf;
    }
    static std::string compact(double value) {
        auto shown = decimal(value);
        shown.erase(shown.find_last_not_of('0') + 1);
        if (shown.back() == '.') shown.pop_back();
        return shown;
    }
    std::string refresh_name(const ReaderSettings &values) const {
        return values.refresh_preset == "clear" ? tr("清晰") : values.refresh_preset == "fast" ? tr("快速") : tr("均衡");
    }
    std::string sleep_name(const ReaderSettings &values) const {
        return values.sleep_screen == "custom" ? tr("自定义图片") : values.sleep_screen == "reading" ? tr("保留正文") : values.sleep_screen == "simple" ? tr("简洁屏保") : tr("书籍封面");
    }
    static int refresh_interval(const ReaderSettings &values) {
        return values.refresh_preset == "fast" ? values.fast_full_refresh_pages : values.balanced_full_refresh_pages;
    }
    std::string refresh_interval_label(const ReaderSettings &values) const {
        const auto pages = refresh_interval(values);
        if (pages == 1) return tr("1 页");
        return pages == 0 ? tr("不自动全刷") : trf("{count} 页", {{"count", std::to_string(pages)}});
    }

    inline static constexpr std::pair<int, i18n::Language> language_choices[] = {
        {LanguageSimplified, i18n::Language::SimplifiedChinese},
        {LanguageTraditional, i18n::Language::TraditionalChinese},
        {LanguageEnglish, i18n::Language::English},
        {LanguageVietnamese, i18n::Language::Vietnamese},
    };
    static std::optional<i18n::Language> language_for_action(int id) {
        for (const auto& [action, language] : language_choices)
            if (id == action) return language;
        return std::nullopt;
    }
    int draw_language_choices() {
        int y = 160;
        for (const auto& [action, language] : language_choices) {
            choice(action, i18n::language_name(language), "", y, settings.language == language);
            y += 136;
        }
        const int description_top = y + 8;
        return description_top + wrapped(tr("只更改界面语言，书籍正文、书名和文件名保持原文。"), 36, description_top, 612, 24);
    }
    void choice_mark(int cx, int cy, bool selected, std::uint8_t gray = 1) {
        for (int row = -18; row <= 18; ++row)
            for (int col = -18; col <= 18; ++col) {
                const int radius = row * row + col * col;
                if ((radius <= 324 && radius >= 225) || (selected && radius <= 100))
                    canvas.pixel(cx + col, cy + row, gray);
            }
    }
    void panel_choice_card(int id, const char* label, int x, int y, bool selected, bool bold = false) {
        constexpr int height = 72, mark_size = 36, gap = 14;
        const auto gray = static_cast<std::uint8_t>(id ? 1 : 5);
        outline(x, y, panel_card_width, height, 2, gray);
        const int label_width = text_width(label, 28);
        const int mark_left = x + (panel_card_width - mark_size - gap - label_width) / 2;
        choice_mark(mark_left + mark_size / 2, y + height / 2, selected, gray);
        text(label, mark_left + mark_size + gap, top_for_middle(ui, 28, y + height / 2, bold),
             28, label_width + 4, gray, bold);
        if (id) hits.push_back({x, y, panel_card_width, height, id});
    }
    void panel_navigation_card(int id, const std::string& label, const std::string& value,
                               int x, int y, int width) {
        constexpr int zone_width = 64, height = typography_card_height;
        const auto gray = static_cast<std::uint8_t>(id ? 1 : 5);
        outline(x, y, width, height, 2, gray);
        const int divider = x + width - zone_width;
        canvas.fill_rect(divider, y, 2, height, gray);
        text(label, x + 20, top_for_middle(ui, 24, y + 28), 24, width - zone_width - 28, id ? 3 : 5);
        text(value, x + 20, top_for_middle(ui, 28, y + 60, true), 28, width - zone_width - 28, gray, true);
        center("›", divider, top_for_middle(ui, 32, y + height / 2), zone_width, 32, gray);
        if (id) hits.push_back({x, y, width, height, id});
    }
    void choice(int id, const std::string &title, const std::string &description, int y, bool selected,
                bool pending_choice = false, bool show_save_state = true) {
        const bool single_line = description.empty();
        const int middle = y + (single_line ? 58 : 48);
        choice_mark(62, middle, selected);
        const int title_width = selected && show_save_state
            ? std::min(426, 648 - text_width(pending_choice ? tr("待保存") : tr("当前"), 24) - 16 - 102) : 540;
        text(title, 102, single_line ? top_for_middle(ui, 28, middle, true) : y + 16, 28, title_width, 1, true);
        if (!single_line) text(description, 102, y + 65, 24, 540, 3);
        if (selected && show_save_state) {
            const auto state = pending_choice ? tr("待保存") : tr("当前");
            if (single_line) {
                const int width = text_width(state, 24);
                text(state, 648 - width, top_for_middle(ui, 24, middle), 24, width);
            } else center(state, 540, y + 20, 108, 24);
        }
        hits.push_back({24, y, 636, 116, id});
        group_row(y, 116);
    }
    void file_choice(int id, const std::string &name, const std::string &description, int y, bool selected,
                     const char *state = nullptr) {
        const int height = description.empty() ? 90 : 116;
        const int name_width = state ? 444 : 552;
        if (description.empty()) {
            const bool multiline = text_width(name, 28) > name_width;
            title_lines(name, 36, y + (multiline ? 10 : 28), name_width, 28, false, 2);
        } else {
            text(name, 36, y + 18, 28, name_width);
            text(description, 36, y + 62, 24, name_width, 3);
        }
        if (picco()) {
            if (state) text(state, 600 - text_width(state, 22), top_for_middle(ui, 22, y + height / 2), 22, 100, 3);
            ring(631, y + height / 2, 16, 2, selected ? kPiccoSelect : 6);
            if (selected) ring(631, y + height / 2, 8, 9, kPiccoSelect);
            dotted_rule(36, 647, y + height - 2);
            hits.push_back({24, y, 636, height, id});
            return;
        }
        if (state) text(state, 500, y + height / 2 - 13, 24, 100, 3);
        for (int dy = -18; dy <= 18; ++dy)
            for (int dx = -18; dx <= 18; ++dx) {
                const int radius = dx * dx + dy * dy;
                if ((radius <= 324 && radius >= 256) || (selected && radius <= 144))
                    canvas.pixel(624 + dx, y + height / 2 + dy, 1);
            }
        canvas.line(36, y + height - 1, 648, y + height - 1, 12, 2);
        hits.push_back({24, y, 636, height, id});
    }
    /** Fork: blanks the line of the page-foot notes that a bar or sheet starting at `edge` would cut through. */
    void clear_cut_note(const graphics::Page& shown, int edge) {
        if (shown.note_rule < 0 || shown.note_rule >= edge) return;
        int top = edge;
        bool whole_line = false;
        for (const auto& glyph : shown.note_glyphs) {
            if (glyph.baseline + glyph.font_px / 3 <= edge) whole_line = true;
            else if (glyph.baseline - glyph.font_px < edge) top = std::min(top, glyph.baseline - glyph.font_px);
        }
        if (!whole_line) top = shown.note_rule;
        canvas.fill_rect(0, top, 684, edge - top, 15);
    }
    bool panel_background(int top, bool live = true) {
        hits.clear();
        if (has_book()) {
            load_fonts();
            if (!render_body(offset)) return false;
            for (const auto &line : page.lines)
                if ((line.top < 104 && line.bottom > 104) || (line.top < top && line.bottom > top))
                    canvas.fill_rect(0, line.top, 684, line.bottom - line.top + 1, 15);
            clear_cut_note(page, top);
            if (live) reading_header(true);
            else header(document.metadata().title, 0, "", 660, &body);
        } else {
            canvas.clear();
            header(tr("阅读"), Back, tr("设置"));
        }
        canvas.fill_rect(0, top, 684, 1216 - top, 15);
        return true;
    }
    void draw_reading_settings();
    void draw_refresh() {
        if (refresh_from_settings) { draw_reading_settings(); return; }
        view = View::Refresh;
        if (!panel_background(502 - panel_strip)) return;
        tabs(502, Refresh);
        const auto &values = edit_snapshot.config.settings;
        if (picco()) {
            constexpr int row_height = 84;
            int y = 602;
            const auto radio_row = [&](int id, const char* label, const char* hint, bool selected) {
                text(tr(label), 36, y + 12, 26, 480);
                text(tr(hint), 36, y + 48, 20, 520, 3);
                ring(631, y + row_height / 2, 16, 2, selected ? kPiccoSelect : 6);
                if (selected) ring(631, y + row_height / 2, 8, 9, kPiccoSelect);
                dotted_rule(36, 647, y + row_height - 2);
                hits.push_back({24, y, 636, row_height, id});
                y += row_height;
            };
            const auto nav_row = [&](int id, const std::string& label, const std::string& value) {
                text(label, 36, top_for_middle(ui, 26, y + row_height / 2), 26, 360);
                const int w = std::min(220, text_width(value, 22));
                text(value, (id ? 610 : 648) - w, top_for_middle(ui, 22, y + row_height / 2), 22, w, 3);
                if (id) ui_icon(ui_icons::kCaretRight, 638, y + row_height / 2, 1);
                dotted_rule(36, 647, y + row_height - 2);
                if (id) hits.push_back({24, y, 636, row_height, id});
                y += row_height;
            };
            radio_row(RefreshClear, "清晰", "每页执行全刷，减少残影", values.refresh_preset == "clear");
            radio_row(RefreshBalanced, "均衡", "灰阶更新，定期全刷", values.refresh_preset == "balanced");
            radio_row(RefreshFast, "快速", "优先响应速度，可能更易留痕", values.refresh_preset == "fast");
            nav_row(values.refresh_preset == "clear" ? 0 : RefreshInterval, tr("自动全刷间隔"),
                    values.refresh_preset == "clear" ? std::string(tr("每页")) : refresh_interval_label(values));
            nav_row(PageEffects, tr("翻页效果"), "");
            nav_row(FullRefresh, tr("立即全刷"), "");
            return;
        }
        choice(RefreshClear, tr("清晰"), tr("每页执行全刷，减少残影"), 616, values.refresh_preset == "clear");
        choice(RefreshBalanced, tr("均衡"), tr("灰阶更新，定期全刷"), 752, values.refresh_preset == "balanced");
        choice(RefreshFast, tr("快速"), tr("优先响应速度，可能更易留痕"), 884, values.refresh_preset == "fast");
        button(FullRefresh, tr("立即全刷"), 36, 1020, 294, 96);
        button(PageEffects, tr("翻页效果"), 354, 1020, 294, 96);
        if (values.refresh_preset == "clear") note(tr("自动全刷间隔：每页"), 1150);
        else {
            text(tr("自动全刷间隔"), 36, 1150, 24, 360);
            const auto interval = refresh_interval_label(values) + " ›";
            const int interval_width = text_width(interval, 24);
            text(interval, 660 - interval_width, 1150, 24, interval_width);
            hits.push_back({24, 1128, 636, 88, RefreshInterval});
        }
    }
    void draw_page_effects() {
        view = View::PageEffects;
        hits.clear(); canvas.clear(); header(tr("翻页效果"), Back, refresh_from_settings ? tr("阅读") : tr("刷新"));
        text(tr("实验功能 · 本次启动有效"), 36, 144, 26, 612, 3);
        for (int index = 0; index < static_cast<int>(std::size(page_effect_choices)); ++index) {
            const auto& option = page_effect_choices[index];
            choice(EffectOff + index, tr(option.title), tr(option.description),
                   220 + index * 136, page_effect == option.effect);
        }
        wrapped(tr("仅用于正文非全刷更新。清晰模式每页全刷，不播放效果。"), 36, 936, 612, 25, 3);
        wrapped(tr("效果、残影和灰阶均待真机验证。按全刷键可清理当前画面。"), 36, 1040, 612, 25, 3);
    }
    void draw_refresh_confirm() {
        draw_refresh();
        if (view == View::Error) return;
        view = View::RefreshConfirm;
        hits.clear();
        if (has_book() && !refresh_from_settings) header(document.metadata().title, 0, "", 660, &body);
        else header(tr("阅读"), 0);
        if (picco()) {
            picco_dialog(tr("改用快速刷新？"), "", "", tr("快速模式可能减少灰阶或更易留下残影。可随时按 K2 全刷当前画面。"),
                         {RefreshAccept, tr("改用快速")},
                         {Back, trf("保持{mode}", {{"mode", refresh_name(edit_snapshot.config.settings)}})},
                         true, tr("确认前保留当前刷新模式。"));
            return;
        }
        canvas.fill_rect(0, 752, 684, 464, 15);
        canvas.line(0, 752, 683, 752, 1, 3);
        text(tr("改用快速刷新？"), 36, 788, 32, 612, 1, true);
        wrapped(tr("快速模式可能减少灰阶或更易留下残影。可随时按 K2 全刷当前画面。"), 36, 858, 612, 26);
        note(tr("确认前保留当前刷新模式。"), 996);
        button(Back, trf("保持{mode}", {{"mode", refresh_name(edit_snapshot.config.settings)}}), 24, 1080, 306, 96);
        button(RefreshAccept, tr("改用快速"), 354, 1080, 306, 96, true);
    }
    void draw_interval() {
        view = View::RefreshInterval;
        hits.clear(); canvas.clear(); header(tr("自动全刷间隔"), Back, refresh_from_settings ? tr("阅读") : tr("刷新"));
        text(trf("{mode}模式", {{"mode", refresh_name(draft)}}), 36, 170, 32, 612, 1, true);
        wrapped(tr("局部刷新指定页数后，下一页全刷。间隔越短，清理残影越频繁。按 K2 可立即全刷。"), 36, 246, 612, 26);
        constexpr int stepper_top = 440, ten_step_top = 560, stepper_height = 96, value_size = 34;
        constexpr int value_middle = (stepper_top + ten_step_top + stepper_height) / 2;
        const int pages = refresh_interval(draft);
        button(IntervalLess, "−", 36, stepper_top, 120, stepper_height);
        center(refresh_interval_label(draft), 168, top_for_middle(ui, value_size, value_middle), 348, value_size);
        button(IntervalMore, "+", 528, stepper_top, 120, stepper_height);
        if (pages > 0) button(IntervalLessTen, "−10", 36, ten_step_top, 120, stepper_height);
        else disabled_button("−10", 36, ten_step_top, 120, stepper_height);
        if (pages < ReaderSettings::max_full_refresh_pages) button(IntervalMoreTen, "+10", 528, ten_step_top, 120, stepper_height);
        else disabled_button("+10", 528, ten_step_top, 120, stepper_height);
        note(trf("可设为 0 至 {max} 页，0 表示不自动全刷。", {{"max", std::to_string(ReaderSettings::max_full_refresh_pages)}}), 702);
        button(Back, tr("取消"), 24, 1080, 306, 96);
        button(IntervalSave, tr("保存间隔"), 354, 1080, 306, 96, true);
    }
    static constexpr int settings_pitch = 104;
    static const std::uint8_t* settings_icon(int id) {
        switch (id) {
        case Import: return ui_icons::kWifi;
        case SyncSettings: return ui_icons::kRefresh;
        case LanguageTimezoneSettings: return ui_icons::kGlobe;
        case Refresh: return ui_icons::kFont;
        case InputSettings: return ui_icons::kKeys;
        case PowerSettings: return ui_icons::kSleep;
        case StorageSettings: return ui_icons::kStorage;
        case UpdateOpen: return ui_icons::kUpdate;
        case Help: return ui_icons::kDictionary;
        case About: return ui_icons::kInfo;
        default: return nullptr;
        }
    }
    void settings_row(int id, const std::string &title, const std::string &value, int y, std::uint8_t rule = 12,
                      int height = 132) {
        (void)rule;
        const int lift = (132 - height) / 2;
        const auto* icon = settings_icon(id);
        const int left = icon ? 100 : 36;
        if (icon) ui_icon(icon, 56, y + height / 2, 1);
        text(title, left, y + 20 - lift, 28, 590 - left, 1, true);
        text(value, left, y + 70 - lift, 24, 590 - left, 3);
        dotted_rule(left, 647, y + height - 2);
        if (!id) return;
        ui_icon(ui_icons::kCaretRight, 628, y + height / 2, 3);
        hits.push_back({24, y, 636, height, id});
    }
    bool wifi_enabled() const {
        if (portal_live || network_worker_id || update_worker_id) return true;
        if (bookmark_job) return false;
        const auto cfg = store.load_settings();
        return cfg.diagnostics.empty() && cfg.settings.wifi_enabled;
    }
    std::string quoted_name(const std::string& name) const {
        if (settings.language == i18n::Language::Vietnamese) return "«" + name + "»";
        return settings.language == i18n::Language::English ? "\"" + name + "\"" : "「" + name + "」";
    }
    bool wifi_online() const {
        return wifi_status.phase == WifiPhase::Connected || wifi_status.phase == WifiPhase::Clock ||
               wifi_status.phase == WifiPhase::Request;
    }
    std::string wifi_summary() const {
        if (!wifi_enabled()) return tr("Wi-Fi 已关闭");
        if (portal_live && !portal_station) return portal_closing ? tr("正在结束…") : tr("设备热点已开启");
        switch (wifi_status.phase) {
        case WifiPhase::Connecting:
            return wifi_status.ssid.empty() ? tr("正在连接…") : trf("正在连接{network}", {{"network", quoted_name(wifi_status.ssid)}});
        case WifiPhase::Clock:
        case WifiPhase::Request:
        case WifiPhase::Connected: return trf("已连接{network}", {{"network", quoted_name(wifi_status.ssid)}});
        case WifiPhase::Hotspot: return tr("设备热点已开启");
        case WifiPhase::Closing: return tr("正在结束…");
        default: return tr("未连接");
        }
    }
    std::string network_label(std::string_view pinned_ssid) const {
        if (wifi_online()) return trf("已连接{network}", {{"network", quoted_name(wifi_status.ssid)}});
        return pinned_ssid.empty() ? tr("自动") : tr("指定 ") + std::string(pinned_ssid);
    }
    std::string network_label() const {
        if (wifi_online()) return network_label("");
        std::optional<provision::SavedWifi> pinned;
        std::string detail;
        if (!provision::load_selected_network(root, pinned, detail)) return tr("配置无效");
        return network_label(pinned ? pinned->ssid : "");
    }
    WifiTargets wifi_targets(std::string& problem, bool automatic = false) const {
        WifiTargets targets;
        std::vector<provision::SavedWifi> saved;
        std::optional<provision::SavedWifi> pinned;
        std::string detail;
        if (!provision::load_networks(root, saved, detail) || !provision::load_selected_network(root, pinned, detail))
            problem = tr("网络配置无效，请检查 PicoPage/network.toml。");
        else if (saved.empty()) problem = tr("还没有保存 Wi-Fi 网络，请先在 Wi-Fi 设置中添加。");
        else if (pinned && !automatic) targets.networks.push_back(*pinned);
        else {
            targets.automatic = true;
            targets.networks.assign(saved.begin(), saved.end());
        }
        return targets;
    }
    void wifi_link(int y) {
        text(tr("Wi-Fi 状态 ›"), 432, y, 24, 216);
        hits.push_back({420, y - 12, 240, 52, WifiSettings});
    }
    void draw_wifi();
    bool clock_running() const { return wifi_worker && wifi_kind == WifiOperation::Kind::Clock; }
    void start_clock_sync();
    bool wifi_free(bool allow_link = false) {
        if (wifi_worker || portal_live || active_network) wifi_notice = tr("请先结束当前任务。");
        else if (!wifi_enabled()) wifi_notice = tr("请先打开 Wi-Fi。");
        else if (!allow_link && (network::live(manual_hold) || wifi_online())) wifi_notice = tr("请先断开 Wi-Fi。");
        else return true;
        return false;
    }
    void start_wifi(WifiOperation::Kind kind, WifiTargets targets, network::Hold& hold) {
        network::release(hold);
        hold = std::make_shared<std::atomic_bool>(false);
        wifi_worker = ++wifi_sequence;
        if (&hold == &manual_hold) manual_target = targets;
        wifi_kind = kind;
        if (kind == WifiOperation::Kind::Clock) clock_from_sync = view == View::Sync;
        wifi_request = WifiOperation{kind, wifi_worker, std::move(targets), hold};
        wifi_notice.clear();
    }
    void connect_wifi() {
        std::string problem;
        if (wifi_free(true)) {
            auto targets = wifi_targets(problem);
            if (targets.networks.empty()) wifi_notice = problem;
            else start_wifi(WifiOperation::Kind::Connect, std::move(targets), manual_hold);
        }
        draw_wifi(); overlay();
    }
    void scan_wifi() {
        if (wifi_free()) {
            wifi_page = WifiPage::Add;
            wifi_nearby.clear();
            wifi_scanned = false;
            wifi_add_page = 0;
            start_wifi(WifiOperation::Kind::Scan, {}, wifi_hold);
        }
        draw_wifi(); overlay();
    }
    void join_wifi() {
        entry.field = TextEntry::Field::None;
        join_unsaved = false;
        join_failure = LinkFailure::Other;
        wifi_page = WifiPage::JoinFailed;
        if (!provision::valid_wifi(join_draft)) join_error = tr("网络名称或密码的格式不正确。");
        else if (!wifi_free()) join_error = std::exchange(wifi_notice, std::string());
        else {
            WifiTargets targets;
            targets.networks.push_back(join_draft);
            start_wifi(WifiOperation::Kind::Join, std::move(targets), wifi_hold);
            join_link = true;
            wifi_page = WifiPage::Joining;
        }
        draw_wifi(); overlay();
    }
    void leave_join(WifiPage page) {
        std::fill(join_draft.password.begin(), join_draft.password.end(), '\0');
        join_draft = {};
        entry = {};
        wifi_page = page;
    }
    void join_complete(const std::string& error, LinkFailure failure) {
        join_unsaved = false;
        if (!error.empty()) {
            join_error = error; join_failure = failure == LinkFailure::None ? LinkFailure::Other : failure;
            wifi_page = WifiPage::JoinFailed;
            return;
        }
        std::string detail;
        if (!provision::save_network_edit(root, join_draft, false, std::time(nullptr), detail)) {
            join_error.clear(); join_failure = LinkFailure::Other; join_unsaved = true;
            wifi_page = WifiPage::JoinFailed;
            return;
        }
        refresh_badge_config();
        std::fill(join_draft.password.begin(), join_draft.password.end(), '\0');
        join_draft.password.clear();
        wifi_page = WifiPage::Joined;
    }

    static constexpr int keyboard_top = 796;
    static constexpr RefreshRegion entry_field_region{0, 104, 684, 416}, entry_keys_region{0, keyboard_top, 684, 1216 - keyboard_top};
    enum class KeyKind { Character, Shift, Backspace, Letters, Digits, Symbols, Enter };
    struct Key {
        std::string label, text;
        KeyKind kind;
        int x, y, w, h;
    };
    bool entry_url() const { return entry.field == TextEntry::Field::Endpoint; }
    bool entry_secret() const {
        return entry.field == TextEntry::Field::WifiPassword || entry.field == TextEntry::Field::Password;
    }
    std::size_t entry_limit() const {
        switch (entry.field) {
        case TextEntry::Field::WifiName: return 32;
        case TextEntry::Field::WifiPassword: return 64;
        case TextEntry::Field::Endpoint: return 1024;
        default: return 256;
        }
    }
    bool entry_ready() const {
        if (entry.field == TextEntry::Field::WifiPassword)
            return entry.value.empty() ? !join_secured
                                       : entry.value.size() >= 8 && provision::valid_wifi({"-", entry.value});
        if (entry.field == TextEntry::Field::WifiName) return !entry.value.empty();
        return true;
    }
    std::vector<Key> keyboard() const;
    void draw_entry();
    void open_entry(TextEntry::Field field, const std::string& value) {
        entry = {};
        entry.field = field;
        entry.value = value;
        draw_entry(); overlay();
    }
    bool key_input(const AppInput& input);
    void flush_entry() {
        if (view != View::TextEntry || display.busy() || (!entry.field_dirty && !entry.keys_dirty)) return;
        const bool field = entry.field_dirty, keys = entry.keys_dirty || entry.enter_key_drawn_enabled != entry_ready();
        draw_entry();
        display.present({{"ui", 0, 0, ++ui_sequence}, {}, FramePurpose::Overlay, RefreshIntent::Content,
                         field && keys ? RefreshRegion{0, 104, 684, 1112} : field ? entry_field_region : entry_keys_region});
    }
    void entry_done();
    enum class UpdatePage { Home, Checking, Notes, Schema, Downloading, Failed, Ready, Result };
    struct NoteLine {
        std::u32string text;
        std::vector<bool> bold;
        int size = 26, indent = 0, gap = 0;
        bool bullet = false;
        std::size_t block_rows = 0;
    };
    update::State update_state;
    UpdatePage update_page = UpdatePage::Home, notes_return = UpdatePage::Home;
    std::optional<UpdateOperation> update_request;
    network::Hold update_hold;
    std::uint64_t update_sequence = 0, update_request_id = 0, update_worker_id = 0;
    bool update_cancelling = false, update_ready = false, update_rolled_back = false, battery_charging = false;
    bool update_layout_supported = true;
    bool update_fresh = false;
    bool update_confirming = false;
    UpdateFailure update_failure = UpdateFailure::None;
    enum class CheckStage : std::uint8_t { None, Wifi, Internet, Server };
    struct CheckResult {
        CheckStage stage = CheckStage::None;
        std::string ssid, note, body;
    };
    CheckResult update_check;
    std::uint32_t update_bytes = 0;
    int update_step = 0;
    std::string update_notice, update_from, update_to, running_version = firmware_version();
    std::vector<NoteLine> note_lines;
    std::vector<std::size_t> note_starts;
    std::size_t note_page = 0;
    i18n::Language note_layout_language = i18n::Language::SimplifiedChinese;
    int note_layout_first_top = 0;
    static constexpr int notes_top = 132, notes_first_top = 184, notes_bottom = 984;
    void load_update_state() {
        std::string cached;
        update_state = {};
        update_fresh = false;
        if (update_layout_supported && card_available && store.load_cache(update::state_cache, update::state_limit, cached) == StoreStatus::Ok)
            update::decode_state(cached, update_state);
    }
    bool save_update_state() {
        const auto encoded = update::encode_state(update_state);
        return card_available && !encoded.empty() && store.save_cache(update::state_cache, encoded) == StoreStatus::Ok;
    }
    update::Offer update_offer() const {
        return update_layout_supported && update_state.manifest
            ? update::evaluate(*update_state.manifest, running_version, update_state.skipped) : update::Offer::Current;
    }
    static bool update_installable(update::Offer offer) {
        return offer == update::Offer::Newer || offer == update::Offer::NewerSchema || offer == update::Offer::Development;
    }
    bool update_waiting() const { return update_request || update_worker_id; }
    std::string update_battery_block() const {
        if (battery_charging || (battery_percent && *battery_percent >= 20)) return {};
        return battery_percent ? trf("电量 {percent}%。充电或电量到 20% 以上再安装。", {{"percent", std::to_string(*battery_percent)}})
                               : tr("电量未知。请确认设备正在充电后再安装。");
    }
    std::string update_block() const {
        if (const auto battery = update_battery_block(); !battery.empty()) return battery;
        if (active_network || portal_live || wifi_worker || content_loading || foreground_job || save_job || bookmark_job)
            return tr("请先结束正在进行的同步、传书或书籍加载。");
        return {};
    }
    static int note_line_height(int size) { return size * 31 / 20; }
    void layout_notes(const update::Manifest* manifest, int first_top);
    void draw_note_lines(std::size_t screen, int top, int bottom = 0) {
        const auto begin = note_starts[screen];
        const auto end = screen + 1 < note_starts.size() ? note_starts[screen + 1] : note_lines.size();
        int y = top;
        for (auto i = begin; i < end; ++i) {
            const auto& line = note_lines[i];
            if (i != begin && line.block_rows) y += line.gap;
            if (bottom && y + note_line_height(line.size) > bottom) { text("…", 36, y, 24, 612, 3); return; }
            ui.set_pixel_size(line.size);
            const int baseline = y + ui.metrics().ascender;
            if (line.bullet && line.block_rows) ui.draw(canvas, ui.contains(U'•') ? U'•' : U'·', 36, baseline, 1);
            int x = 36 + line.indent;
            for (std::size_t k = 0; k < line.text.size(); ++k) {
                ui.draw(canvas, line.text[k], x, baseline, 1, line.bold[k]);
                x += ui.advance(line.text[k]);
            }
            y += note_line_height(line.size);
        }
        if (bottom && end < note_lines.size()) text("…", 36, y, 24, 612, 3);
    }
    std::string update_stage(const std::string& version) const {
        return version.find("-beta.") != std::string::npos ? tr("测试版") : version.find("-rc.") != std::string::npos ? tr("候选版") : tr("正式版");
    }
    std::string update_checked() const {
        const auto day = recent_date(update_state.checked_at);
        if (day.empty()) return tr("上次检查时间未知");
        return tr("上次检查 ") + day + " " + reading_footer::clock(update_state.checked_at, settings.timezone_offset_minutes);
    }
    void update_head(const std::string& label, const std::string& version, const std::string& detail = "") {
        text(label, 36, 136, 24, 612, 3);
        text(version, 36, 176, version.size() > 18 ? 32 : 44, 612, 1, true);
        if (!detail.empty()) text(detail, 36, 244, 24, 612, 3);
    }
    void update_steps(int active) {
        static constexpr const char* names[] = {"1 下载", "2 校验", "3 重启"};
        outline(36, 452, 612, 72);
        for (int i = 0; i < 3; ++i) {
            const int x = 36 + i * 204;
            if (i) canvas.line(x, 452, x, 523, 1, 2);
            if (i == active) outline(x, 452, 204, 72, 5);
            center(std::string(tr(names[i])) + (i >= active ? "" : ui.contains(U'✓') ? " ✓" : tr(" 完成")), x, 474, 204, 24,
                   i == active ? 1 : 3, i == active);
        }
    }
    int update_sheet(int top, const std::string& title) {
        hits.clear();
        if (picco()) {
            fade_canvas();
            canvas.fill_rect(0, top, 684, 1216 - top, 15);
            rounded_rect(0, top, 684, 1216 - top + 40, 28, 2, kPiccoCard, false);
            ring(60, top + 60, 24, 2, 3);
            center("!", 40, top_for_middle(ui, 26, top + 60, true), 40, 26, 3, true);
            text(title, 100, top + 42, 30, 548, 1, true);
            return top + 112;
        }
        canvas.fill_rect(0, top, 684, 1216 - top, 15);
        canvas.line(0, top, 683, top, 1, 3);
        canvas.fill_rect(36, top + 36, 48, 48, 1);
        center("!", 36, top + 42, 48, 32, 15, true);
        text(title, 100, top + 42, 32, 548, 1, true);
        return top + 112;
    }
    void update_install_button(int y, update::Offer offer) {
        const auto label = offer == update::Offer::Development ? tr("换成发布构建") : tr("下载并安装");
        if (update_installable(offer) && update_block().empty())
            button(UpdateStart, label, 24, y, 636, 96, offer != update::Offer::Development);
        else {
            disabled_button(label, 24, y, 636, 96);
            if (update_installable(offer)) {
                outline(24, y, 636, 96);
                hits.push_back({24, y, 636, 96, UpdateStart});
            }
        }
    }
    enum class CellState : std::uint8_t { Done, Active, Failed, Waiting };
    void check_cell(int x, int y, const char* label, CellState state, const std::string& value, const std::string& note = "") {
        static constexpr int w = 196, h = 176;
        const std::uint8_t ink = state == CellState::Waiting ? 5 : 1;
        outline(x, y, w, h, state == CellState::Failed ? 3 : 2, ink);
        if (state == CellState::Failed) {
            canvas.fill_rect(x + w - 44, y + 14, 30, 30, 1);
            center("!", x + w - 44, y + 14, 30, 24, 15, true);
        }
        text(label, x + 20, y + 20, 24, state == CellState::Failed ? w - 72 : w - 40, ink);
        text(value, x + 20, y + 68, 28, w - 40, ink, true);
        if (!note.empty()) text(note, x + 20, y + 126, 24, w - 40, ink);
    }
    void check_cells(int y, CheckStage failed, const std::string& ssid, const std::string& note) {
        const bool wifi = failed == CheckStage::Wifi, internet = failed == CheckStage::Internet;
        check_cell(36, y, "Wi-Fi", wifi ? CellState::Failed : CellState::Done, wifi ? tr("未连接") : tr("已连接"), wifi ? note : ssid);
        if (wifi) check_cell(244, y, tr("互联网"), CellState::Waiting, tr("未进行"));
        else check_cell(244, y, tr("互联网"), internet ? CellState::Failed : CellState::Done, internet ? note : tr("正常"));
        if (failed != CheckStage::Server) check_cell(452, y, tr("更新服务器"), CellState::Waiting, tr("未进行"));
        else check_cell(452, y, tr("更新服务器"), CellState::Failed, tr("异常"), note);
    }
    std::string update_checked_at() const {
        const auto checked = update_checked();
        return checked.rfind(tr("上次检查 "), 0) == 0 ? checked.substr(std::string(tr("上次检查 ")).size()) : "";
    }
    void draw_update_home(update::Offer offer, int preview_bottom = 700);
    void draw_update();
    void update_begin(UpdateOperation::Kind kind);
    void update_cancel() {
        network::release(update_hold);
        update_confirming = false;
        if (update_request) {
            update_request.reset();
            update_request_id = 0;
            update_page = UpdatePage::Home;
        } else if (update_worker_id) update_cancelling = true;
    }
    void update_progress(std::uint64_t id, std::uint32_t bytes) {
        if (!id || id != update_worker_id || id != update_request_id || update_cancelling || display.busy() ||
            view != View::Update || update_page != UpdatePage::Downloading || !update_state.manifest) return;
        const auto total = update_state.manifest->size;
        const int step = bytes >= total ? 21 : static_cast<int>(20ull * bytes / total);
        if (step == update_step) return;
        update_step = step;
        update_bytes = bytes;
        draw_update();
        display.present({{"ui", 0, 0, ++ui_sequence}, {}, FramePurpose::Overlay, RefreshIntent::Content,
                         step == 21 ? std::nullopt : std::optional<RefreshRegion>(RefreshRegion{0, 300, 684, 124})});
    }
    void update_complete(std::uint64_t id, UpdateFailure failure, int status, const std::string& body, const std::string& detail,
                         LinkFailure link, const std::string& ssid);
    void update_boot() {
        load_update_state();
        if (update_state.pending_to.empty()) return;
        update_from = update_state.pending_from;
        update_to = update_state.pending_to;
        update_rolled_back = running_version != update_to;
        update_page = UpdatePage::Result;
        note_lines.clear(); note_page = 0;
        draw_update();
    }
    void update_open() {
        if (view != View::Settings || !bookmark_io_ready()) return;
        message.clear(); update_notice.clear();
        if (update_check.stage != CheckStage::None) update_notice = update_check.body;
        if (!update_waiting()) {
            if (!update_ready && !update_fresh) load_update_state();
            update_page = UpdatePage::Home;
            note_lines.clear(); note_page = 0;
        }
        draw_update(); overlay();
    }
    bool update_control(int id);
    void draw_installing() {
        view = View::PowerOff;
        hits.clear(); canvas.clear();
        text(tr("正在安装"), 72, 430, 24, 540, 3);
        text(update_to, 72, 474, update_to.size() > 18 ? 34 : 48, 540, 1, true);
        canvas.line(72, 566, 611, 566, 1, 3);
        text(tr("请勿断电"), 72, 598, 34, 540, 1, true);
        wrapped(tr("屏幕会停在这一页，直到新固件画出首屏。如果安装没有完成，设备会自动回到原来的版本。"), 72, 664, 540, 26);
    }
    void draw_settings();
    void draw_language_timezone_settings();
    void draw_language_settings();
    bool save_language(const SettingsSnapshot& snapshot, i18n::Language language, bool onboarding_pending = false);
    void open_timezone_settings();
    void draw_timezone_settings();
    void save_timezone(int offset_minutes);
    static constexpr std::size_t timezones_per_screen = 6;
    static constexpr std::size_t timezone_screens = (clock_time::timezones.size() + timezones_per_screen - 1) / timezones_per_screen;
    std::size_t timezone_screen = 0;
    void draw_about() {
        view = View::About;
        hits.clear(); canvas.clear(); header(tr("关于"), Back, tr("设置"));
        text(kProductName, 36, 144, 44, 612, 1, true);
        text(tr("基于 Pico Page（wulu，GPL-3.0）"), 36, 206, 22, 612, 3);
        canvas.line(24, 256, 660, 256, 1, 2);
        value_row(0, tr("版本"), "", firmware_version(), 256, 70);
        value_row(0, tr("硬件"), "", hardware_name(), 326, 70);
        value_row(0, tr("作者"), "", "ocean1791 · wulu", 396, 70);
        value_row(0, tr("项目主页"), "", kForkHome, 466, 70);
        graphics::draw_qr(canvas, std::string("https://") + kForkHome, 36, 572, 224);
        text(tr("扫码打开项目主页"), 284, 594, 28, 364, 1, true);
        wrapped(tr("查看介绍和字体下载。"), 284, 642, 364, 22, true, 3);
        text(tr("第三方组件"), 36, 840, 22, 612, 3);
        canvas.line(24, 876, 660, 876, 1, 2);
        value_row(0, tr("epdiy 显示驱动"), "", "LGPL-3.0-or-later", 876, 64);
        value_row(0, tr("内置正文字体"), "", "OFL 1.1", 940, 64);
        text(tr("GPL-3.0+ · 含 ESP-IDF 链接许可"), 36, 1036, 22, 612, 3);
        footer_bar(notice());
    }
    void help_regions(int x, int y, int width, int height) {
        const int left = width * 205 / 684, right = width * 479 / 684, foot = height * footer_top / 1216;
        const int device = width * reading_footer::device_left / 684;
        const std::array<Hit, 5> zones{{{x, y, left, foot, HelpPrevious},
            {x + left, y, right - left, foot, HelpTools}, {x + right, y, width - right, foot, HelpNext},
            {x, y + foot, device, height - foot, HelpPosition}, {x + device, y + foot, width - device, height - foot, HelpDevice}}};
        draw_turn_regions(x, y, width, foot, help_zone, 9);
        for (const auto& zone : zones) {
            const bool hidden = help_page == 3 && ((zone.id == HelpPosition && help_position == 4) ||
                (zone.id == HelpDevice && help_device == 2));
            if (zone.id >= HelpPosition)
                canvas.fill_rect(zone.x, zone.y, zone.w, zone.h, zone.id == help_zone && !hidden ? 1 : 15);
            hits.push_back(zone);
        }
        canvas.line(x, y + foot, x + width, y + foot, 9, 2);
        canvas.line(x + device, y + foot, x + device, y + height, 9, 2);
        outline(x, y, width, height);
    }
    void draw_help_demo();
    void draw_help() {
        view = View::Help;
        hits.clear(); canvas.clear(); header(tr("使用说明"), Back, help_from_settings ? tr("设置") : tr("书库"));
        const auto& page = kHelpPages[help_page];
        if (help_page == 3) { draw_help_demo(); return; }
        text(tr(page.title), 36, 144, 34, 612, 1, true);
        text(std::string(kProductName) + " · " + firmware_version(), 36, 204, 22, 612, 3);
        if (help_page == 2) { draw_help_demo(); return; }
        int body_height = 0;
        for (const auto& section : page.sections) body_height += wrapped(tr(section.body), 36, 0, 612, 26, false);
        const int bottom = help_page == 0 ? 980 : help_page == 1 ? 1034 : 1100;
        const bool compact_sections = 276 + body_height + static_cast<int>(page.sections.size()) * 84 - 36 > bottom;
        const int title_height = compact_sections ? 40 : 48, section_gap = compact_sections ? 12 : 36;
        int y = compact_sections ? 244 : 276;
        for (const auto& section : page.sections) {
            text(tr(section.title), 36, y, 28, 612, 1, true);
            y += title_height;
            y += wrapped(tr(section.body), 36, y, 612, 26);
            y += section_gap;
        }
        if (help_page == 0) {
            value_row(OnboardingReplay, tr("重新观看开机引导"), "", "", 1000, 82);
        }
        if (help_page == 1) text(tr("下一屏可直接点按试一试"), 36, 1058, 24, 612, 3);
        footer_bar("", help_page, kHelpPages.size());
    }
    std::vector<std::string> lock_screens;
    std::size_t lock_screen_page = 0;
    std::string lock_screen_error, custom_notice;
    std::string custom_rotation_name, custom_rotation_shown;
    std::chrono::steady_clock::time_point custom_retry_at{};
    std::optional<std::chrono::steady_clock::time_point> custom_sleep_deadline;
    std::unique_ptr<std::uint8_t, decltype(&std::free)> sleep_wait_footer{nullptr, &std::free};
    bool sleep_wait_restore_pending = false;
    View sleep_wait_view = View::Library;
    static constexpr unsigned kCustomPrepareAttempts = 3;
    unsigned custom_prepare_attempts = 0;
    bool custom_prepare_finished = false, custom_sleep_attempted = false, custom_notice_pending = false;
    std::unique_ptr<graphics::Canvas> custom_sleep_image;
    void list_lock_screens() {
        abandon_content();
        if (counting_job) counting_job->cancel();
        if (cover_job) cover_job->cancel();
        const auto request_storage = std::make_unique<ContentJob::Request>(); auto& request = *request_storage;
        request.kind = ContentJob::Kind::LockScreenList;
        request.root = root; request.generation = foreground_generation;
        pending_content = std::move(request);
        loading(tr("正在读取休眠图片"));
    }
    void preview_lock_screen() {
#ifdef ESP_PLATFORM
        if (draft.sleep_overlay && (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < 342U * 1216 + 768U * 1024 ||
            heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) < 342U * 1216)) {
            draw_power(tr("预览内存不足，请稍后重试。")); overlay(); return;
        }
#endif
        abandon_content();
        if (counting_job) counting_job->cancel();
        if (cover_job) cover_job->cancel();
        const auto request_storage = std::make_unique<ContentJob::Request>(); auto& request = *request_storage;
        request.kind = ContentJob::Kind::LockScreenPreview; request.root = root;
        request.sleep_image = draft.sleep_image; request.sleep_overlay = draft.sleep_overlay;
        request.generation = foreground_generation;
        if (draft.sleep_overlay) request.lock_background = std::make_shared<graphics::Canvas>(canvas);
        pending_content = std::move(request);
        loading(tr("正在准备图片预览"));
    }
    void draw_lock_screens() {
        view = View::LockScreens;
        hits.clear(); canvas.clear(); header(tr("自定义休眠图片"), Back, tr("休眠"));
        const bool pending = draft.sleep_image != edit_snapshot.config.settings.sleep_image ||
                             draft.sleep_screen != edit_snapshot.config.settings.sleep_screen;
        const char* state = pending ? tr("待保存") : tr("当前");
        file_choice(SleepRotation, tr("按文件名轮播"), tr("每次休眠使用下一张图片"), 120, draft.sleep_image.empty(),
                    draft.sleep_image.empty() ? state : nullptr);
        text("LockScreens/ · PNG / JPEG", 36, 262, 24, 612, 3);
        const auto pages = std::max<std::size_t>(1, (lock_screens.size() + 5) / 6);
        lock_screen_page = std::min(lock_screen_page, pages - 1);
        for (std::size_t i = lock_screen_page * 6; i < lock_screens.size() && i < (lock_screen_page + 1) * 6; ++i) {
            const bool selected = draft.sleep_image == lock_screens[i];
            file_choice(LockScreenBase + static_cast<int>(i), lock_screens[i], "", 300 + static_cast<int>(i % 6) * 90,
                        selected, selected ? state : nullptr);
        }
        if (lock_screens.empty()) note(lock_screen_error.empty() ? tr("请将图片放入 TF 卡 LockScreens/ 目录。") : lock_screen_error, 380);
        button(SleepRefresh, tr("重新读取"), 36, 980, 280, 88);
        button(Back, tr("完成"), 340, 980, 308, 88, true);
        footer_bar(tr("返回后保存设置"), lock_screen_page, pages);
    }
    bool cancel_custom_preparation() {
        if (!counting_job || counting_job->request.kind != ContentJob::Kind::LockScreen || counting_job->done()) return false;
        counting_job->cancel();
        return true;
    }
    void present_sleep_wait_footer() {
        display.present({{"ui", 0, 0, ++ui_sequence}, {}, FramePurpose::Overlay,
            RefreshIntent::Content, RefreshRegion{0, footer_top, 684, 1216 - footer_top}});
    }
    void restore_sleep_wait() {
        if (view != sleep_wait_view) {
            sleep_wait_footer.reset();
            sleep_wait_restore_pending = false;
            return;
        }
        if (!sleep_wait_footer || display.busy()) return;
        if ((view == View::Sync && sync_subtab == SyncSubtab::Clock) ||
            (view == View::WifiSettings && wifi_kind == WifiOperation::Kind::Clock)) {
            sleep_wait_footer.reset();
            sleep_wait_restore_pending = false;
            if (view == View::Sync) draw_sync();
            else draw_wifi();
            overlay();
            return;
        }
        std::memcpy(canvas.data() + 342 * footer_top, sleep_wait_footer.get(), kSleepWaitFooterBytes);
        sleep_wait_footer.reset();
        present_sleep_wait_footer();
    }
    void show_sleep_wait() {
        if (display.busy() || sleep_wait_footer) return;
#ifdef ESP_PLATFORM
        if (heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) < kSleepWaitFooterBytes + 64U * 1024) return;
#endif
        sleep_wait_footer.reset(static_cast<std::uint8_t*>(std::malloc(kSleepWaitFooterBytes)));
        if (!sleep_wait_footer) return;
        sleep_wait_view = view;
        std::memcpy(sleep_wait_footer.get(), canvas.data() + 342 * footer_top, kSleepWaitFooterBytes);
        canvas.fill_rect(0, footer_top, 684, 1216 - footer_top, 15);
        text(tr("正在准备休眠，按电源键取消"), 36, footer_top + 28, 24, 612, 1);
        present_sleep_wait_footer();
    }
    bool custom_prepare_due() const {
        return settings.sleep_screen == "custom" && !custom_prepare_finished &&
               custom_prepare_attempts < kCustomPrepareAttempts &&
               std::chrono::steady_clock::now() >= custom_retry_at && card_available && !usb_prepared &&
               !portal_live && !portal_requested && usb_action != UsbTransferAction::Start &&
               !sleep_cover_deadline && !power_menu_wait && !active_network && !network_worker_id &&
               !display.busy() && !content_loading && !foreground_job && !pending_content && !counting_job &&
               !body_images_pending && !inline_image_pending && !session.needs_save() && !save_job && !bookmark_job && !cover_job && !image_warm_job &&
               (view == View::Library || view == View::Reading || view == View::Settings || view == View::PowerSettings);
    }
    void prepare_custom_sleep(bool sleeping);
    void draw_power(const std::string& preview_notice = {});
    static std::string server_name(const sync::Config &account) {
        const auto scheme = account.endpoint.find("://");
        return scheme == std::string::npos ? account.endpoint : account.endpoint.substr(scheme + 3);
    }
    std::string typography_summary(const ReaderSettings &values) const {
        return font_name(values.font) + tr(" · 字号 ") + std::to_string(values.font_size_px) + tr(" · 行距 ") + compact(values.line_height);
    }
    const char *hardware_name() const {
#ifdef ESP_PLATFORM
        return "Read Pico";
#else
        return tr("桌面预览");
#endif
    }
    static std::string firmware_version() {
#ifdef ESP_PLATFORM
        return esp_app_get_description()->version;
#else
        return host_firmware_version();
#endif
    }
    StorageUsage storage_usage;
    void begin_storage(bool clear_cache = false);
    void draw_storage();
    void draw_storage_picco();
    bool storage_confirming = false;
    const char* key_action_name(const std::string& action) const {
        return action == "prev_page" ? tr("上一页") : action == "next_page" ? tr("下一页") : action == "refresh" ? tr("全刷")
             : action == "home" ? tr("回到书库") : action == "back" ? tr("返回") : tr("停用");
    }
    static std::string next_key_action(const std::string& action) {
        return action == "prev_page" ? "next_page" : action == "next_page" ? "refresh" : action == "refresh" ? "home"
             : action == "home" ? "back" : action == "back" ? "none" : "prev_page";
    }
    static bool hardware_home_key(const ReaderSettings& values) {
        return values.key_k1 == "home" || values.key_k2 == "home" || values.key_k3 == "home";
    }
    /** The on-screen home button stays visible unless a hardware key can take its place. */
    bool screen_home_visible() const { return settings.screen_home || !hardware_home_key(settings); }
    void draw_input_settings() {
        if (!bookmark_io_ready()) return;
        view = View::InputSettings;
        hits.clear(); canvas.clear(); header(tr("书库与按键"), Back, tr("设置"));
        const auto values = store.load_settings().settings;
        value_row(LibraryView, tr("书库默认视图"), tr("点按切换"), values.library_view == "grid" ? tr("卡片") : tr("列表"), 104, 104, false, false);
        if (!values.library_flat)  // Fork: no folders in the flat library, so no folder ordering either.
            value_row(LibraryFolders, tr("书库文件夹"), tr("最近阅读排序时生效"), values.library_folders == "first" ? tr("置顶") : tr("跟随最近"), 208, 104, false, false);
        const bool flat = values.library_flat;  // Fork: flat library closes the gap left by the folder row.
        value_row(HomeStyle, tr("主屏幕"), tr("点按切换"), values.library_home == "dashboard" ? tr("封面主页") : tr("书库"), flat ? 208 : 648, 104, false, false);
        value_row(KeyK1, tr("左键"), tr("点按切换动作"), key_action_name(values.key_k1), 336, 104, false, false);
        value_row(KeyK2, tr("中键"), tr("点按切换动作"), key_action_name(values.key_k2), 440, 104, false, false);
        value_row(KeyK3, tr("右键"), tr("点按切换动作"), key_action_name(values.key_k3), 544, 104, false, false);
        value_row(ScreenHome, tr("屏幕主页按钮"), tr("需先设置实体主页键"),
                  values.screen_home || !hardware_home_key(values) ? tr("显示") : tr("隐藏"), flat ? 648 : 752, 104, false, false);
        value_row(UiSize, tr("系统字号"), tr("菜单与书库文字，不影响正文"), values.ui_size == "small" ? tr("小") : tr("中"), flat ? 752 : 856, 104, false, false);
        footer_bar(notice());
    }
    void open_account() {
        sync::Config saved;
        std::string detail;
        std::fill(account.password.begin(), account.password.end(), '\0');
        account = {};
        account.had_saved_config = sync::load_config(root, saved, detail);
        account.endpoint = account.had_saved_config ? saved.endpoint : provision::default_endpoint;
        account.username = saved.username;
        account_page = AccountPage::Form;
        account_notice.clear();
    }
    bool account_config(sync::Config& next) const {
        sync::Config saved;
        std::string detail;
        const bool had = sync::load_config(root, saved, detail);
        next = had ? saved : sync::Config{};
        next.endpoint = account.endpoint;
        next.username = account.username;
        if (!account.password.empty()) next.userkey = md5_hex(account.password);
        else if (!had || saved.username != account.username) next.userkey.clear();
        if (next.device_id.empty()) next.device_id = writer;
        return sync::valid_config(next);
    }
    void draw_sync_settings();
    const char* account_kept() const {
        return !account.had_saved_config ? tr("账户没有保存。") : account.changed ? tr("修改没有保存，原来的账户保留。") : tr("原来的账户保留。");
    }
    void verify_account();
    void cancel_account() {
        if (!account_check) return;
        network::release(account_hold);
        if (network_cancel) network_cancel->store(true);
        active_network = 0;
        network_request.reset();
        account_check.reset();
        account_page = AccountPage::Form;
    }
    void account_complete(int status, const std::string& failure, LinkFailure link) {
        const auto checked = *std::exchange(account_check, std::nullopt);
        network::release(account_hold);
        active_network = 0;
        account_page = AccountPage::Form;
        std::string detail;
        if (!failure.empty()) account_notice = trf("{failure}{account}", {{"failure", link != LinkFailure::None ? failure : tr("没有连上同步服务器。")}, {"account", account_kept()}});
        else if (status == 401 || status == 403) {
            account.check = AccountDraft::Check::Rejected;
            account_notice = account.had_saved_config && !account.changed ? tr("服务器拒绝了已保存的账户，账户或密码不正确。")
                                                               : trf("账户或密码不正确。{account}", {{"account", account_kept()}});
        }
        else if (status != 200) account_notice = trf("同步服务返回 HTTP {status}，无法确认账户。{account}", {{"status", std::to_string(status)}, {"account", account_kept()}});
        else if (store.save_private("sync.toml", provision::sync_toml(checked), detail) != StoreStatus::Ok)
            account_notice = tr("账户已通过验证，但没有写入 TF 卡。请检查 TF 卡。");
        else {
            open_account();
            account.check = AccountDraft::Check::Accepted;
            refresh_badge_config();
            account_notice = tr("账户已验证并保存。");
        }
        if (view == View::SyncSettings && !display.busy()) { draw_sync_settings(); overlay(); }
    }
    static std::string file_size(std::uint64_t bytes) {
        if (bytes < 1024) return std::to_string(bytes) + " B";
        if (bytes < 1024 * 1024) return std::to_string((bytes + 1023) / 1024) + " KiB";
        char value[40];
        if (bytes < 1024ULL * 1024 * 1024) std::snprintf(value, sizeof(value), "%.1f MiB", bytes / 1048576.0);
        else std::snprintf(value, sizeof(value), "%.1f GiB", bytes / 1073741824.0);
        return value;
    }
    void inspect_book(const std::string &path, bool keep_message = false);
    void draw_details();
    void confirm_page(const std::string &origin, const std::string &question, const std::string &object,
                      const std::string &path, const std::string &consequence) {
        hits.clear(); canvas.clear(); header(origin, 0);
        text(question, 36, 160, 32, 612, 1, true);
        int y = 244;
        if (!object.empty()) {
            title_lines(library_text_font(), object, 36, y, 612, 30);
            y += std::min(wrapped(library_text_font(), object, 0, 0, 612, 30, false), 80) + 4;
            title_lines(library_text_font(), path, 36, y, 612, 22, false, 2, 3);
            y += std::min(wrapped(library_text_font(), path, 0, 0, 612, 22, false), 64) + 28;
        }
        wrapped(consequence, 36, y, 612, 28);
    }
    void confirm_management(bool remove) {
        if (!persist()) { error(message); return; }
        EpubDocument inspected;
        std::string detail;
        if (!remove && (!inspected.open(root + "/" + detail_path, detail) ||
                        inspected.metadata().book_id != detail_metadata.book_id)) {
            error(tr("原书已变化，请重新打开详情。")); return;
        }
        if (store.book_snapshot(detail_path, management_snapshot) != StoreStatus::Ok) {
            error(tr("无法读取文件状态，请检查 TF 卡后重新打开详情。")); return;
        }
        delete_original = remove;
        view = View::BookManagement;
        const auto object = detail_metadata.title.empty() ? basename(detail_path) : detail_metadata.title;
        const auto consequence = remove ? tr("将删除 TF 卡中的原书文件。阅读记录和排版设置会保留；把同一本书放回原文件夹并使用原文件名，即可恢复。服务器上的记录不受影响。")
                                        : tr("将清除本书在本机的阅读位置及其备份，下次打开从头开始。原书和排版设置会保留。服务器上的记录不受影响。");
        if (picco()) {
            hits.clear();
            picco_dialog(remove ? tr("删除这本书？") : tr("清除本地进度？"), object, detail_path, consequence,
                         {ManageConfirm, remove ? tr("删除原书") : tr("清除进度")}, {Back, tr("取消")});
            return;
        }
        confirm_page(tr("书籍管理"), remove ? tr("删除这本书？") : tr("清除本地进度？"), object, detail_path, consequence);
        button(Back, tr("取消"), 24, 1080, 306, 96, true);
        danger_button(ManageConfirm, remove ? tr("删除原书") : tr("清除进度"), 354, 1080, 306);
    }
    void manage_book();
    void draw_detail_statistics_row();
    void redraw_detail_statistics_row();
    void cover_title(const std::string &title, int x, int top, int width, int height, int initial_size) {
        const auto content = decode_utf8(title);
        graphics::LayoutSpec spec;
        spec.left = x; spec.top = top; spec.width = width; spec.height = height;
        spec.indent_chars = 0;
        graphics::Page title_page;
        for (int size = initial_size; size >= 28; size -= 2) {
            body.set_pixel_size(size);
            spec.font_px = size;
            spec.line_height = std::max(size * 5 / 4, body.metrics().ascender + body.metrics().descender);
            title_page = graphics::layout_page(body, content, 0, spec);
            if (title_page.end == content.size()) break;
        }
        graphics::render_page(canvas, body, title_page);
    }
    void draw_sleep(const std::string &sync_state);
    void entry_row(int id, const std::string &title, const std::string &subtitle, const std::string &value,
                   int y, int height) {
        const auto shown = value.empty() ? std::string("›") : value + " ›";
        const int value_width = std::min(text_width(shown, 24), 300);
        const int title_width = 612 - value_width - 16;
        if (subtitle.empty())
            text(title, 36, top_for_middle(ui, 28, y + height / 2), 28, title_width);
        else {
            text(title, 36, y + height / 2 - 46, 28, title_width);
            text(subtitle, 36, y + height / 2 + 6, 24, title_width, 3);
        }
        text(shown, 648 - value_width, top_for_middle(ui, 24, y + height / 2), 24, value_width, 3);
        if (picco()) dotted_rule(36, 647, y + height - 2);
        else canvas.line(36, y + height - 1, 647, y + height - 1, 12, 2);
        hits.push_back({24, y, 636, height, id});
        group_row(y, height);
    }
    void draw_import();
    int upload_summary(int y, int title_size) {
        const bool any = portal.saved_books > 0;
        text(portal_closing ? tr("正在结束…") : portal.phase == PortalPhase::Receiving ? tr("正在接收 / 保存…") : any ? trf("已保存 {count} 个文件", {{"count", std::to_string(portal.saved_books)}}) : tr("等待手机上传"),
             36, y, title_size, 612, 1, true);
        if (!portal_closing) {
            if (any) {
                text(tr("最近：") + portal.latest_book, 36, y + title_size + 22, 24, 612, 3);
                return y + title_size + 56 + wrapped(tr("逐个结果见浏览器。"), 36, y + title_size + 56, 612, 24, true, 3);
            } else
                return y + title_size + 22 + wrapped(tr("逐个结果见浏览器。结束后书库和字体列表会更新。"), 36, y + title_size + 22, 612, 24, true, 3);
        }
        return y + title_size;
    }
    int portal_summary_line = 0;
    void draw_portal();
    void draw_usb() {
        view = View::UsbTransfer;
        hits.clear();
        canvas.clear();
        if (usb_confirm && picco()) {
            picco_dialog(tr("退出 USB 传输？"), "", "", tr("请先在电脑上安全弹出设备。确认后设备会重启，并回到书库。"),
                         {UsbExitConfirm, tr("退出并重启")}, {UsbCancel, tr("取消")}, false);
        } else if (usb_confirm) {
            confirm_page(tr("USB 文件传输中"), tr("退出 USB 传输？"), "", "",
                         tr("请先在电脑上安全弹出设备。确认后设备会重启，并回到书库。"));
            button(UsbCancel, tr("取消"), 24, 1080, 306, 96);
            button(UsbExitConfirm, tr("退出并重启"), 354, 1080, 306, 96, true);
        } else {
            header(tr("USB 文件传输"), 0);
            text(usb_active ? tr("USB 文件传输已开启") : tr("USB 文件传输未开启"), 36, 160, 40, 612, 1, true);
            const int height = wrapped(usb_active ? tr("用数据线连接电脑后，TF 卡会显示为可移动磁盘。传输期间设备暂停阅读和同步。完成后先在电脑上安全弹出，再退出并重启。")
                                                  : tr("传输期间设备暂停阅读和同步。完成后先在电脑上安全弹出，再退出并重启。"), 36, 244, 612, 28);
            int notice_y = 272 + height;
            if (!message.empty()) notice_y += wrapped(message, 36, notice_y, 612, 26) + 12;
            if (statistics_lost_on_handoff)
                wrapped(tr("部分阅读时长未保存"), 36, notice_y, 612, 26);
            button(UsbExit, tr("退出并重启"), 24, 1080, 636, 96);
        }
    }
    static bool same_account(const sync::Config &a, const sync::Config &b) {
        return a.endpoint == b.endpoint && a.username == b.username && a.userkey == b.userkey &&
               a.device_id == b.device_id && a.dom_version == b.dom_version;
    }
    bool upload_dispatched() const {
        return sync_state == SyncState::Confirming || (outgoing_upload && network_worker_id == active_network && active_network);
    }
    void clear_sync_acknowledgement() {
        if (acknowledged_record && acknowledged_record->book_id == document.metadata().book_id &&
            same_account(sync_config, acknowledged_config)) acknowledged_record.reset();
    }
    void remember_upload() {
        unconfirmed_upload = std::exchange(outgoing_upload, std::nullopt);
        uncertain_config = sync_config;
        clear_sync_acknowledgement();
    }
    void cancel_sync() {
        network::release(sync_hold);
        cancel_account();
        if (sync_state == SyncState::Comparing) clear_sync_acknowledgement();
        if (outgoing_upload && upload_dispatched()) remember_upload();
        if (network_cancel)
            network_cancel->store(true);
        active_network = 0;
        network_request.reset();
        remote_anchor.reset();
        remote_place.reset();
        outgoing_upload.reset();
        sync_checked = false;
        sync_state = SyncState::Unchecked;
        remote_fraction = -1;
        remote_device.clear();
    }
    std::string anchor_label(const Anchor& anchor) const {
        for (const auto& item : document.toc())
            if (item.resource == anchor.resource) return item.label;
        return basename(anchor.resource);
    }
    static std::string percent_text(double fraction) {
        return std::to_string(static_cast<int>(std::lround(std::clamp(fraction, 0., 1.) * 100))) + "%";
    }
    std::string local_position() const { return chapter_label() + " · " + book_percent(); }
    bool remote_chapter(std::size_t& index) const {
        const auto& spine = document.spine();
        return remote_anchor && remote_place && document.chapter_index_for(remote_anchor->resource, index) &&
               spine[index].linear && chapter_index < spine.size() && spine[chapter_index].linear;
    }
    std::string remote_book_percent() const {
        std::size_t index;
        if (!remote_chapter(index)) return {};
        return std::to_string(book_percent_value(index, *remote_place, remote_place->offset)) + "%";
    }
    std::string remote_position() const {
        if (remote_anchor) {
            const auto percent = remote_book_percent();
            return anchor_label(*remote_anchor) + (percent.empty() ? "" : " · " + percent);
        }
        return remote_fraction >= 0 ? tr("约 ") + percent_text(remote_fraction) : tr("位置未知");
    }
    int further() const {
        std::size_t index;
        if (!remote_chapter(index)) return 0;
        if (index != chapter_index) return index > chapter_index ? 1 : -1;
        if (remote_place->part != chapter.part) return remote_place->part > chapter.part ? 1 : -1;
        return remote_place->offset >= page.end ? 1 : remote_place->offset < page.start ? -1 : 0;
    }
    void sync_cancelled() {
        const bool sent = upload_dispatched();
        cancel_sync();
        sync_status = sent ? tr("已取消。已发出的上传仍可能生效。") : tr("已取消。本机位置没有改动。");
    }
    void draw_network_closing() {
        const bool account_page_waiting = network_return_view == View::SyncSettings;
        view = View::NetworkClosing;
        hits.clear(); canvas.clear(); header(account_page_waiting ? tr("KOReader 同步") : tr("同步"), 0);
        note(account_page_waiting ? tr("正在结束验证…") : tr("正在结束同步…"), 246);
        wrapped(account_page_waiting ? trf("网络任务正在结束。{account}", {{"account", account_kept()}})
                : network_closing_upload ? tr("网络任务正在结束。已发出的上传仍可能生效。")
                : tr("网络任务正在结束。本机位置没有改动。"), 36, 336, 612, 26);
        button(ContinueOffline, return_label(origin_for(view)), 24, 1080, 636, 96);
    }
    void wait_network(int next_control) {
        network_after_cancel = next_control;
        network_return_view = view;
        network_closing_upload = upload_dispatched();
        sync_cancelled();
        draw_network_closing(); overlay();
    }
    struct SyncAction { int id; const char* label; bool primary = false; };
    void sync_actions(SyncAction left, SyncAction right);
    void sync_information_card(const std::string& label, const std::string& value, const std::string& detail,
                               int x, int width, graphics::Font& value_font, int value_size = 28, bool wrap_detail = false);
    void sync_hint(const std::string& hint, std::uint8_t gray = 3);
    void draw_sync_progress(bool enabled, bool saved_network, const std::string& network_problem);
    void draw_sync_clock(std::time_t now, bool enabled, bool saved_network, const std::string& network_problem,
                         const std::string& network_name);
    void draw_sync_comparison();
    void draw_sync();
    void start_sync_query(bool automatic);
    void check_sync(bool automatic = false);
    void confirm_upload() {
        const bool replaces = sync_state == SyncState::Different || sync_state == SyncState::Unmapped;
        const auto local = local_position();
        const auto remote = remote_position();
        if (!panel_background(752, false)) return;
        view = View::Confirmation;
        canvas.line(0, 752, 683, 752, 1, 3);
        if (replaces) {
            text(tr("用本机位置替换云端？"), 36, 786, 32, 612, 1, true);
            text(tr("本机　") + local, 36, 852, 26, 612);
            text(tr("云端　") + remote + (remote_device.empty() ? "" : "（" + remote_device + "）"), 36, 896, 26, 612);
            wrapped(tr("将请求用本机位置替换服务器记录。"), 36, 952, 612, 24, true, 3);
            button(Back, tr("取消"), 24, 1080, 306, 96, true);
            button(SyncConfirm, tr("替换"), 354, 1080, 306, 96);
        } else {
            text(tr("上传本机位置？"), 36, 786, 32, 612, 1, true);
            wrapped(trf("将向服务器上传 {position}。", {{"position", local}}), 36, 852, 612, 26);
            button(Back, tr("取消"), 24, 1080, 306, 96);
            button(SyncConfirm, tr("上传"), 354, 1080, 306, 96, true);
        }
    }
    void begin_mapping(ContentJob::Kind kind, const std::string& xpointer = "") {
        abandon_content(); invalidate_counting(); release_counting(); clear_prefetch();
        const auto request_storage = std::make_unique<ContentJob::Request>(); auto& request = *request_storage;
        request.kind = kind; request.path = root + "/" + book_path; request.identity = document.metadata();
        request.dom_version = sync_config.dom_version; request.xpointer = xpointer;
        if (kind == ContentJob::Kind::MapUpload) request.record = session.saved_record();
        request.generation = foreground_generation;
        pending_content = std::move(request); content_loading = true;
#ifdef CONFIG_PICO_PAGE_LEGACY_PERF_LOG
        ESP_LOGI("reader_sync", "mapping kind=%s", kind == ContentJob::Kind::MapDownload ? "download" : "upload");
#endif
        draw_sync();
        if (view != View::Sync) { abandon_content(); return; }
        loading_origin = origin_for(view);
        view = View::Loading;
        overlay();
    }
    void accept_remote_mapping(const Anchor& candidate, const sync::PartPosition& place, const std::string& detail) {
        sync_status.clear();
        remote_place.reset();
        const bool confirming = needs_confirmation(sync_config);
        if (detail.empty()) {
            remote_anchor = candidate;
            if (session.saved_record() && session.saved_record()->anchor == candidate) {
                network::release(sync_hold);
                remote_anchor.reset(); sync_state = SyncState::Same;
                if (confirming && unconfirmed_upload->record == *session.saved_record()) {
                    acknowledged_record = unconfirmed_upload->record;
                    acknowledged_config = sync_config;
                    sync_state = SyncState::Uploaded;
                }
            } else {
                clear_sync_acknowledgement();
                remote_place = place; sync_state = SyncState::Different;
                if (confirming) sync_status = tr("云端进度与本机不同，本机位置未改变。");
            }
        } else {
            clear_sync_acknowledgement();
            remote_anchor.reset(); sync_state = SyncState::Unmapped;
            log_mapping_failure("Download", detail);
            if (memory_error(detail)) sync_status = tr("设备内存不足，暂时无法定位云端位置，没有跳转。");
            else if (detail == sync::kLongSourceNode)
                sync_status = tr("这一章含有超长文本节点，暂时无法准确换算位置，没有跳转。");
            else if (outside_mapping(detail))
                sync_status = tr("云端位置所在的章节含有表格等暂不支持的内容，无法换算成本机位置，没有跳转。");
        }
        if (confirming) unconfirmed_upload.reset();
    }
    static bool outside_mapping(const std::string& detail) {
        return detail == sync::kUnsupportedStructure || detail == sync::kUnresolvedVisibility || detail == sync::kLongSourceNode;
    }
    static void log_mapping_failure([[maybe_unused]] const char* direction, [[maybe_unused]] const std::string& detail) {
#ifdef ESP_PLATFORM
        ESP_LOGW("reader_sync", "%s mapping failed: %s", direction, detail.c_str());
#endif
    }
    void upload_mapping_failed(const std::string& detail) {
        log_mapping_failure("Upload", detail);
        sync_status = memory_error(detail) ? tr("设备内存不足，暂时无法计算上传位置。") :
            detail == sync::kLongSourceNode ? tr("这一章含有超长文本节点，暂时无法准确换算位置，没有上传。") :
            outside_mapping(detail) ? tr("这一章含有表格等暂不支持的内容，无法换算成 KOReader 的位置，没有上传。") :
            tr("这个位置暂时不能上传。");
    }
    void upload();
    void send_upload(const ReadingRecord& record, const std::string& xpointer, double progress_fraction);
    void network_complete(std::uint64_t id, int status, const std::string &bytes,
                          const std::string &failure, LinkFailure link);
    std::string reason(const std::string &detail, const char *fallback = "操作失败") const {
        if (auto message = font_error_message(detail, settings.language); !message.empty()) {
#ifdef ESP_PLATFORM
            ESP_LOGW("reader_app", "Font failure: %s", detail.c_str());
#endif
            return message;
        }
        std::string lower = detail;
        for (auto &c : lower) if (c >= 'A' && c <= 'Z') c += 32;
        const auto has = [&](const char *word) { return lower.find(word) != std::string::npos; };
        if (lower == "missing epub mimetype") return tr("EPUB 缺少格式标识");
        if (lower == "epub mimetype exceeds limit") return tr("EPUB 格式标识过长");
        if (lower == "cannot read epub mimetype") return tr("EPUB 格式标识读取失败");
        if (lower == "invalid epub mimetype") return tr("EPUB 格式标识不正确");
        if (has("memory") || has("alloc")) return tr("设备内存不足");
        if (has("changed")) return tr("文件在读取过程中发生了变化");
        if (has("unsupported") || has("requires") || has("exactly") || has("not retained")) return tr("内容结构暂不支持");
        if (has("unavailable") || has("no longer") || has("cannot be read") || has("read failed") ||
            has("cannot open") || has("cannot seek") || has("cannot hash") || has("cannot read"))
            return tr("文件无法读取，请检查 TF 卡");
        if (detail.find(": ") == std::string::npos &&
            std::any_of(detail.begin(), detail.end(), [](unsigned char c) { return c >= 0x80; })) {
            const std::string stop = "。";
            const bool ended = detail.size() >= stop.size() && detail.compare(detail.size() - stop.size(), stop.size(), stop) == 0;
            std::string translated = tr(detail.c_str());
            if (ended) {
                if (translated.size() >= stop.size() && translated.compare(translated.size() - stop.size(), stop.size(), stop) == 0)
                    translated.resize(translated.size() - stop.size());
                else if (!translated.empty() && translated.back() == '.') translated.pop_back();
            }
            return translated;
        }
        return tr(fallback);
    }
    std::string retry_path;
    void error(const std::string &text_in, const std::string &retry = "", bool repeatable = true);
    void open_failed(const std::string& detail, const std::string& path) {
        const auto cause = reason(detail, tr("无法解析文件内容"));
        const bool transient = cause == tr("设备内存不足") || cause == tr("文件在读取过程中发生了变化") ||
                               cause == tr("文件无法读取，请检查 TF 卡") || cause == tr("EPUB 格式标识读取失败");
        error(cause + tr("。原书没有被修改。"), path, transient);
    }
    std::string settings_file_problem(const std::vector<ConfigDiagnostic>& diagnostics) const {
        for (const auto& diagnostic : diagnostics)
            if (diagnostic.status == StoreStatus::IoError) return tr("设置文件无法读取");
        for (const auto& diagnostic : diagnostics)
            if (diagnostic.status == StoreStatus::UnsupportedVersion) return tr("设置文件来自较新的固件");
        return tr("设置文件内容有误");
    }
    void back();
    bool begin_settings_edit(bool global = false) {
        if (!bookmark_io_ready()) return false;
        auto snapshot = store.settings_snapshot(global ? "" : book_path);
        if (!snapshot.config.diagnostics.empty()) {
            error(settings_file_problem(snapshot.config.diagnostics) + tr("。原文件未修改，请在电脑上检查后重新打开设置。"));
            return false;
        }
        edit_snapshot = std::move(snapshot);
        return true;
    }
    void wifi_control(int id);
    void control(int id, PageTurnOrigin turn_origin = PageTurnOrigin::Middle);
    void apply_typography();
    void apply_refresh(int id);
    void save_refresh(const ReaderSettings &values);
    Context context() const {
        switch (view) {
        case View::Reading:
            return Context::Reading;
        case View::Tools:
            return Context::Tools;
        case View::Contents:
        case View::Help:
        case View::TimezoneSettings:
        case View::Update:
        case View::DictionarySettings:
            return Context::Contents;
        case View::Typography:
            return Context::Typography;
        case View::Confirmation:
            return Context::Confirmation;
        case View::Sleeping:
            return Context::Sleeping;
        case View::Library:
            return folder.empty() ? Context::LibraryRoot : Context::Library;
        default:
            return Context::Tools;
        }
    }
    enum class StatisticsPage { Overview, Year, Month, Day, Books, Book, Settings, ClearBook, ClearAll };
    struct StatisticsCacheEntry {
        StatisticsQuery query;
        std::shared_ptr<const StatisticsReport> report;
    };
    struct StatisticsBrowseCache {
        StatisticsCacheEntry overview, year, month, list;
    } statistics_browse;
    StatisticsPage statistics_page = StatisticsPage::Overview, statistics_book_parent = StatisticsPage::Books;
    bool statistics_from_details = false;
    int statistics_today = -1, statistics_year = 1970, statistics_month = 1, statistics_day = -1;
    unsigned statistics_list_page = 0;
    std::uint64_t statistics_book_id = 0;
    std::string statistics_book_title, statistics_book_path;
    StatisticsOptions statistics_draft;
    const char* statistics_entry(bool book) const;
    void open_statistics(bool book);
    void load_statistics_page();
    bool statistics_cache_available() const;
    StatisticsCacheEntry* statistics_cache_entry();
    std::shared_ptr<const StatisticsReport> find_statistics_report(const StatisticsQuery& query);
    const StatisticsReport& statistics_data() const;
    const StatisticsBook* statistics_list_row(unsigned index) const;
    void draw_statistics();
    void draw_statistics_overview();
    void draw_statistics_calendar();
    void draw_statistics_books();
    void draw_statistics_settings();
    void statistics_control(int id);
    void statistics_back();
    bool draw_statistics_status_footer();
    void draw_statistics_data_management(bool all);
    std::string statistics_duration(std::uint64_t duration_ms) const;
    void input(const AppInput &input);
    void dispatch_input(const AppInput &input);
    void go_home();
    void go_back();
    const std::string& physical_key_action(Input key) const {
        return key == Input::K1 ? settings.key_k1 : key == Input::K2 ? settings.key_k2 : settings.key_k3;
    }
};

}
