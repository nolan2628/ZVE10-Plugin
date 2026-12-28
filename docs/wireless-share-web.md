# Trang chia sẻ Wi-Fi (ZV-E10 Share) — bản tuỳ biến

*English summary at the end.*

Trang web mà máy ảnh phục vụ ở `http://<IP máy ảnh>:8080` đã được viết lại:

* **Đa ngôn ngữ thật sự** — trước đây trang này là một chuỗi C viết cứng bằng tiếng Trung nên
  mọi bản dựng (`vi`, `en`, `ja`, `th`, `id`, `tw`) đều hiện tiếng Trung
  ([issue #185](https://github.com/nolan2628/ZVE10-Plugin/issues/185)).
* **Lưu thẳng vào thư viện Ảnh** của điện thoại thay vì chỉ tải về thư mục Download / Files
  ([issue #179](https://github.com/nolan2628/ZVE10-Plugin/issues/179)).
* **Giao diện mới**: tối/sáng tự động, thanh lọc cuộn ngang gọn trên điện thoại, nhóm theo ngày
  có dính mép, 3 mức mật độ lưới, xem ảnh toàn màn hình vuốt qua lại, đánh dấu “đã lưu”,
  trình duyệt thẻ SD và trang cấu hình Wi-Fi/FTP gọn hơn.

---

## 1. Mã nguồn nằm ở đâu

| Tệp | Vai trò |
| :--- | :--- |
| `web/index.html` | Khung trang. Mọi chữ hiển thị đều qua `data-t` / `data-tp` / `data-tt`, không viết cứng. |
| `web/app.css` | Toàn bộ giao diện (biến CSS, chủ đề tối/sáng, safe-area cho iPhone). |
| `web/app.js` | Logic: i18n, thư viện ảnh, chọn nhiều, lưu vào Ảnh, thẻ SD, cấu hình. |
| `web/i18n/<lang>.json` | Từ điển cho `zh` `tw` `en` `vi` `ja` `th` `id`. `en.json` là bản gốc chuẩn. |
| `tools/gen_share_web.py` | Sinh ra `include/zvp_share_web.h` từ các tệp trên. |
| `include/zvp_share_web.h` | **Tệp sinh tự động — đừng sửa tay.** |

Sau khi sửa bất cứ thứ gì trong `web/`:

```bash
uv run python tools/gen_share_web.py          # sinh lại header
uv run python tools/gen_share_web.py --check  # CI: báo lỗi nếu header cũ
```

## 2. Ngôn ngữ được chọn thế nào

Header định nghĩa một macro từ điển cho mỗi ngôn ngữ; **chỉ những macro được tham chiếu mới
đi vào `.so`**, nên ngôn ngữ không dùng không tốn byte nào.

* Mặc định mỗi bản dựng mang theo **ngôn ngữ UI của firmware + tiếng Anh** để dự phòng.
* `-DZVP_SHARE_WEB_ALL_LANGS=ON` (tuỳ chọn CMake) nhúng cả 7 từ điển.

Thứ tự ưu tiên khi mở trang:

1. `?lang=vi` trên URL
2. ngôn ngữ đã chọn trước đó (lưu trong `localStorage`)
3. **ngôn ngữ của bản dựng firmware** (`ZVP_LANG_*`) — nên máy ảnh và trang web luôn khớp nhau
4. ngôn ngữ của trình duyệt
5. từ điển đầu tiên có sẵn

`<html lang>` cũng được đặt theo đúng ngôn ngữ đang hiển thị.

## 3. Lưu ảnh thẳng vào thư viện Ảnh

Nút **“Lưu vào Ảnh”** (trong thanh chọn ở dưới, và trong khung xem ảnh) chọn một trong ba
đường đi, tự động theo trình duyệt:

| Trình duyệt | Cách làm | Kết quả |
| :--- | :--- | :--- |
| Có Web Share API (`navigator.canShare({files})`) | Tải các tệp về bộ nhớ rồi đưa cả lô sang bảng chia sẻ hệ thống | iOS: “Save N Images” → vào thẳng app Ảnh. Một bước cho cả lô. |
| **iOS/iPadOS qua HTTP thường** | Mở trình trợ giúp toàn màn hình, từng ảnh một | Bạn **nhấn giữ ảnh → “Add to Photos”**, rồi bấm “Đã lưu → tiếp” |
| Android / máy tính | Tải tuần tự về thư mục Download | App thư viện ảnh tự nhận |

**Vì sao iOS cần thao tác tay?** Safari chỉ mở bảng chia sẻ cho trang chạy **HTTPS**, còn máy
ảnh chỉ phát **HTTP thường** trên Wi-Fi của nó. Không có cách nào vòng qua giới hạn này từ phía
trang web, nên bản này làm cho thao tác tay nhanh nhất có thể: ảnh gốc hiện toàn màn hình, một
nút để chuyển ảnh, và đếm tiến độ `3 / 12`.

Vài điểm nữa:

* Chỉ **JPG** mới vào được app Ảnh bằng cách nhấn giữ. ARW và MP4 sẽ được tải về (Files /
  Download) và trang sẽ nói rõ điều đó. Khi có bảng chia sẻ thì MP4 cũng vào được app Ảnh.
* Ảnh đã lưu được đánh dấu **ĐÃ LƯU** và nhớ trong `localStorage` của trình duyệt. Nút
  **“Chưa lưu”** lọc ra những ảnh còn lại — rất tiện khi lưu cả buổi chụp làm nhiều đợt.
  Xoá dấu này ở tab **Wi-Fi / FTP → Lưu vào thư viện Ảnh**.
* **Ảnh dùng khi lưu**: *Tệp gốc* (mặc định) hoặc *Bản xem trước* nếu Wi-Fi yếu.

## 4. Chạy thử trên máy tính (không cần máy ảnh)

```bash
# giao diện trong Chromium + máy ảnh giả lập (26 kiểm thử)
node --test tests/web/ui.test.mjs

# kiểm tra header sinh ra + đủ khoá dịch (chỉ cần trình biên dịch C)
uv run python tests/test_share_web_header.py

# ảnh chụp màn hình để xem nhanh
node tools/shot_share_web.mjs build-shots vi
```

Cả hai bộ trên cũng chạy trong `ctest` khi bật `-DZVP_BUILD_HOST_TESTS=ON`
(`zvp_share_web_header`, `zvp_share_web_ui`).

Trang được kiểm thử là **đúng trang mà firmware phục vụ**: `tests/web/dump_share_page.c` được
biên dịch cùng `include/zvp_share_web.h` với đúng cờ `-DZVP_LANG_*`, nên mọi lỗi của bộ sinh,
của macro i18n hay của phần escape chuỗi C đều làm test đỏ.

## 5. Ảnh hưởng tới kích thước

| | Bản gốc | Bản này |
| :--- | ---: | ---: |
| Trang phục vụ (`vi`) | 25,5 KB | 64,3 KB |
| `libzve10plugin.so` (FULL, `vi`) | 1 441 600 B | 1 486 656 B (**+44 KB, +3,1 %**) |

Trang chỉ nằm trong `.rodata` và được gửi một lần mỗi lần tải trang.

---

## English summary

The wireless-share page served at `http://<camera-ip>:8080` is now generated from readable
sources in `web/` instead of one hand-written Chinese C string.

* Every `-DZVP_LANG_*` build serves its own language, and `<html lang>` matches (issue #185).
  Each build embeds its UI language plus English; `-DZVP_SHARE_WEB_ALL_LANGS=ON` embeds all
  seven. Language order: `?lang=` → stored choice → firmware build language → browser → first.
* **Save to Photos** (issue #179): Web Share API when the browser offers it (one step for the
  whole selection), a full-screen long-press assistant on plain-HTTP iOS, plain downloads
  elsewhere. iOS gates the share sheet behind HTTPS and the camera only speaks HTTP, so the
  assistant makes the manual route as fast as it can be. Saved items are marked and can be
  filtered out, which makes a long import session easy to resume.
* Edit `web/*`, then run `uv run python tools/gen_share_web.py`; never edit
  `include/zvp_share_web.h` by hand. Tests: `node --test tests/web/ui.test.mjs` and
  `uv run python tests/test_share_web_header.py`, both wired into `ctest`.
