#include <map>
#include "app_test_support.h"

namespace pico_page::app_test {

namespace {

static void content_font_test(const fs::path& root, const fs::path& fixtures, const fs::path& font, bool async) {
    const std::string folder = "歡龘abc", book = "Books/" + folder + "/book.epub";
    std::vector<std::uint8_t> header;
    const auto crop = [](const graphics::Canvas& canvas, int x, int y, int width, int height) {
        std::vector<std::uint8_t> pixels;
        for (int row = y; row < y + height; ++row)
            for (int column = x; column < x + width; ++column) pixels.push_back(canvas.pixel(column, row));
        return pixels;
    };
    for (const std::string mode : {"valid", "missing", "corrupt"}) {
        const auto card = root / mode;
        fs::create_directories(card / "Books" / folder); fs::create_directories(card / "Fonts");
        fs::copy_file(fixtures / "valid.epub", card / book);
        fs::copy_file(fixtures / "valid.epub", card / "Books" / folder / "global.epub");
        if (mode == "valid") fs::copy_file(font, card / "Fonts/Library.ttf");
        if (mode == "corrupt") write(card / "Fonts/Library.ttf", "invalid font");
        fs::copy_file(fs::path(__FILE__).parent_path().parent_path() /
                      "firmware/components/reader_graphics/fonts/PicoPageFallback.otf", card / "Fonts/Book.otf");
        write(card / "PicoPage/settings.toml", "schema_version=1\n[reader]\nfont='Fonts/Library.ttf'\n[library]\nview='list'\n");
        FileStore store(card.string()); std::string error;
        const auto snapshot = store.settings_snapshot(book);
        auto settings = snapshot.config.settings; settings.font = "Fonts/Book.otf";
        assert(store.apply_settings(snapshot, settings, true, error) == StoreStatus::Ok);
        const auto config = read(card / "PicoPage/settings.toml");
        ReaderApp app(card.string(), "content-font", true, async); Driver d{app};
        assert(app.initialize()); d.present();
        graphics::Font expected_font;
        const auto caches = app.cache_usage();
        assert(caches.library_glyph_bytes <= 128U * 1024 && caches.library_advances <= 1024);
        assert(!caches.library_glyph_bytes);
        if (mode == "valid") assert(caches.body_glyph_bytes > 0);
        assert(mode == "valid" ? expected_font.open(font.string()) : expected_font.open_fallback());
        assert(expected_font.set_pixel_size(28));
        graphics::Canvas expected;
        int above_baseline = 0, glyph_rows = 0;
        assert(expected_font.ink_rows(U'中', above_baseline, glyph_rows) && glyph_rows > 0);
        const int row_middle = 202 + 110 / 2;
        int x = 36;
        for (const auto c : graphics::decode_utf8(folder)) {
            assert(expected_font.draw(expected, c, x, row_middle + above_baseline - glyph_rows / 2));
            x += expected_font.advance(c);
        }
        const auto label = crop(expected, 36, 232, 300, 65);
        assert(crop(app.canvas(), 36, 232, 300, 65) == label);
        const auto current_header = crop(app.canvas(), 0, 0, 684, 104);
        if (header.empty()) header = current_header;
        else assert(current_header == header);
        d.refresh();
        opened(app, book); d.present();
        assert(!app.cache_usage().library_glyph_bytes);
        const auto body = crop(app.canvas(), 0, 104, 684, 900);
        const auto saved = app.saved_record();
        d.tap(342, 500); d.present(); d.tap(68, 1150); d.present();
        assert(app.view() == View::Contents);
        graphics::Font book_font; assert(book_font.open_fallback() && book_font.set_pixel_size(28));
        EpubDocument document; assert(document.open((card / book).string(), error));
        expected.clear(1);
        const auto metrics = book_font.metrics();
        const int baseline = 538 + (97 - metrics.ascender - metrics.descender) / 2 + metrics.ascender;
        x = 36;
        for (const auto c : graphics::decode_utf8(document.toc().front().label)) {
            assert(book_font.draw(expected, c, x, baseline, 15, true)); x += book_font.advance(c);
        }
        assert(crop(app.canvas(), 36, 538, 300, 90) == crop(expected, 36, 538, 300, 90));
        d.close(); d.present();
        assert(app.view() == View::Reading && crop(app.canvas(), 0, 104, 684, 900) == body);
        assert(app.saved_record() == saved);
        d.tap(342, 500); d.present(); d.tap(50, 50); d.present();
        assert(app.view() == View::Library);
        assert(crop(app.canvas(), 36, 482, 300, 65) == label);
        assert((app.cache_usage().library_glyph_bytes > 0) == (mode == "valid"));
        assert(read(card / "PicoPage/settings.toml") == config);
        if (mode == "valid") {
            const auto check_sleep_chapter = [&](graphics::Font& chapter_font) {
                assert(sleep_frame(app)); d.present();
                assert(chapter_font.set_pixel_size(22));
                expected.clear(1);
                int chapter_x = 364;
                for (const auto scalar : graphics::decode_utf8(document.toc().front().label)) {
                    assert(chapter_font.draw(expected, scalar, chapter_x, 1064 + chapter_font.metrics().ascender, 15));
                    chapter_x += chapter_font.advance(scalar);
                }
                assert(crop(app.canvas(), 364, 1064, 284, 40) == crop(expected, 364, 1064, 284, 40));
                app.wake(); d.present(); d.complete_content();
            };
            opened(app, book); d.present();
            check_sleep_chapter(book_font);
            opened(app, "Books/" + folder + "/global.epub"); d.present();
            assert(!app.cache_usage().library_glyph_bytes);
            check_sleep_chapter(expected_font);
            d.tap(342, 500); d.present(); d.tap(50, 50); d.present();
            assert(sleep_frame(app)); d.present(); app.wake(); d.present();
            assert(app.view() == View::Library && crop(app.canvas(), 36, 482, 300, 65) == label);
        }
        assert(app.prepare_usb_transfer());
        const auto released = app.cache_usage();
        assert(!released.library_glyph_bytes && !released.library_glyphs && !released.library_advances);
    }
}

static void original_layout_test(const fs::path& fixtures, const fs::path& font) {
    EpubDocument document;
    Chapter chapter;
    std::string error;
    assert(document.open((fixtures / "original-layout.epub").string(), error));
    assert(document.load_chapter(0, chapter, error, ChapterLoad::Original));
    graphics::Font body;
    assert(body.open(font.string()));
    graphics::LayoutSpec spec;
    spec.original_epub = true;
    const auto page = plan_content(body, chapter, 0, spec, true);
    assert(page.error.empty() && page.images.size() == 2);
    const auto& banner = page.images.front();
    assert(banner.x == 0 && banner.width == 684 && banner.y == spec.top && banner.height == 342);
    const auto line_of = [&](char32_t scalar) -> const graphics::TextLine& {
        const auto offset = chapter.text.find(scalar);
        const auto found = std::find_if(page.lines.begin(), page.lines.end(),
            [&](const auto& line) { return line.start <= offset && offset < line.end; });
        assert(found != page.lines.end());
        return *found;
    };
    const auto glyph = [&](char32_t scalar) -> const graphics::PositionedGlyph& {
        const auto found = std::find_if(page.glyphs.begin(), page.glyphs.end(),
            [&](const auto& item) { return item.scalar == scalar; });
        assert(found != page.glyphs.end());
        return *found;
    };
    assert(line_of(U'山').top == line_of(U'第').bottom);
    assert(line_of(U'丙').top == line_of(U'甲').bottom);
    assert(line_of(U'庚').top == line_of(U'戊').bottom);
    assert(line_of(U'甲').bottom - line_of(U'甲').top == spec.font_px);
    assert(glyph(U'甲').x == spec.left + 2 * spec.font_px && glyph(U'丙').x == spec.left);
    const auto& photo = page.images.back();
    assert(photo.x == spec.left && photo.width == spec.width && photo.height == spec.width / 2 &&
           photo.y == line_of(U'庚').bottom);
    spec.bleed_to_screen_top = true;
    const auto fullscreen = plan_content(body, chapter, 0, spec, true);
    assert(fullscreen.images.size() == 2 && fullscreen.images.front().y == 0 && fullscreen.images.front().height == 342);
    assert(fullscreen.images.back().y == photo.y - spec.top);
    Chapter long_text;
    assert(document.load_chapter(1, long_text, error, ChapterLoad::Reading));
    graphics::LayoutSpec reading;
    // Fork: the chapter's opening page drops its title (B1); bottom filling is checked on the following page.
    const auto opening = plan_content(body, long_text, 0, reading, true);
    assert(opening.error.empty() && opening.lines.front().top >= reading.top + reading.height / 5);
    const auto next = readable_offset(long_text, opening.end);
    const auto filled = plan_content(body, long_text, next, reading, true);
    const auto natural = graphics::layout_page(body, long_text.text, next, reading, true);
    assert(filled.error.empty() && filled.end == natural.end && filled.end < long_text.text.size());
    assert(filled.lines.front().top == natural.lines.front().top);
    assert(natural.lines.back().bottom < reading.top + reading.height &&
           filled.lines.back().bottom == reading.top + reading.height);
    assert(plan_content(body, long_text, next, reading, false).end == filled.end);
}

static void original_epub_test(const fs::path& root, const fs::path& fixtures, const fs::path& font) {
    fs::create_directories(root / "Books"); fs::create_directories(root / "Fonts");
    fs::copy_file(fixtures / "font-layout.epub", root / "Books/book.epub");
    fs::copy_file(font, root / "Fonts/LXGWWenKai-Regular.ttf");
    FileStore store(root.string());
    {
        EpubDocument document;
        Chapter chapter;
        std::string error;
        assert(document.open((root / "Books/book.epub").string(), error));
        ContentCacheEntry original_entry;
        assert(load_content(store, document, 0, chapter, error, ChapterLoad::Original, 0, {}, &original_entry));
        assert(!original_entry.bytes.empty() && !original_entry.last_name.empty());
        const auto part = root / "PicoPage/cache" / original_entry.name;
        const auto last = root / "PicoPage/cache" / original_entry.last_name;
        assert(save_content_cache(store, original_entry, [&] { return fs::exists(part); }) == StoreStatus::Cancelled);
        assert(read(part) == original_entry.bytes && !fs::exists(last));
        assert(fs::create_directory(last));
        assert(save_content_cache(store, original_entry) == StoreStatus::IoError);
        assert(fs::remove(last));
        assert(save_content_cache(store, original_entry) == StoreStatus::Ok);
        assert(read(last) == original_entry.bytes);
        Chapter restored;
        ContentCacheEntry cached;
        assert(load_content(store, document, 0, restored, error, ChapterLoad::Original, 0, {}, &cached));
        assert(cached.from_disk && restored.text == chapter.text && restored.author_styles == chapter.author_styles);
        assert(restored.author_fonts.size() == chapter.author_fonts.size() &&
               restored.author_fonts.front().crc32 == chapter.author_fonts.front().crc32);
        const std::string current_revision = "content-original-v5", old_revision = "content-original-v4";
        assert(original_entry.name.find(current_revision) != std::string::npos);
        auto old_name = original_entry.name;
        old_name.replace(old_name.find(current_revision), current_revision.size(), old_revision);
        auto old_payload = original_entry.bytes.substr(0, original_entry.bytes.size() - 32);
        old_payload.replace(old_payload.find(current_revision), current_revision.size(), old_revision);
        old_payload += md5_hex(old_payload);
        assert(store.save_cache(old_name, old_payload) == StoreStatus::Ok);
        fs::remove(root / "PicoPage/cache" / original_entry.name);
        assert(!load_content_cache(store, document.metadata().book_id, chapter.resource,
                                  0, 0, restored, {}, nullptr, nullptr, true));
        assert(read(root / "PicoPage/cache" / old_name) == old_payload);
        assert(store.save_cache(original_entry.name, old_payload) == StoreStatus::Ok);
        assert(!load_content_cache(store, document.metadata().book_id, chapter.resource,
                                  0, 0, restored, {}, nullptr, nullptr, true));
        assert(load_content(store, document, 0, restored, error, ChapterLoad::Original, 0, {}, &cached));
        assert(!cached.from_disk && restored.author_styles == chapter.author_styles);
        assert(save_content_cache(store, cached) == StoreStatus::Ok);
        assert(!load_content_cache(store, document.metadata().book_id, chapter.resource, 0, 0, restored));
        write(root / "PicoPage/cache" / original_entry.name, "damaged original content");
        assert(load_content(store, document, 0, restored, error, ChapterLoad::Original, 0, {}, &cached));
        assert(!cached.from_disk && restored.author_styles == chapter.author_styles);
        bool stable = false;
        auto faces = prepare_embedded_fonts(store, document, chapter, stable);
        assert(stable && faces.faces.size() == 2 && faces.faces.front() && faces.faces.back());
        graphics::Font body;
        assert(body.open(font.string()));
        graphics::LayoutSpec spec;
        spec.original_epub = true;
        const auto page = plan_content(body, chapter, 0, spec, true, {}, &faces);
        assert(page.error.empty() && page.end == plan_content(body, chapter, 0, spec, false, {}, &faces).end);
        const auto glyph = [&](char32_t scalar) -> const graphics::PositionedGlyph& {
            const auto found = std::find_if(page.glyphs.begin(), page.glyphs.end(),
                [&](const auto& item) { return item.scalar == scalar; });
            assert(found != page.glyphs.end());
            return *found;
        };
        assert(glyph(U'一').font_slot == 1 && glyph(U'内').font_slot == 0 && glyph(U'甲').font_slot == 2);
        graphics::Canvas canvas;
        assert(graphics::render_page(canvas, body, page, 1, {}, &faces));
        assert(page.images.size() == 1);
        const auto image_key = page_image_cache_key(document.metadata().book_id, page, spec);
        auto moved_image = page;
        ++moved_image.images.front().y;
        assert(!image_key.empty() && image_key != page_image_cache_key(document.metadata().book_id, moved_image, spec));
        faces.clear();
        const auto cache = root / "PicoPage/cache/epub-fonts-v1";
        for (const auto& payload : fs::directory_iterator(cache))
            if (payload.file_size() == chapter.author_fonts.front().bytes)
                write(payload.path(), std::string(payload.file_size(), '\0'));
        faces = prepare_embedded_fonts(store, document, chapter, stable);
        assert(stable && faces.faces.size() == 2 && faces.faces.front() && faces.faces.front()->contains(U'一'));

        EpubDocument repeated;
        assert(repeated.open((fixtures / "font-reuse.epub").string(), error));
        ContentJob::Request request;
        request.root = root.string(); request.path = (fixtures / "font-reuse.epub").string();
        request.font = font.string(); request.identity = repeated.metadata(); request.layout = spec;
        request.book_index = repeated.verified_epub_index(); request.session = std::make_shared<PaginationSession>();
        request.cache_counted_chapter = true;
        request.offset = 1;
        const auto count_part = [&] {
            ContentJob job(request);
            assert(job.start()); job.wait();
            return std::move(job.result);
        };
        const auto first = count_part();
        assert(first.error.empty() && first.part_done && !first.starts.empty());
        assert(first.content_cache.bytes.empty());
        const auto name = "epub-fonts-v1/" + request.identity.book_id + "-" + md5_hex(chapter.author_fonts.front().resource);
        const auto payload_path = root / "PicoPage/cache" / name;
        const auto payload = read(payload_path);
        assert(payload.size() == chapter.author_fonts.front().bytes);
        assert(store.save_cache(name, std::string(payload.size(), '\0')) == StoreStatus::Ok);
        request.chapter = 1;
        const auto retry = count_part();
        assert(retry.error.empty() && retry.starts.empty() && retry.offset == request.offset && !retry.part_done);
        const auto repaired = count_part();
        assert(repaired.error.empty() && repaired.part_done && repaired.starts == first.starts && repaired.offset == first.offset);
        assert(read(payload_path) == payload);

        request.path = (fixtures / "sibling-styles.epub").string();
        EpubDocument siblings;
        assert(siblings.open(request.path, error));
        request.identity = siblings.metadata();
        request.book_index = siblings.verified_epub_index();
        request.chapter = request.offset = 0;
        const auto counted = count_part();
        assert(counted.error.empty() && counted.part_done && !counted.content_cache.bytes.empty());
        ContentCacheEntry rendered;
        assert(load_content(store, siblings, 0, restored, error, ChapterLoad::Original, 0, {}, &rendered));
        assert(!rendered.from_disk && rendered.bytes == counted.content_cache.bytes);
        assert(save_content_cache(store, rendered) == StoreStatus::Ok);
        request.session = std::make_shared<PaginationSession>();
        const auto reused = count_part();
        assert(reused.error.empty() && reused.starts == counted.starts && reused.content_cache.bytes.empty());
    }
    use_unified_footer_layout(root);
    ReaderApp app(root.string(), "original-epub", true, true);
    Driver driver{app};
    assert(app.initialize()); driver.present();
    const std::string book = "Books/book.epub";
    opened(app, book); driver.present(); driver.complete_content();
    const auto saved = app.saved_record();
    assert(saved && !store.load_settings(book).settings.original_epub);
    constexpr int original_segment_x = 180, unified_segment_x = 504;
    constexpr int unified_panel_style_y = 672, original_panel_style_y = 728;
    const auto preview = [&](int segment_x) {
        driver.tap(342, 500); driver.present();
        assert(app.view() == View::Tools);
        driver.tap(205, 1140); driver.present(); driver.complete_content();
        assert(app.view() == View::Typography);
        const auto before = app.canvas().pixels();
        const int style_y = segment_x == original_segment_x ? unified_panel_style_y : original_panel_style_y;
        driver.tap(segment_x == original_segment_x ? unified_segment_x : original_segment_x, style_y);
        assert(!app.pending_frame() && app.canvas().pixels() == before);
        driver.tap(segment_x, style_y); driver.present(); driver.complete_content();
        assert(app.view() == View::Typography);
    };
    preview(original_segment_x);
    driver.close(); driver.present();
    assert(app.saved_record() == saved && !store.load_settings(book).settings.original_epub);
    preview(original_segment_x);
    driver.tap(500, 1140); driver.present(); driver.complete_content();
    assert(app.view() == View::Reading && store.load_settings(book).settings.original_epub);
    assert(!store.load_settings().settings.original_epub && app.saved_record()->anchor == saved->anchor);
    const auto count_idle = [&] {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (app.background_due()) {
            app.background_step(); app.poll_background();
            if (app.pending_frame()) driver.present();
            assert(std::chrono::steady_clock::now() < deadline);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    };
    count_idle();
    assert(app.book_pages());
    const auto total = app.book_pages()->total;
    EpubDocument verified;
    std::string cache_error;
    assert(verified.open((root / book).string(), cache_error));
    Chapter persisted;
    assert(load_content_cache(store, verified.metadata().book_id, verified.spine().front().resource,
                              0, 0, persisted, {}, nullptr, nullptr, true));
    const auto pages = root / "PicoPage/cache/pages-original";
    const auto cache = fs::directory_iterator(pages)->path();
    auto old_pages = read(cache);
    const std::string current_revision = ":original-pagination-v11\n";
    assert(old_pages.find(current_revision) != std::string::npos);
    old_pages.replace(old_pages.find(current_revision), current_revision.size(), ":original-pagination-v6\n");
    old_pages.resize(old_pages.size() - 32);
    old_pages += md5_hex(old_pages);
    write(cache, old_pages);
    opened(app, book); driver.present(); driver.complete_content();
    assert(app.saved_record()->anchor == saved->anchor);
    count_idle();
    assert(app.book_pages() && app.book_pages()->total == total);
    assert(read(cache).find(current_revision) != std::string::npos);
    opened(app, book); driver.present(); driver.complete_content();
    assert(app.saved_record()->anchor == saved->anchor);
    count_idle();
    assert(app.book_pages() && app.book_pages()->total == total);
    preview(unified_segment_x);
    driver.tap(500, 1140); driver.present();
    assert(!store.load_settings(book).settings.original_epub && app.saved_record()->anchor == saved->anchor);

    const auto defaults = store.load_settings().settings;
    const int default_size = defaults.font_size_px == 40 ? 42 : 40;
    write(root / (book + ".picopage/settings.toml"),
          "schema_version = 1\nreader.original_epub = true\nreader.font_size_px = " + std::to_string(default_size) +
          "\nreader.line_height = 1.6\nreader.indent_chars = 0\nreader.fullscreen_reading = true\n");
    opened(app, book); driver.present(); driver.complete_content();
    driver.tap(342, 500); driver.present();
    driver.tap(205, 1140); driver.present(); driver.complete_content();
    assert(app.view() == View::Typography);
    driver.tap(180, 1164); driver.present(); driver.complete_content();
    const auto updated = store.load_settings().settings;
    assert(updated.font_size_px == default_size && updated.fullscreen_reading && updated.original_epub);
    assert(updated.line_height == defaults.line_height && updated.indent_chars == defaults.indent_chars);
    assert(store.load_settings(book).settings.original_epub);
}

static void typography_overrides_test(const fs::path& root, const fs::path& fixtures, const fs::path& font) {
    const std::string epub = "Books/book.epub", txt = "Books/book.txt";
    fs::create_directories(root / "Books");
    fs::create_directories(root / "Fonts");
    fs::copy_file(fixtures / "valid.epub", root / epub);
    fs::copy_file(font, root / "Fonts/LXGWWenKai-Regular.ttf");
    write(root / txt, "The morning light came over the rooftops as the ferry headed out to sea. "
        "The water was still and the wind barely stirred the sails. Walking along the quiet deck, "
        "the passengers watched the town slide away behind them.\n");
    FileStore store(root.string());
    ReaderApp app(root.string(), "typography-overrides", true, true);
    Driver driver{app};
    assert(app.initialize()); driver.present();
    const auto apply = [&] {
        driver.tap(500, 1164); driver.present(); driver.complete_content();
        assert(app.view() == View::Reading);
    };
    const auto body = [&] {
        const auto& canvas = app.canvas();
        return std::vector(canvas.data(), canvas.data() + 392 * canvas.stride());
    };
    opened(app, epub); driver.present(); driver.complete_content();
    const auto anchor = app.saved_record()->anchor;
    const auto author = body();
    driver.typography();
    driver.tap(304, 1024); driver.present(); driver.complete_content();
    assert(body() != author && store.load_settings(epub).settings.original_weight_adjustment == 0);
    apply();
    const auto heavier = body();
    assert(heavier != author && app.saved_record()->anchor == anchor);
    assert(store.load_settings(epub).settings.original_weight_adjustment == 1);

    driver.typography();
    driver.tap(504, 728); driver.present(); driver.complete_content();
    driver.tap(594, 1068); driver.present(); driver.complete_content();
    apply();
    auto settings = store.load_settings(epub).settings;
    assert(!settings.original_epub && settings.justify && settings.original_weight_adjustment == 1);
    driver.typography();
    driver.tap(180, 1164); driver.present(); driver.complete_content();
    auto defaults = store.load_settings().settings;
    assert(!defaults.original_epub && defaults.justify && defaults.original_weight_adjustment == 0);

    opened(app, epub); driver.present(); driver.complete_content();
    driver.typography();
    driver.tap(180, 672); driver.present(); driver.complete_content();
    apply();
    assert(body() == heavier && app.saved_record()->anchor == anchor);
    assert(store.load_settings(epub).settings.justify);
    driver.typography();
    driver.tap(180, 1164); driver.present(); driver.complete_content();
    defaults = store.load_settings().settings;
    assert(defaults.original_epub && defaults.justify && defaults.original_weight_adjustment == 1);

    opened(app, txt); driver.present(); driver.complete_content();
    const auto justified = body();
    driver.typography();
    driver.tap(594, 1068); driver.present(); driver.complete_content();
    apply();
    const auto left = body();
    assert(left != justified && !store.load_settings(txt).settings.justify);
    opened(app, txt); driver.present(); driver.complete_content();
    assert(body() == left);
}

static void fullscreen_reading_test(const fs::path& root, const fs::path& font) {
    const std::string book = "Books/sample.txt";
    std::string text;
    for (int i = 0; i < 100; ++i)
        text += "The morning light came over the rooftops. Along the river, the streets were beginning to stir.\n";
    write(root / book, text);
    fs::create_directories(root / "Fonts");
    fs::copy_file(font, root / "Fonts/LXGWWenKai-Regular.ttf");
    FileStore store(root.string());
    Anchor position;
    const auto contains_ink = [](const ReaderApp& app, int top, int bottom) {
        for (int y = top; y < bottom; ++y)
            for (int x = 36; x < 648; ++x)
                if (app.canvas().pixel(x, y) < 15) return true;
        return false;
    };
    {
        use_unified_footer_layout(root);
        ReaderApp app(root.string(), "fullscreen", true, true);
        Driver driver{app};
        assert(app.initialize()); driver.present();
        opened(app, book); driver.present(); driver.complete_content();
        driver.key(Input::K3); driver.present();
        position = app.saved_record()->anchor;
        const auto ordinary = app.canvas().pixels();
        assert(!contains_ink(app, 24, 64) && !contains_ink(app, 1128, 1156));
        driver.typography(); driver.tap(504, 1068); driver.present();
        driver.close(); driver.present();
        assert(app.canvas().pixels() == ordinary && app.saved_record()->anchor == position);
        assert(!store.load_settings(book).settings.fullscreen_reading);
        driver.typography(); driver.tap(504, 1068); driver.present();
        driver.tap(500, 1140); driver.present(); driver.complete_content();
        assert(app.view() == View::Reading && app.saved_record()->anchor == position);
        assert(store.load_settings(book).settings.fullscreen_reading && !store.load_settings().settings.fullscreen_reading);
        assert(contains_ink(app, 24, 64) && contains_ink(app, 1128, 1156));
        const auto fullscreen = app.canvas().pixels();
        app.set_battery(75, true);
        assert(!app.pending_frame() && app.canvas().pixels() == fullscreen);
        assert(app.begin_sleep()); driver.present();
        assert(app.canvas().pixels() != fullscreen);
        app.cancel_sleep(); driver.present();
        assert(app.canvas().pixels() == fullscreen && app.saved_record()->anchor == position);
        driver.tap(650, 1168); driver.present();
        assert(app.view() == View::Reading && app.saved_record()->anchor != position);
        driver.tap(34, 1168); driver.present();
        assert(app.saved_record()->anchor == position && app.canvas().pixels() == fullscreen);
    }
    {
        use_unified_footer_layout(root);
        ReaderApp app(root.string(), "fullscreen", true, true);
        Driver driver{app};
        assert(app.initialize()); driver.present();
        opened(app, book); driver.present(); driver.complete_content();
        assert(app.saved_record()->anchor == position && contains_ink(app, 1128, 1156));
        driver.typography(); driver.tap(504, 1068); driver.present();
        driver.tap(500, 1140); driver.present(); driver.complete_content();
        assert(app.view() == View::Reading && app.saved_record()->anchor == position);
        assert(!store.load_settings(book).settings.fullscreen_reading);
        assert(!contains_ink(app, 24, 64) && !contains_ink(app, 1128, 1156));
    }
}

static void reading_defaults_test(const fs::path& root, const fs::path& fixtures, const fs::path& font) {
    const std::string epub = "Books/book.epub", txt = "Books/sample.txt";
    fs::create_directories(root / "Books");
    fs::copy_file(fixtures / "multi-part.epub", root / epub);
    std::string text;
    for (int i = 0; i < 100; ++i) text += "The morning light came over the rooftops.\n";
    write(root / txt, text);
    fs::create_directories(root / "Fonts");
    fs::copy_file(font, root / "Fonts/LXGWWenKai-Regular.ttf");
    FileStore store(root.string());
    const auto epub_settings = store.load_settings(epub).settings;
    const auto txt_settings = store.load_settings(txt).settings;
    assert(epub_settings.original_epub && epub_settings.fullscreen_reading);
    assert(!txt_settings.original_epub && txt_settings.fullscreen_reading);

    ReaderApp app(root.string(), "reading-defaults", true, true);
    Driver driver{app};
    assert(app.initialize()); driver.present();
    opened(app, txt); driver.present(); driver.complete_content();
    const auto marker_shown = [&] { return app.canvas().pixel(634, 4) < 15; };
    assert(app.view() == View::Reading && !marker_shown());
    driver.tap(342, 500); driver.present(); driver.refresh();
    driver.tap(634, 50); driver.present();
    driver.close(); driver.present();
    assert(app.view() == View::Reading && marker_shown());
    driver.tap(342, 500); driver.present(); driver.refresh();
    driver.tap(634, 50); driver.present();
    driver.close(); driver.present();
    assert(app.view() == View::Reading && !marker_shown());

    const int size = store.load_settings().settings.font_size_px;
    driver.typography(); driver.tap(628, 768); driver.present();
    driver.tap(180, 1164); driver.present(); driver.complete_content();
    const auto defaults = store.load_settings().settings;
    assert(defaults.font_size_px > size && defaults.original_epub && defaults.fullscreen_reading);
    assert(read(root / "PicoPage/settings.toml").find("original_epub = false") == std::string::npos);

    fs::copy_file(fixtures / "image-flow.epub", root / "Books/image.epub");
    opened(app, "Books/image.epub"); driver.present(); driver.complete_content();
    const auto image_ink = [&] { return app.canvas().pixel(100, 300) < 15; };
    assert(app.view() == View::Reading && image_ink());
    driver.tap(342, 500); driver.present();
    driver.tap(205, 1140); driver.present();
    assert(app.view() == View::Typography && image_ink() && !app.content_busy() && !app.pending_frame());
    driver.tap(628, 824); driver.present(); driver.complete_content();
    if (app.pending_frame()) driver.present();
    assert(app.view() == View::Typography && image_ink());
    driver.close(); driver.present();

    fs::copy_file(fixtures / "original-layout.epub", root / "Books/bleed.epub");
    opened(app, "Books/bleed.epub"); driver.present(); driver.complete_content();
    if (app.pending_frame()) driver.present();
    assert(app.view() == View::Reading && !marker_shown());
    driver.tap(342, 500); driver.present(); driver.refresh();
    driver.tap(634, 50); driver.present();
    driver.close(); driver.present(); driver.complete_content();
    if (app.pending_frame()) driver.present();
    assert(app.view() == View::Reading && marker_shown());
}

static void font_picker_test(const fs::path& root, const fs::path& fixtures, const fs::path& font, bool async) {
    fs::create_directories(root / "Books"); fs::create_directories(root / "Fonts");
    fs::copy_file(fixtures / "valid.epub", root / "Books/book.epub");
    fs::copy_file(font, root / "Fonts/LXGWWenKai-Regular.ttf");
    const auto local_font = root / "Fonts/LXGWWenKai-Regular.ttf";
    for (int i = 0; i < 14; ++i) {
        const auto name = (i < 10 ? "0" : "") + std::to_string(i) +
            (i == 13 ? "-a-very-long-font-name-that-wraps-onto-two-lines.ttf" : ".ttf");
        fs::create_hard_link(local_font, root / "Fonts" / name);
    }
    write(root / "Fonts/z-broken.ttf", "not a font");
    write(root / "PicoPage/settings.toml", "schema_version=1\n[reader]\nfont_weight='bold'\n");
    const auto library_header = [&] {
        ReaderApp reference(root.string(), "font-picker", true, async); Driver driver{reference};
        assert(reference.initialize()); driver.present();
        assert(reference.view() == View::Library);
        const auto& canvas = reference.canvas();
        return std::vector(canvas.data(), canvas.data() + 104 * canvas.stride());
    }();
    fs::create_hard_link(local_font, root / "Fonts/NotoSansSC-Regular.otf");
    FileStore store(root.string());
    ReaderApp app(root.string(), "font-picker", true, async); Driver d{app};
    assert(app.initialize()); d.present();
    assert(app.view() == View::Library);
    assert(std::equal(library_header.begin(), library_header.end(), app.canvas().pixels().begin()));
    opened(app, "Books/book.epub"); d.present();
    const auto saved = app.saved_record();
    const auto progress = read(root / "Books/book.epub.picopage/progress.json");
    const auto config = read(root / "PicoPage/settings.toml");
    const auto original_size = store.load_settings("Books/book.epub").settings.font_size_px;
    d.typography();
    d.tap(628, 824); d.present();
    const auto typography = app.canvas().pixels();
    d.tap(180, 824); d.present();
    assert(app.view() == View::Typography && app.canvas().pixel(624, 849) == 1);
    const auto initial = app.canvas().pixels();
    d.refresh();
    d.tap(540, 1040); d.present();
    assert(std::equal(initial.begin(), initial.begin() + 500 * 342, app.canvas().pixels().begin()));
    d.tap(540, 1040); assert(!app.pending_frame());
    d.tap(300, 760); assert(!app.pending_frame());
    d.tap(300, 660); d.present();
    d.tap(500, 1140); assert(!app.pending_frame());
    assert(read(root / "PicoPage/settings.toml") == config);
    d.tap(150, 1140); d.present();
    assert(app.canvas().pixels() == typography);
    d.tap(180, 824); d.present();
    assert(app.canvas().pixels() == initial);
    d.tap(300, 660); d.present();
    assert(app.canvas().pixel(624, 669) == 1 && app.canvas().pixel(624, 849) == 15);
    d.tap(140, 1040); d.present();
    d.refresh();
    d.tap(540, 1040); d.present();
    assert(app.canvas().pixel(624, 669) == 1);
    d.tap(150, 1140); d.present();
    assert(app.canvas().pixels() == typography);
    d.tap(180, 824); d.present();
    d.tap(300, 660); d.present();
    d.tap(140, 1040); d.present();
    d.tap(500, 1140); d.present();
    assert(store.load_settings("Books/book.epub").settings.font == "Fonts/LXGWWenKai-Regular.ttf");
    assert(read(root / "PicoPage/settings.toml") == config);
    const auto confirmed = app.canvas().pixels();
    d.tap(180, 824); d.present();
    assert(app.canvas().pixel(624, 669) == 1);
    for (int i = 0; i < 3; ++i) { d.tap(140, 1040); d.present(); }
    d.tap(140, 1040); assert(!app.pending_frame());
    d.tap(300, 660); d.present();
    d.tap(150, 1140); d.present();
    assert(app.canvas().pixels() == confirmed);
    assert(app.saved_record() == saved && read(root / "Books/book.epub.picopage/progress.json") == progress);
    d.tap(500, 1130); d.present(); d.complete_content();
    const auto settings = store.load_settings("Books/book.epub").settings;
    assert(settings.font == "Fonts/12.ttf" && settings.font_weight == "regular" && settings.font_size_px == original_size + 2);
    assert(app.saved_record()->anchor == saved->anchor);
    assert(read(root / "PicoPage/settings.toml") == config);
    d.typography(); d.tap(180, 824); d.present();
    d.tap(150, 1140); d.present();
    d.close(); d.present();
    assert(app.view() == View::Reading);
}

static void font_picker_image_test(const fs::path& root, const fs::path& fixtures, const fs::path& font) {
    fs::create_directories(root / "Books"); fs::create_directories(root / "Fonts");
    fs::copy_file(fixtures / "image-cover.epub", root / "Books/book.epub");
    const auto local_font = root / "Fonts/LXGWWenKai-Regular.ttf";
    fs::copy_file(font, local_font);
    for (int i = 0; i < 6; ++i)
        fs::create_hard_link(local_font, root / ("Fonts/Picker" + std::to_string(i) + ".ttf"));
    use_unified_footer_layout(root);
    ReaderApp app(root.string(), "font-picker-image", true, true); Driver d{app};
    assert(app.initialize()); d.present(); opened(app, "Books/book.epub"); d.present(); d.complete_content();
    const auto global_before = read(root / "PicoPage/settings.toml");
    const auto saved = app.saved_record();
    const auto progress = read(root / "Books/book.epub.picopage/progress.json");
    d.tap(342, 500); d.present();
    d.tap(205, 1140); d.present(); d.complete_content();
    assert(app.view() == View::Typography);
    d.tap(180, 768); d.present(); d.complete_content();
    assert(app.view() == View::Typography && !app.content_busy());
    const auto pixels = app.canvas().pixels();
    const auto decodes = graphics::image_decode_count();
    auto browse = [&](int x) {
        d.tap(x, 1040);
        assert(app.view() == View::Typography && !app.content_busy());
        assert(app.pending_frame() && app.pending_frame()->purpose == FramePurpose::Overlay);
        d.present();
        assert(graphics::image_decode_count() == decodes);
        assert(std::equal(pixels.begin(), pixels.begin() + 500 * app.canvas().stride(), app.canvas().pixels().begin()));
        assert(app.saved_record() == saved && read(root / "Books/book.epub.picopage/progress.json") == progress);
    };
    browse(540); d.refresh(); browse(140); browse(540);
    d.tap(300, 660);
    assert(app.view() == View::Loading && app.content_busy());
    d.present(); d.complete_content();
    const auto selected = app.canvas().pixels();
    const auto selected_decodes = graphics::image_decode_count();
    d.tap(140, 1040);
    assert(app.view() == View::Typography && !app.content_busy());
    d.present();
    assert(graphics::image_decode_count() == selected_decodes);
    assert(std::equal(selected.begin(), selected.begin() + 500 * app.canvas().stride(), app.canvas().pixels().begin()));
    d.tap(150, 1140); d.present(); d.complete_content();
    assert(app.view() == View::Typography);
    d.tap(628, 768); d.present(); d.complete_content();
    d.tap(304, 868); d.present(); d.complete_content();
    const auto draft_pixels = app.canvas().pixels();
    auto assert_draft = [&] {
        assert(app.view() == View::Typography);
        assert(std::equal(draft_pixels.begin() + 605 * app.canvas().stride(), draft_pixels.end(),
                          app.canvas().pixels().begin() + 605 * app.canvas().stride()));
        assert(app.saved_record() == saved);
        assert(read(root / "Books/book.epub.picopage/progress.json") == progress);
        assert(read(root / "PicoPage/settings.toml") == global_before);
    };
    for (int mode = 0; mode < 4; ++mode) {
        d.tap(180, 768); d.present(); d.complete_content();
        if (mode == 1) ContentJob::delay_starts_for_test(ContentJob::Kind::Image, std::chrono::seconds(30));
        if (mode == 3) ContentJob::fail_starts_for_test(ContentJob::Kind::Image, 1, ContentJob::StartFailure::InternalMemory);
        d.tap(300, 760); d.present();
        if (mode == 1) app.poll_background();
        if (mode >= 2) d.complete_content();
        d.tap(mode == 1 ? 300 : 150, mode == 1 ? 400 : 1140); d.present();
        assert_draft();
        d.complete_content();
        assert_draft();
        assert(!app.pending_frame());
        ContentJob::delay_starts_for_test(ContentJob::Kind::Image, std::chrono::milliseconds{});
        const auto cancelled = app.canvas().pixels();
        d.refresh();
        assert(app.canvas().pixels() == cancelled && !app.content_busy());
    }
    d.close(); d.present(); d.complete_content();
    assert(app.view() == View::Reading && app.saved_record() == saved);
    assert(read(root / "PicoPage/settings.toml") == global_before);
}

static void layout_review_test(const fs::path& root, const fs::path& fixtures, const fs::path& font, bool async) {
    fs::create_directories(root / "Books"); fs::create_directories(root / "Fonts");
    fs::copy_file(font, root / "Fonts/LXGWWenKai-Regular.ttf");
    if (async) fs::copy_file(font, root / "Fonts/LXGWWenKai-Medium.ttf");
    for (const auto name : {"a", "b", "c"}) fs::copy_file(fixtures / "valid.epub", root / (std::string("Books/") + name + ".epub"));
    FileStore store(root.string()); std::string detail;
    assert(store.save_last_book("Books/b.epub", detail, 0) == StoreStatus::Ok);
    assert(store.save_last_book("Books/a.epub", detail, 1704067200) == StoreStatus::Ok);
    use_unified_footer_layout(root);
    ReaderApp app(root.string(), "layout-review", true, async); Driver driver{app};
    assert(app.initialize()); driver.present();
    assert(app.can_long_press_at(300, 220));
    driver.tap(300, 480); driver.present(); driver.complete_content();
    assert(app.view() == View::Reading && store.load_last_book(detail) == std::optional<std::string>("Books/b.epub"));
    const auto saved = app.saved_record();
    const auto progress = read(root / "Books/b.epub.picopage/progress.json");
    driver.typography();
    const auto regular = app.canvas().pixels();
    driver.tap(240, 868); assert(!app.pending_frame());
    driver.tap(304, 868); driver.present(); assert(app.canvas().pixels() != regular);
    driver.refresh(); driver.close(); driver.present();
    assert(app.saved_record() == saved && read(root / "Books/b.epub.picopage/progress.json") == progress);
    assert(store.load_settings("Books/b.epub").settings.font_weight == "regular");
    driver.typography(); driver.tap(304, 868); driver.present();
    driver.tap(500, 1130); driver.present(); driver.complete_content();
    assert(store.load_settings("Books/b.epub").settings.font_weight == "medium" && app.saved_record()->anchor == saved->anchor);
    if (async) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (app.background_due()) {
            app.poll_background(); app.background_step();
            if (app.pending_frame()) driver.present();
            assert(std::chrono::steady_clock::now() < deadline);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        bool native_cache = false;
        for (const auto& item : fs::directory_iterator(root / "PicoPage/cache/pages"))
            native_cache = native_cache || read(item.path()).find("Fonts/LXGWWenKai-Medium.ttf") != std::string::npos;
        assert(native_cache);
    }
    driver.tap(342, 500); driver.present(); driver.tap(60, 50); driver.present();
    driver.tap(380, 384); driver.present();
    assert(store.load_settings().settings.library_sort == "name");
    driver.tap(380, 384); driver.present(); assert(store.load_settings().settings.library_sort == "name_desc");
    write(root / "PicoPage/settings.toml", "schema_version=9\n");
    driver.tap(380, 384); driver.present();
    assert(app.status() == "排序未保存，请检查 TF 卡或设置文件" && read(root / "PicoPage/settings.toml") == "schema_version=9\n");
    write(root / "PicoPage/settings.toml", "schema_version=1\n[library]\nsort='recent'\n");
    const auto library_root = root / "LibraryReview";
    fs::create_directories(library_root / "Books/z-folder");
    for (const auto name : {"a", "b", "c"})
        fs::copy_file(fixtures / "valid.epub", library_root / (std::string("Books/") + name + ".epub"));
    FileStore library_store(library_root.string());
    assert(library_store.save_last_book("Books/b.epub", detail, 0) == StoreStatus::Ok);
    assert(library_store.save_last_book("Books/a.epub", detail, 0) == StoreStatus::Ok);
    {
        use_unified_footer_layout(library_root);
        ReaderApp library(library_root.string(), "library-review", true, async); Driver d{library};
        assert(library.initialize()); d.present();
        assert(!library.can_long_press_at(300, 480));
        d.tap(600, 50); d.present(); d.tap(300, 560); d.present();
        assert(library.view() == View::InputSettings);
        d.tap(300, 260); d.present();
        assert(library_store.load_settings().settings.library_folders == "recent");
        d.tap(60, 50); d.present(); d.tap(60, 50); d.present();
        assert(library.view() == View::Library && library.can_long_press_at(300, 480));
    }
    write(library_root / "PicoPage/data/recent-books.txt", "invalid");
    write(library_root / "PicoPage/data/recent-books.txt.bak", "invalid");
    write(library_root / "Books/c.epub.picopage/progress.json", progress);
    {
        use_unified_footer_layout(library_root);
        ReaderApp library(library_root.string(), "library-review", true, async); Driver d{library};
        assert(library.initialize()); d.present();
        assert(!library.can_long_press_at(300, 480));
        d.tap(600, 50); d.present(); d.tap(300, 560); d.present();
        d.tap(300, 260); d.present();
        assert(library.status() == "最近阅读记录无法读取，暂按书名排序");
        d.tap(60, 50); d.present(); d.tap(60, 50); d.present();
        d.tap(300, 610); d.present(); d.complete_content();
        assert(library_store.load_last_book(detail) == std::optional<std::string>("Books/a.epub"));
        const auto last = library_root / "PicoPage/data/last-book.txt";
        const auto stamp = fs::file_time_type::clock::now() - std::chrono::hours(24);
        fs::last_write_time(last, stamp);
        const auto recorded_stamp = fs::last_write_time(last);
        const auto saved = library.saved_record();
        for (int i = 0; i < 2; ++i) { d.key(Input::K3); d.present(); d.complete_content(); }
        assert(fs::last_write_time(last) == recorded_stamp);
        assert(library.saved_record() && !(library.saved_record() == saved));
    }
    const auto canvas = [&] {
        use_unified_footer_layout(library_root);
        ReaderApp library(library_root.string(), "library-review", true, false); Driver d{library};
        assert(library.initialize()); d.present();
        return library.canvas().pixels();
    };
    const auto with_primary = canvas();
    fs::rename(library_root / "Books/c.epub.picopage/progress.json", library_root / "Books/c.epub.picopage/progress.json.bak");
    assert(canvas() == with_primary);
    fs::create_directory(library_root / "Books/c.epub.picopage/progress.json");
    assert(canvas() != with_primary);
    fs::remove(library_root / "Books/c.epub.picopage/progress.json");
    assert(canvas() == with_primary);
    fs::remove(library_root / "Books/c.epub.picopage/progress.json.bak");
    assert(canvas() != with_primary);
    if (async) {
        fs::create_directories(library_root / "Fonts");
        write(library_root / "PicoPage/data/recent-books.txt", "PPRECENT1\n");
        write(library_root / "PicoPage/data/recent-books.txt.bak", "PPRECENT1\n");
        fs::copy_file(font, library_root / "Fonts/Legacy-Regular.ttf");
        fs::copy_file(font, library_root / "Fonts/Legacy-Bold.ttf");
        write(library_root / "PicoPage/settings.toml", "schema_version=1\n[reader]\nfont='Fonts/Legacy-Bold.ttf'\n");
        use_unified_footer_layout(library_root);
        ReaderApp legacy(library_root.string(), "legacy-weight", true, true); Driver d{legacy};
        assert(legacy.initialize()); d.present(); opened(legacy, "Books/b.epub"); d.present();
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (legacy.background_due()) {
            legacy.poll_background(); legacy.background_step();
            if (legacy.pending_frame()) d.present();
            assert(std::chrono::steady_clock::now() < deadline);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        bool bold_cache = false;
        for (const auto& item : fs::directory_iterator(library_root / "PicoPage/cache/pages"))
            bold_cache = bold_cache || read(item.path()).find("Fonts/Legacy-Bold.ttf") != std::string::npos;
        assert(bold_cache);
        d.typography(); d.tap(304, 868); d.present();
        d.tap(500, 1130); d.present(); d.complete_content();
        const auto medium_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (legacy.background_due()) {
            legacy.poll_background(); legacy.background_step();
            if (legacy.pending_frame()) d.present();
            assert(std::chrono::steady_clock::now() < medium_deadline);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        bool regular_cache = false;
        for (const auto& item : fs::directory_iterator(library_root / "PicoPage/cache/pages"))
            regular_cache = regular_cache || read(item.path()).find("Fonts/Legacy-Regular.ttf") != std::string::npos;
        assert(regular_cache);
        fs::remove(library_root / "Books/b.epub.picopage/settings.toml");
        fs::remove(library_root / "Fonts/Legacy-Regular.ttf");
        write(library_root / "Books/weight.txt", "A plain text page for the unavailable weight notice.\n");
        for (const auto weight : {"medium", "light"}) {
            write(library_root / "PicoPage/settings.toml", std::string("schema_version=1\n[reader]\nfont='Fonts/Legacy-Bold.ttf'\nfont_weight='") + weight + "'\n");
            use_unified_footer_layout(library_root);
            ReaderApp unavailable(library_root.string(), "weight-unavailable", true, false); Driver check{unavailable};
            assert(unavailable.initialize()); check.present(); opened(unavailable, "Books/weight.txt"); check.present();
            assert(unavailable.status() == "所选字重不可用，保留字体原有字重");
        }
        fs::remove(library_root / "Fonts/Legacy-Bold.ttf");
        fs::copy_file(font, library_root / "Fonts/Legacy-Regular.ttf");
        fs::remove_all(library_root / "PicoPage/cache/pages");
        write(library_root / "PicoPage/settings.toml", "schema_version=1\n[reader]\nfont='Fonts/Legacy-Regular.ttf'\nfont_weight='bold'\n");
        use_unified_footer_layout(library_root);
        ReaderApp receiver(library_root.string(), "font-upload", true, true); Driver r{receiver};
        assert(receiver.initialize()); r.present();
        assert(receiver.prepare_portal()); r.present();
        r.portal({PortalPhase::Waiting, "PicoPage-0000", "12345678", "http://192.168.4.1", "", "", 0, ""}); r.present();
        fs::copy_file(font, library_root / "Fonts/Legacy-Bold.ttf");
        fs::copy_file(font, library_root / "Fonts/._Legacy-Bold.ttf");
        r.portal({PortalPhase::Closed, "", "", "", "", "", 0, ""}); r.present();
        assert(receiver.view() == View::Library);
        opened(receiver, "Books/b.epub"); r.present();
        const auto upload_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (receiver.background_due()) {
            receiver.poll_background(); receiver.background_step();
            if (receiver.pending_frame()) r.present();
            assert(std::chrono::steady_clock::now() < upload_deadline);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        bool uploaded_cache = false;
        for (const auto& item : fs::directory_iterator(library_root / "PicoPage/cache/pages"))
            uploaded_cache = uploaded_cache || read(item.path()).find("Fonts/Legacy-Bold.ttf") != std::string::npos;
        assert(uploaded_cache);
    }
}


// Fork: a "Chương N" label never ends a page without its title, and its separator is never shown.
// Light titles and drop caps: every scalar is placed once, counting agrees with drawing, nothing overlaps the capital.
static void book_opening_pages_test(const fs::path& font) {
    graphics::Font body;
    assert(body.open(font.string()));
    set_heading_font(kBuiltinTitleFont);
    graphics::AuthorFonts fonts;
    refresh_heading_face(fonts);
    assert(fonts.heading_slot == 1);
    const std::u32string tail = U"n text of a paragraph that runs over quite a few lines of the page, so that a capital has room beside it, and then it goes on for a while about nothing in particular, only to fill three whole lines at the smallest size of all, and stops.";
    struct Case { std::u32string first; bool capital; };
    const Case cases[] = {{U"N" + tail, true}, {U"\u1EA4" + tail, true}, {U"\u0110" + tail, true}, {U"\u1ECE " + tail, true},
        {U"\u201CN" + tail + U"\u201D", false}, {U"\u2013 N" + tail, false}, {U"n" + tail, false}, {U"No.", false},
        {U"A\u0301" + tail, false}, {U"No room here, only a short line.", false}};
    const std::vector<std::vector<std::u32string>> titles{{U"Chương 4: A Name"}, {U"Chương 4", U"A Name"}, {U"PHẦN MỘT", U"Chương 1", U"A Name"},
        {U"Phần thưởng"}, {U"A rather long chapter name that cannot fit one line at all, whatever the size, so it wraps"}};
    unsigned capitals = 0;
    for (const auto& item : cases) for (const auto& names : titles) for (int size = 15; size <= 56; size += 3) {
        Chapter chapter;
        chapter.resource = "chapter.xhtml";
        const auto block = [&](const std::u32string& text, BlockKind kind) {
            const auto begin = static_cast<std::uint32_t>(chapter.text.size());
            chapter.text += text;
            chapter.blocks.push_back({begin, static_cast<std::uint32_t>(chapter.text.size()), kind});
            TextRun run;
            run.begin = begin; run.end = static_cast<std::uint32_t>(chapter.text.size());
            chapter.runs.push_back(run);
            chapter.text += U"\n";
        };
        for (const auto& name : names) block(name, BlockKind::Heading);
        const auto first = chapter.text.size();
        block(item.first, BlockKind::Paragraph);
        block(U"* * *", BlockKind::Paragraph);
        for (int i = 0; i < 6; ++i) block(U"N" + tail, BlockKind::Paragraph);
        graphics::LayoutSpec spec;
        spec.left = 18; spec.width = 648; spec.top = 24; spec.height = 1148;
        spec.font_px = size; spec.line_height = size * 8 / 5; spec.paragraph_gap = size / 3; spec.indent_chars = 1;
        spec.justify = spec.limit_english_justification = spec.hanging_punctuation = spec.book_opening = true;
        spec.heading_font = kBuiltinTitleFont;
        std::vector<unsigned> seen(chapter.text.size());
        for (std::size_t start = 0; start < chapter.text.size();) {
            const auto page = plan_content(body, chapter, start, spec, true, {}, &fonts);
            assert(page.error.empty() && page.end > start && page.opening == (start == 0));
            const auto counted = plan_content(body, chapter, start, spec, false, {}, &fonts);
            assert(counted.end == page.end);
            int previous = 0;
            for (const auto& line : page.lines) { assert(line.top >= previous && line.bottom <= spec.top + spec.height + 1); previous = line.top; }
            for (const auto& glyph : page.glyphs) if (!glyph.generated)
                for (unsigned i = 0; i < glyph.source_scalars; ++i) ++seen[glyph.index + i];
            if (page.initial_rows) {
                assert(item.capital && page.initial_start == first && start == 0);
                const auto& capital = *std::find_if(page.glyphs.begin(), page.glyphs.end(), [&](const auto& g) { return g.index == first; });
                assert(capital.font_slot == 1 && capital.font_px > 2 * size && capital.font_px <= 210);
                const auto row = std::find_if(page.lines.begin(), page.lines.end(), [&](const auto& l) { return l.start == first; });
                assert(row + 2 < page.lines.end() && capital.baseline == (row + 2)->baseline);
                for (const auto& glyph : page.glyphs)
                    if (glyph.index > first && glyph.index < (row + 2)->end) assert(glyph.x >= capital.x + capital.advance);
                ++capitals;
            } else if (start == 0 && item.capital && size <= 33) assert(false && "expected a drop cap");
            graphics::Canvas canvas;
            assert(graphics::render_page(canvas, body, page, 1, {}, &fonts));
            for (const auto& line : page.lines)
                if (chapter.text[line.start] == U'*') {
                    int left = 684, right = 0;
                    for (const auto& glyph : page.glyphs) if (glyph.index >= line.start && glyph.index < line.end) {
                        left = std::min(left, glyph.x); right = std::max(right, glyph.x + glyph.advance);
                    }
                    assert(std::abs(left + right - 684) <= 2);
                }
            start = page.end;
            while (start < chapter.text.size() && chapter.text[start] == U'\n') ++start;
        }
        for (std::size_t i = 0; i < seen.size(); ++i) {
            const auto c = chapter.text[i];
            if (c == U'\n' || c == U' ' || seen[i] == 1) continue;
            // Only the ": " between a label and its name is left out.
            assert(seen[i] == 0 && c == U':' && i == 8);
        }
    }
    set_heading_font({});
    assert(capitals > 100);
}
static void chapter_label_pages_test(const fs::path& font) {
    graphics::Font body;
    assert(body.open(font.string()));
    unsigned labels = 0;
    for (int paragraphs = 1; paragraphs < 9; ++paragraphs) for (int size = 20; size <= 40; size += 2) {
        Chapter chapter;
        chapter.resource = "chapter.xhtml";
        std::vector<std::pair<std::size_t, std::size_t>> gaps;  // separators between a label and its title
        const auto block = [&](const std::u32string& text, BlockKind kind) {
            const auto begin = static_cast<std::uint32_t>(chapter.text.size());
            chapter.text += text;
            chapter.blocks.push_back({begin, static_cast<std::uint32_t>(chapter.text.size()), kind});
            TextRun run;
            run.begin = begin; run.end = static_cast<std::uint32_t>(chapter.text.size());
            chapter.runs.push_back(run);
            chapter.text += U"\n";
        };
        for (int n = 0; n < 12; ++n) {
            const auto begin = chapter.text.size();
            gaps.emplace_back(begin + 8, begin + 10);
            block(U"Chương 1: A long chapter name that needs more than one line at most sizes", BlockKind::Heading);
            for (int i = 0; i < paragraphs; ++i)
                block(U"Plain text of a paragraph that runs over a few lines of the page and then stops here.", BlockKind::Paragraph);
        }
        graphics::LayoutSpec spec;
        spec.font_px = size; spec.line_height = size * 8 / 5; spec.paragraph_gap = size / 3;
        for (std::size_t start = 0; start < chapter.text.size();) {
            const auto page = plan_content(body, chapter, start, spec, true);
            assert(page.error.empty() && page.end > start);
            for (const auto& [separator, title] : gaps) {
                assert(page.end != separator);
                for (const auto& line : page.lines) {
                    assert(line.start < separator || line.start >= title);
                    labels += line.end == separator;
                }
            }
            const auto counted = plan_content(body, chapter, start, spec, false);
            assert(counted.end == page.end);
            start = page.end;
            while (start < chapter.text.size() && chapter.text[start] == U'\n') ++start;
        }
    }
    assert(labels > 100);
}

// Fork: how a chapter's number and name are told apart, whatever way the book writes them.
static void title_forms_test(const fs::path& font) {
    graphics::Font body;
    assert(body.open(font.string()));
    struct Case { std::u32string title; std::size_t name; };  // name: where the second line starts, 0 for one line
    const Case cases[] = {
        {U"Chương 1: Gió", 10}, {U"CHƯƠNG 12 - Gió", 12}, {U"Chương 7. Gió", 10}, {U"Chương 12 Gió", 10}, {U"3: Gió", 3}, {U"VI. Gió", 4},
        {U"05 - Gió", 5}, {U"Quyển 2 Chương 5: Gió", 18}, {U"Chương Mười Hai: Gió", 17}, {U"Chapter 3: Wind", 11}, {U"Hồi 5: Gió", 7},
        {U"1984", 0}, {U"7 Chú lùn", 0}, {U"2.5 triệu", 0}, {U"12/3", 0}, {U"X-Men", 0}, {U"Bài hát 3", 0}, {U"Phần thưởng", 0},
        {U"Phần 2 của tôi", 0}, {U"Thứ 3 Ngày Tận Thế", 0}, {U"Chương 8", 0},
        {U"Chương 9:", 0}, {U"12", 0}, {U"IV", 0}, {U"Bảy", 0}, {U"Mười Hai", 0}, {U"Thư", 0}, {U"Ba mẹ", 0}, {U"MỞ ĐẦU", 0}};
    for (const auto& item : cases) {
        Chapter chapter;
        chapter.resource = "chapter.xhtml";
        const auto block = [&](const std::u32string& text, BlockKind kind) {
            const auto begin = static_cast<std::uint32_t>(chapter.text.size());
            chapter.text += text;
            chapter.blocks.push_back({begin, static_cast<std::uint32_t>(chapter.text.size()), kind});
            TextRun run;
            run.begin = begin; run.end = static_cast<std::uint32_t>(chapter.text.size());
            chapter.runs.push_back(run);
            chapter.text += U"\n";
        };
        block(item.title, BlockKind::Heading);
        for (int i = 0; i < 3; ++i) block(U"Plain text of a paragraph that runs over a few lines of the page and then stops here.", BlockKind::Paragraph);
        graphics::LayoutSpec spec;
        spec.font_px = 25; spec.line_height = 40; spec.book_opening = true;
        const auto page = plan_content(body, chapter, 0, spec, true);
        assert(page.error.empty());
        std::vector<std::size_t> starts;
        for (const auto& line : page.lines) if (line.start < item.title.size()) starts.push_back(line.start);
        const auto wanted = item.name ? std::vector<std::size_t>{0, item.name} : std::vector<std::size_t>{0};
        if (starts != wanted) std::cerr << "Title form " << (&item - cases) << " starts lines at " << (starts.size() > 1 ? starts[1] : 0) << "\n";
        assert(starts == wanted);
        // A number on a line of its own is flanked by dashes in every form; a title that only contains one is not.
        const bool number = item.name || item.title == U"Chương 8" || item.title == U"Chương 9:" || item.title == U"12" ||
                            item.title == U"IV" || item.title == U"Bảy" || item.title == U"Mười Hai";
        assert((page.number_dashes.px > 0) == number);
        if (!number) continue;
        graphics::Canvas canvas, without;
        auto bare = page;
        bare.number_dashes = {};
        assert(graphics::render_page(canvas, body, page) && graphics::render_page(without, body, bare));
        const auto& dashes = page.number_dashes;
        int left = 0, right = 0;
        for (int y = 0; y < canvas.height(); ++y)
            for (int x = 0; x < canvas.width(); ++x) {
                if (canvas.pixel(x, y) == without.pixel(x, y)) continue;
                assert(y > dashes.baseline - dashes.px && y < dashes.baseline && (x < dashes.left || x >= dashes.right));
                ++(x < dashes.left ? left : right);
            }
        assert(left > dashes.px / 2 && right > dashes.px / 2);
    }
}

// Fork: notes whose back-link stands at the end, and notes on words of the text, belong at the page bottom too.
static void endnotes_test(const fs::path& root, const fs::path& fixtures, const fs::path& font) {
    fs::create_directories(root);
    FileStore store(root.string());
    EpubDocument document;
    std::string error;
    assert(document.open((fixtures / "stream-endnotes.epub").string(), error));
    Chapter chapter;
    assert(load_content(store, document, 0, chapter, error, ChapterLoad::Reading, 0, {}));
    bool stable = false;
    prepare_embedded_fonts(store, document, chapter, stable, {});
    const auto& marks = chapter_notes(chapter, true);
    const std::vector<std::u32string> expected{U"Gobi: Một vùng hoang mạc.", U"maser: Khuếch đại vi sóng."};
    assert(chapter.links.size() == 4 && marks.texts == expected && marks.bodies.empty());
    // The sign gives way to its word in bold; a word that links to its note is bold as well.
    const auto word = [&](const std::u32string& text) {
        const auto at = static_cast<std::uint32_t>(chapter.text.find(text));
        return std::make_pair(at, at + static_cast<std::uint32_t>(text.size()));
    };
    const std::vector<std::pair<std::uint32_t, std::uint32_t>> terms{word(U"Gobi"), word(U"maser")}, sign{word(U"*")};
    assert(marks.terms == terms && marks.bold == terms && marks.hidden == sign);
    graphics::Font body;
    assert(body.open(font.string()));
    graphics::LayoutSpec spec;
    spec.font_px = 25; spec.line_height = 40; spec.page_notes = true;
    const auto page = plan_content(body, chapter, 0, spec, true);
    assert(page.error.empty() && page.notes.size() == 2);
    std::size_t bold = 0;
    for (const auto& glyph : page.glyphs) {
        assert(glyph.scalar != U'*');
        const bool term = std::any_of(terms.begin(), terms.end(), [&](const auto& range) { return glyph.index >= range.first && glyph.index < range.second; });
        assert(glyph.bold == term);
        bold += term;
    }
    assert(bold == 9);
    // With the notes at the page foot switched off, the text stays as the book has it.
    spec.page_notes = false;
    Chapter list;
    assert(load_content(store, document, 2, list, error, ChapterLoad::Reading, 0, {}));
    const auto arrow = [&](bool notes) {
        spec.page_notes = notes;
        const auto shown = plan_content(body, list, 0, spec, true);
        assert(shown.error.empty() && !shown.glyphs.empty());
        return std::count_if(shown.glyphs.begin(), shown.glyphs.end(), [](const auto& glyph) { return glyph.scalar == 0x21a9; });
    };
    assert(arrow(true) == 0 && arrow(false) == 2);
    const auto plain = plan_content(body, chapter, 0, spec, true);
    assert(std::none_of(plain.glyphs.begin(), plain.glyphs.end(), [](const auto& glyph) { return glyph.bold; }));
    assert(std::any_of(plain.glyphs.begin(), plain.glyphs.end(), [](const auto& glyph) { return glyph.scalar == U'*'; }));

    // A bookmark quotes the page the way it is shown.
    fs::create_directories(root / "Books"); fs::create_directories(root / "Fonts");
    fs::copy_file(fixtures / "stream-endnotes.epub", root / "Books/a.epub");
    fs::copy_file(font, root / "Fonts/LXGWWenKai-Regular.ttf");
    write(root / "PicoPage/settings.toml", "schema_version = 1\n[system]\nlanguage = \"vi\"\nui_font = \"serif\"\n[onboarding]\ndone = true\n"
          "[reader]\nfont = \"Fonts/LXGWWenKai-Regular.ttf\"\npage_notes = true\noriginal_epub = false\n");
    ReaderApp app(root.string()); Driver d{app};
    assert(app.initialize()); d.present();
    opened(app, "Books/a.epub"); d.present();
    d.tap(342, 500); d.present();
    d.tap(634, 50); d.present();
    std::string saved;
    for (const auto& entry : fs::recursive_directory_iterator(root)) {
        if (!entry.is_regular_file() || entry.path().extension() == ".ttf" || entry.path().extension() == ".epub") continue;
        std::ifstream file(entry.path(), std::ios::binary);
        const std::string text(std::istreambuf_iterator<char>(file), {});
        if (text.find("sa mạc Gobi có một maser") != std::string::npos) saved = text;
    }
    assert(!saved.empty());
}

// Fork: a note sign may be any symbol; it never shows, nor does the way back. The way to another place in the book stays.
static void sign_notes_test(const fs::path& root, const fs::path& fixtures, const fs::path& font) {
    FileStore store(root.string());
    EpubDocument document;
    std::string error;
    assert(document.open((fixtures / "stream-sign-notes.epub").string(), error));
    graphics::Font body;
    assert(body.open(font.string()));
    graphics::LayoutSpec spec;
    spec.font_px = 25; spec.line_height = 40; spec.width = 600; spec.page_notes = true;
    const auto shown = [&](std::size_t index, Chapter& chapter) {
        assert(load_content(store, document, index, chapter, error, ChapterLoad::Reading, 0, {}));
        bool stable = false;
        prepare_embedded_fonts(store, document, chapter, stable, {});
        const auto page = plan_content(body, chapter, 0, spec, true);
        assert(page.error.empty());
        std::u32string text;
        for (const auto& glyph : page.glyphs) text += glyph.scalar;
        return text;
    };
    Chapter chapter, list;
    const auto text = shown(0, chapter);
    assert(text.find(U'\u29be') == std::u32string::npos && text.find(U'\u273d') == std::u32string::npos && text.find(U'\u2192') != std::u32string::npos);
    assert(text.find(U"của") != std::u32string::npos && text.find(U"sách.") != std::u32string::npos);
    const auto& marks = chapter_notes(chapter, true);
    assert((marks.texts == std::vector<std::u32string>{U"Shiva: Vị thần Hindu.", U"Paul McCartney: nhạc sĩ.", U"trăng: Không có đường quay lại."}) ||
           (marks.texts == std::vector<std::u32string>{U"Shiva: Vị thần Hindu.", U"Paul McCartney: nhạc sĩ.", U"Mặt trăng: Không có đường quay lại."}));
    assert(marks.bold.size() == 3 && marks.hidden.size() == 3);
    const auto notes = shown(2, list);
    assert(notes.find(U'\u21bb') == std::u32string::npos && notes.find(U"Hindu.") != std::u32string::npos);
}

// Fork: every line of a verse under the title is centred, the text after it is not; short lines of the text itself stay as they are.
static void verse_test(const fs::path& root, const fs::path& fixtures, const fs::path& font) {
    FileStore store(root.string());
    EpubDocument document;
    std::string error;
    assert(document.open((fixtures / "stream-verses.epub").string(), error));
    graphics::Font body;
    assert(body.open(font.string()));
    graphics::LayoutSpec spec;
    spec.font_px = 25; spec.line_height = 40; spec.width = 600; spec.height = 1200;
    // Lines with as much room at the left as at the right.
    const auto centred = [&](std::size_t index) {
        Chapter chapter;
        assert(load_content(store, document, index, chapter, error, ChapterLoad::Reading, 0, {}));
        const auto page = plan_content(body, chapter, 0, spec, true);
        assert(page.error.empty());
        std::map<int, std::pair<int, int>> rows;
        for (const auto& glyph : page.glyphs) {
            const int right = glyph.x + body.advance(glyph.scalar);
            auto [row, added] = rows.try_emplace(glyph.baseline, glyph.x, right);
            if (!added) row->second = {std::min(row->second.first, glyph.x), std::max(row->second.second, right)};
        }
        std::string result;
        const int left = spec.left, right = spec.left + spec.width;
        for (const auto& [baseline, row] : rows)
            result += row.first - left > 40 && std::abs((row.first - left) - (right - row.second)) <= 12 ? 'c' : '-';
        return result;
    };
    const auto first = centred(0), second = centred(1), third = centred(2);
    if (first.substr(0, 7) != "cccccc-" || second.substr(0, 5) != "ccc--" || third.substr(0, 7) != "c------") std::cerr << first << " " << second << " " << third << "\n";
    assert(first.substr(0, 7) == "cccccc-" && second.substr(0, 5) == "ccc--" && third.substr(0, 7) == "c------");
}

// Fork: a number that opens a note gives way to its word in bold; the numbers of the text stay. A chapter with tags
// closed in the wrong order is still read.
static void numbered_notes_test(const fs::path& root, const fs::path& fixtures, const fs::path& font) {
    FileStore store(root.string());
    EpubDocument document;
    std::string error;
    assert(document.open((fixtures / "stream-numbered-notes.epub").string(), error));
    Chapter chapter;
    assert(load_content(store, document, 0, chapter, error, ChapterLoad::Reading, 0, {}));
    bool stable = false;
    prepare_embedded_fonts(store, document, chapter, stable, {});
    const auto& marks = chapter_notes(chapter, true);
    const std::vector<std::u32string> expected{U"Krupp: Hãng thép.", U"Jungmann: Người trẻ.", U"Keine Uhr hie: Không có đồng hồ.",
                                              U"Vienna: 4 triệu dân.", U"Berlin: 50 quận.", U"6 Hay Bá Linh."};
    if (marks.texts != expected) for (const auto& text : marks.texts) { for (const auto c : text) std::cerr << (c < 128 ? static_cast<char>(c) : '?'); std::cerr << "\n"; }
    assert(marks.texts == expected && marks.bold.size() == 5 && marks.hidden.size() == 5);
    graphics::Font body;
    assert(body.open(font.string()));
    graphics::LayoutSpec spec;
    spec.font_px = 25; spec.line_height = 40; spec.page_notes = true;
    const auto shown = [&](int width) {
        spec.width = width;
        const auto page = plan_content(body, chapter, 0, spec, true);
        assert(page.error.empty());
        std::u32string text;
        std::size_t line = 0;
        for (const auto& glyph : page.glyphs) {
            while (line + 1 < page.lines.size() && glyph.index >= page.lines[line].end) { ++line; if (!text.empty() && text.back() != U' ') text += U' '; }
            text += glyph.scalar;
        }
        return text;
    };
    const std::u32string wanted = U"Cứng như thép Krupp\". Một Jungmann tuyệt vời, năm 1930 có 12 người. \"Keine Uhr hie!\" Lukas kêu. Về Vienna, rồi Berlin6.";
    for (const int width : {600, 420, 300, 261, 240}) {
        const auto text = shown(width);
        if (text.substr(0, wanted.size()) != wanted) for (const auto c : text) std::cerr << (c < 128 ? static_cast<char>(c) : '?');
        assert(text.substr(0, wanted.size()) == wanted);
    }

    Chapter broken;
    assert(load_content(store, document, 1, broken, error, ChapterLoad::Reading, 0, {}));
    assert(broken.last_part && broken.text.find(U"Hai2 của Clarke.") != std::u32string::npos && broken.text.find(U"Đoạn cuối.") != std::u32string::npos);
    assert(load_content(store, document, 1, broken, error, ChapterLoad::Layout, 0, {}));
}

struct Ink { int top = 1216, bottom = 0, number = 1216; };
static Ink page_ink(const ReaderApp& app) {
    Ink found;
    for (int y = 0; y < 1216; ++y) for (int x = 0; x < 620; ++x) {
        if (app.canvas().pixel(x, y) >= 8) continue;
        if (y < 1172) { found.top = std::min(found.top, y); found.bottom = std::max(found.bottom, y); }
        else found.number = std::min(found.number, y);
    }
    return found;
}

// Fork: a note is shown to its last word, however long it is and however many paragraphs it has.
static void long_notes_test(const fs::path& root, const fs::path& fixtures, const fs::path& font) {
    fs::create_directories(root / "Books"); fs::create_directories(root / "Fonts");
    fs::copy_file(fixtures / "stream-long-notes.epub", root / "Books/a.epub");
    fs::copy_file(font, root / "Fonts/LXGWWenKai-Regular.ttf");
    {
        FileStore store(root.string());
        EpubDocument document;
        std::string error;
        assert(document.open((root / "Books/a.epub").string(), error));
        Chapter chapter;
        assert(load_content(store, document, 0, chapter, error, ChapterLoad::Reading, 0, {}));
        bool stable = false;
        prepare_embedded_fonts(store, document, chapter, stable, {});
        const auto& texts = chapter_notes(chapter, true).texts;
        assert(texts.size() == 2 && texts[0].size() > 3000 && texts[0].substr(texts[0].size() - 5) == U" Hết.");
        assert(texts[1] == U"cổ: Đoạn đầu.\nĐoạn giữa.\nĐoạn cuối.");
    }
    write(root / "PicoPage/settings.toml", "schema_version = 1\n[system]\nlanguage = \"vi\"\nui_font = \"serif\"\n[onboarding]\ndone = true\n"
          "[reader]\nfont = \"Fonts/LXGWWenKai-Regular.ttf\"\nfont_size_px = 25\nfullscreen_reading = true\npage_notes = true\noriginal_epub = false\n");
    ReaderApp app(root.string()); Driver d{app};
    assert(app.initialize()); d.present();
    opened(app, "Books/a.epub"); d.present();
    const auto page = app.canvas().pixels();
    const auto anchor = app.saved_record()->anchor;
    for (const bool keys : {false, true}) {
        d.tap(342, 1150); d.present();  // the "read on" line at the page foot
        std::vector<std::vector<std::uint8_t>> cards{app.canvas().pixels()};
        assert(cards.front() != page);
        const auto step = [&](bool forward) { if (keys) d.key(forward ? Input::K3 : Input::K1); else d.tap(forward ? 500 : 100, 600); d.present(); };
        for (int i = 0; i < 20; ++i) {
            step(true);
            if (app.canvas().pixels() == page) break;
            cards.push_back(app.canvas().pixels());
            assert(cards.back() != cards[cards.size() - 2]);
        }
        assert(cards.size() >= 3 && app.canvas().pixels() == page && app.saved_record()->anchor == anchor);
        d.tap(342, 1150); d.present(); step(true); step(false);
        assert(app.canvas().pixels() == cards.front());
        d.tap(342, 30); d.present();  // beside the card
        assert(app.view() == View::Reading && app.canvas().pixels() == page);
    }
    // A full page of text keeps to the top and bottom margins; the page number does not move.
    const auto second_page = [&](const char* margins) {
        write(root / "PicoPage/settings.toml", std::string("schema_version = 1\n[system]\nlanguage = \"vi\"\nui_font = \"serif\"\n[onboarding]\ndone = true\n"
              "[reader]\nfont = \"Fonts/LXGWWenKai-Regular.ttf\"\nfont_size_px = 25\nfullscreen_reading = true\npage_number = true\noriginal_epub = false\n") + margins);
        fs::remove_all(root / "Books/a.epub.picopage");
        ReaderApp reader(root.string()); Driver driver{reader};
        assert(reader.initialize()); driver.present();
        opened(reader, "Books/a.epub"); driver.present();
        driver.key(Input::K3); driver.present();
        return page_ink(reader);
    };
    const auto even = second_page(""), wide = second_page("margin_top_px = 48\nmargin_bottom_px = 64\n");
    assert(even.bottom > 1172 - 60 && wide.top == even.top + 24 && wide.bottom <= 1172 - 40 && wide.bottom > 1172 - 100 && wide.number == even.number);
}

// Fork: the words a footnote sign belongs to. One word is taken when the note does not tell (user's choice).
static void note_term_test() {
    const auto term = [](std::u32string_view text, std::u32string_view note, bool named) {
        const auto found = app_detail::note_term(text, 0, text.size(), note);
        assert(found.end == found.begin || found.in_note == named);
        return std::u32string(text.substr(found.begin, found.end - found.begin));
    };
    assert(term(U"phương trình của thủy động lực học", U"Thủy động lực học, còn được gọi là động từ học chất lỏng.", true) == U"thủy động lực học");
    assert(term(U"có phương trình Maxwell", U"Phương trình Maxwell bao gồm bốn phương trình.", true) == U"phương trình Maxwell");
    assert(term(U"ở Trung Quốc, Trương Cư Chính", U"Trương Cư Chính (1525-1582), tự Thúc Đại.", true) == U"Trương Cư Chính");
    assert(term(U"một bức của Van Gogh", U"Họa sĩ người Hà Lan.", false) == U"Van Gogh");
    assert(term(U"thầy nói “từ hóa dư”", U"Từ hóa dư là phần còn lại.", true) == U"từ hóa dư");
    assert(term(U"nghe tiếng thổi huân", U"Nhạc cụ cổ bằng đất nung.", false) == U"huân");
    assert(term(U"một thứ vũ khí", U"Ý chỉ bom nguyên tử.", false) == U"khí");
    assert(term(U"nói: \"Für spätter! Für spätter!\" ", U"Để dành cho lần sau.", false) == U"Für spätter! Für spätter");
    assert(term(U"Hắn đáp: \"Tôi không biết gì về việc đó Hans\"", U"Một cái tên.", false) == U"Hans");
    assert(term(U"Một Jungmann", U"Người trẻ.", false) == U"Jungmann");
    assert(term(U"trong phòng 301", U"Số phòng giả định.", false) == U"301");
    assert(term(U"", U"Ghi chú.", false).empty() && term(U"“ ", U"Ghi chú.", false).empty());
}

// Fork: the home screen and the library name books by the title inside the file, read once in the background.
static void book_titles_test(const fs::path& root, const fs::path& fixtures, const fs::path& font) {
    using app_detail::usable_book_title;
    assert(usable_book_title("Sét Hòn", "Set Hon.epub") == "Sét Hòn");
    assert(usable_book_title("Se\u0301t Ho\u0300n", "a.epub") == "Sét Hòn");
    assert(usable_book_title("Set Hon", "Sét Hòn.epub").empty() && usable_book_title("Set Hon", "sethon.epub") == "Set Hon");
    assert(usable_book_title("a.epub", "a.epub").empty() && usable_book_title(" \n", "a.epub").empty() && usable_book_title("Unknown", "a.epub").empty());
    const auto index = app_detail::BookTitles{}.with({{"Books/b", 1, 2, "B"}, {"Books/a", 3, 4, ""}, {"Books/ab", 5, 6, "AB"}});
    const auto more = index->with({{"Books/b", 7, 8, "Bê"}, {"Books/0", 9, 1, "Không"}, {"Books/t\tab", 1, 1, "x"}});
    assert(index->size() == 3 && index->title("Books/b") == "B" && index->contains("Books/a") && index->title("Books/a").empty());
    assert(more->size() == 4 && more->title("Books/b") == "Bê" && more->title("Books/ab") == "AB" && more->title("Books/0") == "Không");
    assert(more->current("Books/b", 7, 8) && !more->current("Books/b", 1, 2) && !more->contains("Books/") && !more->contains("Books/abc"));

    const auto card = [&](const std::string& name, const std::vector<std::pair<std::string, std::string>>& books) {
        const auto path = root / name;
        fs::create_directories(path / "Books"); fs::create_directories(path / "Fonts");
        for (const auto& [file, fixture] : books) fs::copy_file(fixtures / (fixture + ".epub"), path / "Books" / (file + ".epub"));
        fs::copy_file(font, path / "Fonts/LXGWWenKai-Regular.ttf");
        write(path / "PicoPage/settings.toml", "schema_version = 1\n[system]\nlanguage = \"vi\"\nui_font = \"serif\"\n[onboarding]\ndone = true\n"
              "[library]\nflat = true\nview = \"grid\"\nsort = \"name\"\n[reader]\nfont = \"Fonts/LXGWWenKai-Regular.ttf\"\n");
        return path;
    };
    struct Shown { std::vector<std::uint8_t> first, settled; };
    const auto show = [&](const fs::path& path) {
        ReaderApp app(path.string(), "titles", true, true); Driver d{app};
        assert(app.initialize());
        Shown shown{app.canvas().pixels(), {}};
        d.present();
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (app.background_due() || app.pending_frame()) {
            app.poll_background();
            if (app.pending_frame()) d.present();
            assert(std::chrono::steady_clock::now() < deadline);
            std::this_thread::yield();
        }
        shown.settled = app.canvas().pixels();
        return shown;
    };
    const auto saved = [](const fs::path& path) {
        std::ifstream file(path / "PicoPage/cache/book-titles.v1", std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(file), {});
    };
    const std::string title = "Sét Hòn - Tử Thần";
    const auto titled = card("Titled", {{"set hon", "titled-accents"}});
    const auto named = card("Named", {{title, "titled-plain"}});
    const auto first = show(titled);
    assert(first.first != first.settled && first.settled == show(named).settled);
    assert(saved(titled).find("Books/set hon.epub\t") != std::string::npos && saved(titled).find("\t" + title + "\n") != std::string::npos);
    // The next start draws the title at once and reads no book again.
    const auto written = fs::last_write_time(titled / "PicoPage/cache/book-titles.v1");
    const auto second = show(titled);
    assert(fs::last_write_time(titled / "PicoPage/cache/book-titles.v1") == written && second.first != first.first);
    assert(show(card("Marks", {{"set hon", "titled-marks"}})).settled == first.settled);
    // Another book under the same name brings its own title.
    fs::remove(titled / "Books/set hon.epub");
    fs::copy_file(fixtures / "titled-other.epub", titled / "Books/set hon.epub");
    fs::last_write_time(titled / "Books/set hon.epub", fs::file_time_type::clock::now() + std::chrono::hours(1));
    show(titled);
    assert(saved(titled).find("\tTam Thể\n") != std::string::npos && saved(titled).find(title) == std::string::npos);
    // A damaged book keeps its file name and does not stop the others.
    const auto mixed = card("Mixed", {{"a", "stream-malformed"}, {"b", "titled-accents"}, {"c", "titled-other"}});
    write(mixed / "Books/0.epub", "not a book");
    show(mixed);
    const auto all = saved(mixed);
    assert(all.find("Books/0.epub\t") != std::string::npos && all.find(title) != std::string::npos && all.find("Tam Thể") != std::string::npos);
}

// Fork: the battery outline fills with gray as far as the charge goes; the number stays black on top.
static void battery_fill_test(const fs::path& root, const fs::path& fixtures, const fs::path& font) {
    fs::create_directories(root / "Books"); fs::create_directories(root / "Fonts");
    fs::copy_file(fixtures / "valid.epub", root / "Books/a.epub");
    fs::copy_file(font, root / "Fonts/LXGWWenKai-Regular.ttf");
    write(root / "PicoPage/settings.toml", "schema_version = 1\n[system]\nlanguage = \"vi\"\nui_font = \"serif\"\n[onboarding]\ndone = true\n"
          "[library]\nhome = \"dashboard\"\n[reader]\nfont = \"Fonts/LXGWWenKai-Regular.ttf\"\n");
    int last = -1;
    for (const int percent : {1, 25, 50, 75, 100}) {
        ReaderApp app(root.string()); Driver d{app};
        app.set_battery(percent, false, false);
        assert(app.initialize()); d.present();
        int gray = 0, black = 0;
        for (int x = 600; x < 670; ++x)
            for (int y = 0; y < 60; ++y) {
                gray += app.canvas().pixel(x, y) == 11;
                black += app.canvas().pixel(x, y) == 1;
            }
        assert(gray > last && black > 150);
        last = gray;
    }
    assert(last > 400);
}

static void dotted_label_test() {
    const std::pair<const char*, const char*> cases[] = {
        {"9: NGỌN HẢI ĐĂNG", "9. NGỌN HẢI ĐĂNG"}, {"9 : ngọn hải đăng", "9. ngọn hải đăng"}, {"7: [SETI@home]", "7. [SETI@home]"},
        {"Chương 9: Gió", "Chương 9. Gió"}, {"9. Gió", "9. Gió"}, {"3 - Gió", "3 - Gió"}, {"10:30", "10:30"}, {"Phần 1", "Phần 1"},
        {"MỞ ĐẦU", "MỞ ĐẦU"}, {"Sét: hòn", "Sét: hòn"}, {"", ""}};
    for (const auto& [title, wanted] : cases) assert(dotted_label(title) == wanted);
}

// Fork: a chapter that cannot be read must not take the page numbers of the whole book away, the number keeps clear of
// the screen edge, and the bundled font becomes the default once without overriding a font chosen later.
static void page_number_test(const fs::path& root, const fs::path& fixtures, const fs::path& font) {
    fs::create_directories(root / "Books"); fs::create_directories(root / "Fonts");
    fs::copy_file(fixtures / "stream-unreadable-chapter.epub", root / "Books/a.epub");
    fs::copy_file(font, root / "Fonts/Other.ttf");
    write(root / "PicoPage/settings.toml",
          "schema_version = 1\n[system]\nlanguage = \"vi\"\nui_font = \"serif\"\nbundled_font_adopted = false\n[onboarding]\ndone = true\n"
          "[reader]\nfont = \"Fonts/Other.ttf\"\nfullscreen_reading = true\noriginal_epub = false\npage_number = true\n");
    const std::string book = "Books/a.epub";
    FileStore store(root.string());
    const auto number = [](const ReaderApp& app) {
        int top = 1216, bottom = 0;
        for (int y = 1174; y < 1216; ++y)
            for (int x = 150; x < 534; ++x)
                if (app.canvas().pixel(x, y) < 15) { top = std::min(top, y); bottom = std::max(bottom, y); }
        return std::make_pair(top, bottom);
    };
    {
        ReaderApp app(root.string(), "page-number", true, true); Driver d{app};
        assert(app.initialize()); d.present();
        assert(store.load_settings().settings.font == "Fonts/VollkornBook-Regular.ttf");
        opened(app, book); d.present(); d.complete_content();
        unsigned numbered = 0;
        for (int i = 0; i < 6 && app.view() == View::Reading; ++i) {
            const auto [top, bottom] = number(app);
            if (bottom) { assert(top >= 1174 && bottom <= 1200); ++numbered; }
            d.key(Input::K3); if (app.pending_frame()) d.present();
            d.complete_content();
        }
        assert(numbered >= 4);
    }
    auto snapshot = store.settings_snapshot();
    auto values = snapshot.config.settings;
    values.font = "Fonts/Other.ttf";
    std::string detail;
    assert(store.apply_settings(snapshot, values, false, detail) == StoreStatus::Ok);
    ReaderApp app(root.string(), "page-number", true, true); Driver d{app};
    assert(app.initialize()); d.present();
    assert(store.load_settings().settings.font == "Fonts/Other.ttf");
}

// Fork: every control of the paged typography sheet, tapped the way a reader taps it, with other books in the library.
// Preset and title-font ids once overlapped the library entry range, so a tap opened another book.
static void typography_sheet_controls_test(const fs::path& root, const fs::path& fixtures, const fs::path& font, bool async) {
    fs::create_directories(root / "Books"); fs::create_directories(root / "Fonts");
    for (const auto* name : {"a", "b", "c", "d", "e", "f"})
        fs::copy_file(fixtures / "valid.epub", root / "Books" / (std::string(name) + ".epub"));
    fs::copy_file(font, root / "Fonts/LXGWWenKai-Regular.ttf");
    for (const auto* name : {"0.ttf", "1.ttf", "2.ttf", "3.ttf"})
        fs::create_hard_link(root / "Fonts/LXGWWenKai-Regular.ttf", root / "Fonts" / name);
    write(root / "PicoPage/settings.toml",
          "schema_version = 1\n[system]\nlanguage = \"vi\"\nui_font = \"serif\"\n[onboarding]\ndone = true\n[library]\nflat = true\n"
          "[reader]\nfullscreen_reading=false\noriginal_epub=false\n");
    const std::string book = "Books/e.epub";
    FileStore store(root.string());
    ReaderApp app(root.string(), "typography-sheet", true, async); Driver d{app};
    assert(app.initialize()); d.present();
    opened(app, book); d.present(); d.complete_content();
    const auto saved = app.saved_record();
    const auto open_sheet = [&] {
        d.tap(342, 500); d.present(); assert(app.view() == View::Tools);
        d.tap(85, 1150); d.present(); d.complete_content();
        assert(app.view() == View::Typography);
    };
    const auto same_book = [&] {
        assert(store.load_settings(book).settings.original_epub == false);
        for (const auto* other : {"a", "b", "c", "d", "f"})
            assert(!fs::exists(root / "Books" / (std::string(other) + ".epub.picopage")));
    };
    const auto settle = [&] { if (app.pending_frame()) d.present(); d.complete_content(); };
    constexpr int preset_y = 675, title_font_y = 755, book_opening_y = 675, body_font_y = 835, next_page_x = 550, pager_y = 1088, apply_x = 540, apply_y = 1160;
    struct Preset { int x, size; double line, gap; int margin; };
    for (const auto& preset : {Preset{140, 23, 1.45, .2, 12}, Preset{342, 25, 1.6, .4, 18}, Preset{560, 28, 1.65, .6, 28}}) {
        open_sheet();
        d.tap(preset.x, preset_y); settle();
        assert(app.view() == View::Typography);
        d.tap(apply_x, apply_y); settle();
        assert(app.view() == View::Reading && app.saved_record()->anchor == saved->anchor);
        const auto now = store.load_settings(book).settings;
        assert(now.font_size_px == preset.size && now.margin_x_px == preset.margin);
        assert(std::abs(now.line_height - preset.line) < .001 && std::abs(now.paragraph_gap_lines - preset.gap) < .001);
        same_book();
    }
    // A tap on the page above a sheet closes it, drops what was not applied and does not turn the page.
    const auto before = store.load_settings(book).settings;
    const auto closed = [&] {
        d.tap(342, 200); settle();
        const auto now = store.load_settings(book).settings;
        assert(app.view() == View::Reading && app.saved_record()->anchor == saved->anchor);
        assert(now.font_size_px == before.font_size_px && now.margin_x_px == before.margin_x_px);
    };
    open_sheet(); closed();
    open_sheet(); d.tap(140, preset_y); settle(); assert(app.view() == View::Typography); closed();
    for (const int x : {256, 427, 598}) {
        d.tap(342, 500); d.present();
        // The dot screen of the bar starts below its edge line and reaches the letters without a blank box.
        for (int y = 1080; y < 1088; ++y) for (int px = 0; px < 684; ++px) assert(app.canvas().pixel(px, y) == 15);
        d.tap(x, 1150); settle();
        assert(app.view() == View::Contents || app.view() == View::Refresh);
        closed();
    }
    open_sheet();
    for (const auto& [from, to] : {std::pair{28, 34}, std::pair{300, 520}, std::pair{654, 680}}) {
        int dots = 0;
        for (int y = 468; y < 516; ++y) for (int px = from; px < to; ++px) dots += app.canvas().pixel(px, y) == 8;
        assert(dots >= (to - from) * 48 / 40);
    }
    closed();
    // Title font: cancel keeps it, accept and apply store it, and the picker pages past the first four entries.
    open_sheet();
    d.tap(next_page_x, pager_y); settle();
    d.tap(300, title_font_y); settle();
    d.tap(300, 760); settle();
    d.tap(150, 1150); settle();
    assert(app.view() == View::Typography && store.load_settings(book).settings.heading_font.empty());
    d.tap(300, title_font_y); settle();
    d.tap(300, 760); settle();
    d.tap(500, 1150); settle();
    d.tap(apply_x, apply_y); settle();
    assert(app.view() == View::Reading && store.load_settings(book).settings.heading_font == "builtin");
    open_sheet();
    d.tap(300, title_font_y); settle();
    d.tap(540, 1040); settle();
    d.tap(300, 660); settle();
    d.tap(500, 1150); settle();
    d.tap(apply_x, apply_y); settle();
    assert(store.load_settings(book).settings.heading_font == "Fonts/2.ttf");
    assert(store.load_settings(book).settings.font == "Fonts/LXGWWenKai-Regular.ttf");
    same_book();
    // The sheet reopens on the page it was left on.
    const auto first_page = [&] { for (int i = 0; i < 3; ++i) { d.tap(100, pager_y); settle(); } };
    // Book-style openings and the page number are plain switches, stored for this book only.
    open_sheet(); first_page();
    d.tap(next_page_x, pager_y); settle();
    d.tap(620, book_opening_y); settle();
    d.tap(apply_x, apply_y); settle();
    assert(app.view() == View::Reading && store.load_settings(book).settings.book_opening);
    open_sheet(); first_page();
    for (int i = 0; i < 2; ++i) { d.tap(next_page_x, pager_y); settle(); }
    d.tap(620, 995); settle();   // full screen on: the page number row appears on the last page
    d.tap(next_page_x, pager_y); settle();
    d.tap(620, 675); settle();
    d.tap(apply_x, apply_y); settle();
    assert(app.view() == View::Reading && store.load_settings(book).settings.fullscreen_reading &&
           store.load_settings(book).settings.page_number);
    // The top and bottom margins move the text; the page number stays at the edge.
    const auto ink = [&] { return page_ink(app); };
    const auto even = ink();
    open_sheet(); first_page();
    d.tap(next_page_x, pager_y); settle();
    for (int i = 0; i < 5; ++i) { d.tap(620, 915); settle(); }
    for (int i = 0; i < 8; ++i) { d.tap(620, 995); settle(); }
    d.tap(456, 995); settle();
    d.tap(apply_x, apply_y); settle();
    const auto wide = ink();
    const auto margins = store.load_settings(book).settings;
    assert(app.view() == View::Reading && margins.margin_top_px == 48 && margins.margin_bottom_px == 64);
    // A chapter opening also starts a fifth of the text height down, and that height is 64 px less.
    assert(wide.top == even.top + 24 - (1148 / 5 - 1084 / 5) && wide.number == even.number);
    open_sheet(); first_page();
    d.tap(next_page_x, pager_y); settle();
    for (int i = 0; i < 12; ++i) { d.tap(456, 915); settle(); d.tap(456, 995); settle(); }
    d.tap(620, 915); settle(); d.tap(620, 915); settle();
    d.tap(apply_x, apply_y); settle();
    assert(store.load_settings(book).settings.margin_top_px == 24 && store.load_settings(book).settings.margin_bottom_px == 24);
    assert(ink().top == even.top && ink().bottom == even.bottom);
    // The bundled reading font never touches the card, and a damaged copy left there by 0.18.0 is ignored.
    const auto bundled = root / "Fonts/VollkornBook-Regular.ttf";
    assert(!fs::exists(bundled));
    { std::ofstream damaged(bundled); damaged << "damaged"; }
    open_sheet(); first_page();
    d.tap(300, body_font_y); settle();
    d.tap(540, 1040); settle();
    d.tap(300, 760); settle();
    assert(fs::file_size(bundled) == 7 && !fs::exists(bundled.string() + ".part"));
    d.tap(500, 1150); settle();
    d.tap(apply_x, apply_y); settle();
    assert(app.view() == View::Reading && store.load_settings(book).settings.font == "Fonts/VollkornBook-Regular.ttf");
    same_book();
    // Sweep: no point on any page of the sheet may leave the typography view or touch another book.
    for (int page = 0; page < 3; ++page)
        for (int y = 640; y < 1056; y += 40)
            for (const int x : {60, 200, 342, 480, 620}) {
                open_sheet();
                for (int i = 0; i < 3; ++i) { d.tap(100, pager_y); settle(); }
                for (int i = 0; i < page; ++i) { d.tap(next_page_x, pager_y); settle(); }
                d.tap(x, y); settle();
                assert(app.view() == View::Typography);
                for (int i = 0; i < 6 && app.view() != View::Reading; ++i) {
                    d.close(); settle();
                    if (app.view() == View::Typography) { d.tap(150, 1150); settle(); }  // an open font picker: cancel it
                }
                if (app.view() != View::Reading) std::cerr << "Sheet did not close after page=" << page << " x=" << x << " y=" << y << " view=" << static_cast<int>(app.view()) << "\n";
                assert(app.view() == View::Reading);
            }
    same_book();
}

}

void run_app_typography_suite(const Context& ctx) {
    const fs::path& card = ctx.card;
    const fs::path& fixtures = ctx.fixtures;
    layout_review_test(card / "LayoutSync", fixtures, ctx.font, false);
    layout_review_test(card / "LayoutAsync", fixtures, ctx.font, true);
    content_font_test(card / "ContentFontSync", fixtures, ctx.font, false);
    content_font_test(card / "ContentFontAsync", fixtures, ctx.font, true);
    original_layout_test(fixtures, ctx.font);
    original_epub_test(card / "OriginalEpub", fixtures, ctx.font);
    typography_overrides_test(card / "TypographyOverrides", fixtures, ctx.font);
    fullscreen_reading_test(card / "FullscreenReading", ctx.font);
    reading_defaults_test(card / "ReadingDefaults", fixtures, ctx.font);
    font_picker_test(card / "FontPickerSync", fixtures, ctx.font, false);
    font_picker_test(card / "FontPickerAsync", fixtures, ctx.font, true);
    font_picker_image_test(card / "FontPickerImage", fixtures, ctx.font);
    chapter_label_pages_test(ctx.font);
    book_opening_pages_test(ctx.font);
    title_forms_test(ctx.font);
    endnotes_test(card / "Endnotes", fixtures, ctx.font);
    numbered_notes_test(card / "NumberedNotes", fixtures, ctx.font);
    sign_notes_test(card / "SignNotes", fixtures, ctx.font);
    verse_test(card / "Verses", fixtures, ctx.font);
    note_term_test();
    long_notes_test(card / "LongNotes", fixtures, ctx.font);
    book_titles_test(card / "BookTitles", fixtures, ctx.font);
    battery_fill_test(card / "BatteryFill", fixtures, ctx.font);
    dotted_label_test();
    page_number_test(card / "PageNumber", fixtures, ctx.font);
    typography_sheet_controls_test(card / "TypographySheetSync", fixtures, ctx.font, false);
    typography_sheet_controls_test(card / "TypographySheetAsync", fixtures, ctx.font, true);
}

}
