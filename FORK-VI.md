# Pico Page bản tùy chỉnh (tiếng Việt) – 0.12.0

Mã nguồn: github.com/ocean1791/Pico-page, nhánh `feature/readpico-vi`.
File nạp lần đầu: `pico-page-0.12.0-read_pico-release-full.bin` (ghi từ địa chỉ `0x0`).

## Thay đổi so với Pico Page 0.11.0
1. Cỡ chữ đọc 15–56 px (dưới 28 px bước 1 px). Lề trang 10–52 px (dưới 24 px bước 2 px).
2. Căn đều: mọi dòng (trừ dòng cuối đoạn) chạm đúng hai lề.
3. EPUB 3: mở được sách có font nhúng bị che giấu (IDPF/Adobe) và trang SVG trong spine.
4. Giao diện kiểu Boox Pico: thanh giờ/pin, nút Home tròn, Cài đặt có icon, màn hình chính dạng bìa sách,
   menu đọc dạng thanh icon (tab đang chọn tô đen), nút −/+ tròn.
5. Cài đặt → Thư viện & phím:
   - Phím trái/giữa/phải: Trang trước → Trang sau → Làm mới → Về thư viện → Tắt.
   - Màn hình chính: Trang bìa / Thư viện.
   - Nút Home trên màn hình: Hiện / Ẩn (chỉ ẩn được khi đã có phím cứng là "Về thư viện").
   - Cỡ chữ hệ thống: Vừa / Bé (menu, thư viện; không đổi chữ trong sách).
6. Thư viện: nút kính lúp để tìm sách theo tên, gõ không dấu được ("dat rung" tìm ra "Đất rừng").
   Thư mục con trong Books hiện thành thẻ thư mục.
7. Cập nhật firmware qua Wi‑Fi từ repo này (nhánh `ota`). Cài đặt → Cập nhật firmware → Kiểm tra.

## Nạp lần đầu (một lần duy nhất, qua cáp)
Máy phải đang chạy bình thường, **không** ở chế độ Truyền tệp USB.
- Trình duyệt Chrome/Edge: https://espressif.github.io/esptool-js/ → Connect → Erase Flash → Program `0x0` với file full.
- Hoặc dòng lệnh:
```
python -m esptool --chip esp32s3 erase-flash
python -m esptool --chip esp32s3 -b 460800 write-flash 0x0 pico-page-0.12.0-read_pico-release-full.bin
```
Nạp xong nếu màn hình không đổi: giữ nút nguồn ~10 giây để tắt hẳn, rồi giữ >1 giây để bật.

## Calibre
Calibre → Preferences → Plugins → Load plugin from file → `PicoPageReadPico.zip` → khởi động lại Calibre.
Trên máy chọn Truyền tệp USB; Calibre hiện thiết bị "Read Pico", bấm Send to device để chép sách vào `Books/`.

## Phát hành bản mới (cho người bảo trì)
1. Tăng `firmware/version.txt`, commit, gắn tag `vX.Y.Z`, build release từ checkout sạch.
2. `tools/publish_fork_ota.sh build/firmware-release notes-vi.md notes-en.md` – đẩy manifest + .bin lên nhánh `ota`.
Máy tự thấy bản mới khi vào Cập nhật firmware.
