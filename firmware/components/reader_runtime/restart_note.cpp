#include "restart_note.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#include "esp_timer.h"
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <sys/stat.h>

namespace pico_page::runtime {
namespace {
struct LastInput {
    std::uint32_t magic;
    std::int32_t view, x, y;
    std::uint32_t uptime_s, free_internal, free_external, check;
};
constexpr std::uint32_t kMagic = 0x52504E31;
constexpr long kMaxNoteBytes = 8 * 1024;
RTC_NOINIT_ATTR LastInput last_input;
std::uint32_t checksum(const LastInput& value) {
    return value.magic ^ static_cast<std::uint32_t>(value.view) ^ (static_cast<std::uint32_t>(value.x) << 8) ^
           (static_cast<std::uint32_t>(value.y) << 16) ^ value.uptime_s ^ value.free_internal ^ (value.free_external << 1);
}
const char* sudden_reason() {
    switch (esp_reset_reason()) {
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT: return "interrupt-watchdog";
    case ESP_RST_TASK_WDT: return "task-watchdog";
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_BROWNOUT: return "brownout";
    default: return nullptr;
    }
}
}

void remember_input(int view, int x, int y) {
    last_input = {kMagic, view, x, y, static_cast<std::uint32_t>(esp_timer_get_time() / 1'000'000),
                  static_cast<std::uint32_t>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
                  static_cast<std::uint32_t>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)), 0};
    last_input.check = checksum(last_input);
}

void record_sudden_restart(const std::string& card_root, const std::string& firmware) {
    const char* reason = sudden_reason();
    const auto input = last_input;
    last_input.magic = 0;
    if (!reason) return;
    const auto path = card_root + "/PicoPage/restarts.txt";
    struct stat info{};
    const bool full = stat(path.c_str(), &info) == 0 && info.st_size > kMaxNoteBytes;
    FILE* file = std::fopen(path.c_str(), full ? "w" : "a");
    if (!file) return;
    std::fprintf(file, "%lld %s %s", static_cast<long long>(std::time(nullptr)), firmware.c_str(), reason);
    if (input.magic == kMagic && input.check == checksum(input))
        std::fprintf(file, " screen=%ld x=%ld y=%ld uptime_s=%lu internal=%lu external=%lu", static_cast<long>(input.view),
                     static_cast<long>(input.x), static_cast<long>(input.y), static_cast<unsigned long>(input.uptime_s),
                     static_cast<unsigned long>(input.free_internal), static_cast<unsigned long>(input.free_external));
    std::fputc('\n', file);
    std::fclose(file);
}
}
