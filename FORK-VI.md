# Pico Page bản tùy chỉnh (tiếng Việt) – hướng dẫn nạp

Bản dựng: `0.11.0+g97404a3` (mã nguồn: github.com/ocean1791/pico-page, nhánh `feature/readpico-vi`).
File: `pico-page-vi-full.bin` (ảnh đầy đủ, ghi từ địa chỉ `0x0`). SHA-256 nằm trong file `.sha256`.

## Thay đổi so với Pico Page 0.11.0
1. Cỡ chữ: chỉnh được từ 15 px đến 56 px. Dưới 28 px, mỗi lần bấm tăng/giảm 1 px.
2. Phím cứng: Cài đặt → Thư viện & phím. Mỗi phím (trái, giữa, phải) chạm để đổi lần lượt:
   Trang trước → Trang sau → Làm mới → Về thư viện → Tắt.
   Mặc định giữ như bản gốc (giữa = Làm mới). Ở màn Thư viện, "Về thư viện" sẽ làm mới màn hình.
3. EPUB 3: mở được sách có font nhúng bị che giấu (IDPF/Adobe) và sách có trang bìa SVG trong spine.
   Sách có DRM thật vẫn bị từ chối.
4. Thư viện dạng lưới: dưới mỗi bìa có thanh tiến độ, tên sách, trạng thái.
5. Mục "Cập nhật firmware" không còn cài đè bản gốc qua Wi‑Fi.

## Nạp bằng trình duyệt (Chrome/Edge trên máy tính)
1. Sao lưu thẻ TF nếu cần (thẻ TF không bị xóa, chỉ bộ nhớ trong bị xóa).
2. Cắm Read Pico vào máy tính bằng cáp USB‑C có truyền dữ liệu.
3. Mở https://espressif.github.io/esptool-js/ → Baudrate 460800 → Connect → chọn cổng của máy (USB JTAG/serial).
4. Bấm **Erase Flash**, chờ xong.
5. Ở mục Program: Flash Address `0x0`, chọn file `pico-page-vi-full.bin` → **Program**.
6. Nạp xong, máy thường vẫn ở chế độ nạp: giữ nút nguồn khoảng 10 giây để tắt hẳn, thả ra, rồi giữ hơn 1 giây để bật.

## Nạp bằng esptool (dòng lệnh)
```
esptool --chip esp32s3 erase-flash
esptool --chip esp32s3 -b 460800 write-flash 0x0 pico-page-vi-full.bin
```

## Quay lại bản gốc
Vào https://picopage.wulu.zone/install/ và cài lại như lần đầu.

## Lưu ý
- Bản này đã build và chạy bộ test trên máy tính (59/59 đạt), **chưa thử trên máy thật**.
- Nếu một cuốn EPUB vẫn báo "Chưa hỗ trợ cấu trúc nội dung này", gửi file đó để tìm nguyên nhân cụ thể.
