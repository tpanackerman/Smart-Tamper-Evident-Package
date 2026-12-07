# Kế hoạch triển khai: Smart Tamper-Evident Package (Silicon Labs xG26)

## 1. Tổng quan dự án
* **Phần cứng:** Silicon Labs xG26 Dev Kit (`BRD2608A`), hộp bìa cứng nắp gập/đậy kín, 1 nam châm neodymium nhỏ, băng dính 2 mặt mỏng, cáp USB-C.
* **Cảm biến sử dụng:** IMU (`ICM-20689`), Cảm biến ánh sáng (`VEML6035`), Cảm biến Hall (`Si7210`), (tùy chọn) Cảm biến áp suất (`BMP384`).
* **Công nghệ cốt lõi:**
  * **TinyML trên MVP:** Mô hình 1D-CNN lượng tử hóa INT8 chạy trên bộ tăng tốc Matrix Vector Processor (MVP) để phân loại rung động.
  * **Hardware Security:** Secure Vault High (PSA Crypto API) tạo khóa ECDSA P-256 phần cứng, ký số và tạo chuỗi băm (Hash Chain) lưu vào NVM3.
* **Môi trường phát triển:** Simplicity Studio 5 (đã cài đặt), Simplicity SDK (SiSDK), Python 3 (thu thập dữ liệu, huấn luyện mô hình & xác thực log).

---

## 2. Lộ trình triển khai chi tiết

### Giai đoạn 1: Thiết lập SDK & Lắp đặt cơ khí (Ngày 1)
**Mục tiêu:** Nhận diện bo mạch trên Simplicity Studio, cài đủ bộ công cụ AI/ML và hoàn thiện phần vỏ hộp thử nghiệm.

1. **Cấu hình Simplicity Studio 5:**
   * Kết nối kit `BRD2608A` qua cổng USB-C, kiểm tra mục *Debug Adapters* xem đã nhận đúng bo mạch chưa.
   * Mở **Installation Manager** -> Cài đặt **Simplicity SDK** (bản mới nhất hỗ trợ xG26) kèm các extension:
     * **AI/ML Extension** (hỗ trợ TensorFlow Lite Micro & MVP).
     * **Bluetooth SDK** (nếu muốn xuất log không dây qua BLE, hoặc dùng VCOM UART để đơn giản hóa bước đầu).
   * Nạp thử một project mẫu (`Platform - Blink Bare-metal` hoặc `Platform - Empty C Project`) để xác nhận luồng build & flash hoạt động trơn tru.
2. **Lắp đặt bo mạch vào hộp bìa cứng:**
   * Dán cố định `BRD2608A` vào **mặt trong thành hộp, sát mép nắp** bằng băng dính 2 mặt mỏng (đảm bảo truyền rung động tốt và hướng cảm biến ánh sáng về phía khe nắp).
   * Dán nam châm nhỏ vào mặt trong của **nắp hộp** sao cho khi đóng kín, nam châm nằm đối diện cảm biến Hall `Si7210`.
   * Khoét một lỗ nhỏ vừa đủ ở cạnh hộp để luồn cáp USB-C ra ngoài phục vụ giai đoạn thu thập dữ liệu và debug.

* **Deliverable:** Kit chạy được chương trình mẫu; hộp thử nghiệm đã gắn chắc bo mạch và nam châm.

---

### Giai đoạn 2: Đọc cảm biến & Thu thập Dataset (Ngày 2 - 3)
**Mục tiêu:** Xây dựng firmware đọc đồng bộ các cảm biến và thu thập đủ dữ liệu rung động có gắn nhãn để huấn luyện TinyML.

1. **Tạo Firmware Data Logger (`tamper_data_logger`):**
   * Tạo project từ `Empty C Project` cho `BRD2608A`.
   * Mở file `.slcp` -> Tab **Software Components**, cài đặt các driver:
     * `IMU - Inertial Measurement Unit` (ICM-20689)
     * `Ambient Light and UV Sensor` (VEML6035)
     * `Hall Effect Sensor` (Si7210)
     * `IO Stream: USART` (vcom) & `IO Stream: Retarget STDIO` (để dùng `printf` xuất dữ liệu qua Serial).
     * `Sleeptimer` (tạo ngắt định kỳ 10ms tương ứng tần số lấy mẫu **100 Hz**).
   * Viết vòng lặp đọc 6 trục IMU (`ax, ay, az, gx, gy, gz`) ở 100 Hz, kèm giá trị `lux` và `hall_mT` (có thể đọc chậm hơn ở 5-10 Hz) và in ra Serial theo định dạng CSV:
     `timestamp_ms,ax,ay,az,gx,gy,gz,lux,hall`
2. **Xác định ngưỡng vật lý (Baseline):**
   * Đóng nắp hộp, ghi lại giá trị `lux` (thường $\approx 0$) và `hall_mT` khi có nam châm.
   * Hé nắp hộp khoảng 3-5 mm để xác định ngưỡng kích hoạt cho ánh sáng và Hall.
3. **Thu thập dữ liệu huấn luyện (Dataset):**
   * Viết script Python đọc cổng Serial (`/dev/ttyACM0`) và lưu thành các file CSV riêng biệt theo từng nhãn.
   * Thu thập tối thiểu **2 - 3 phút dữ liệu cho mỗi lớp** (tổng cộng ~10-12 phút dữ liệu sạch):
     * `0_idle`: Đặt hộp yên trên bàn.
     * `1_transport`: Cầm hộp đi bộ, đặt xuống/nhấc lên, lắc nhẹ giả lập xe chạy.
     * `2_tamper_open`: Rạch băng dính, bóc băng dính, cạy nắp hộp (lặp lại nhiều lần với lực khác nhau).
     * `3_tamper_shock` *(tùy chọn)*: Làm rơi nhẹ, gõ mạnh vào vỏ hộp.

* **Deliverable:** Bộ dataset dạng CSV sạch, đã phân loại rõ 3-4 lớp và bộ thông số ngưỡng cho Light/Hall.

---

### Giai đoạn 3: Huấn luyện TinyML & Triển khai lên MVP (Ngày 4 - 5)
**Mục tiêu:** Huấn luyện mô hình 1D-CNN nhẹ, lượng tử hóa INT8 và chạy suy luận thực tế trên bộ tăng tốc phần cứng MVP của xG26.

1. **Tiền xử lý & Huấn luyện (Python / TensorFlow):**
   * Chia dữ liệu IMU 6 trục theo cửa sổ trượt (Sliding Window): kích thước **150 mẫu (1.5 giây)**, bước trượt (stride) 50 mẫu.
   * Chuẩn hóa dữ liệu (lưu lại `mean` và `std` hoặc `scale` để nhúng vào firmware C).
   * Xây dựng mô hình **1D-CNN** gọn nhẹ (2-3 lớp `Conv1D` + `MaxPool1D` + `GlobalAveragePooling1D` + `Dense`), đảm bảo kích thước Flash < 50 KB và RAM < 30 KB.
   * Huấn luyện và đánh giá bằng **Confusion Matrix** (đảm bảo tỷ lệ báo động giả giữa `transport` và `tamper_open` ở mức thấp nhất).
2. **Lượng tử hóa & Chuyển đổi:**
   * Chuyển đổi mô hình sang định dạng `.tflite` với **Full Integer Quantization (INT8)** (dùng tập representative dataset từ dữ liệu train).
   * Dùng công cụ `xxd -i model.tflite > model_data.h` để chuyển thành mảng byte C.
3. **Tích hợp vào Simplicity Studio (MVP Acceleration):**
   * Trong file `.slcp`, cài đặt component **TensorFlow Lite Micro** và bật **MVP (Matrix Vector Processor) Accelerated Kernels**.
   * Nạp `model_data.h` vào project, cấp phát `tensor_arena`, chạy suy luận (inference) trên buffer 150 mẫu IMU và đo thời gian suy luận thực tế (thường chỉ mất vài ms trên MVP).

* **Deliverable:** Firmware chạy suy luận real-time trên kit, in ra nhãn dự đoán và độ tin cậy (`confidence %`) qua Serial.

---

### Giai đoạn 4: Hợp nhất cảm biến (Sensor Fusion) & Tối ưu năng lượng (Ngày 6)
**Mục tiêu:** Kết hợp kết quả TinyML với cảm biến Light/Hall để loại bỏ báo động giả và đưa hệ thống vào trạng thái tiết kiệm pin.

1. **Xây dựng máy trạng thái (State Machine):**
   * `STATE_SLEEP`: Hệ thống ngủ ở chế độ **EM2** (tắt CPU, giữ cảm biến ở chế độ ngắt đánh thức - Wake-on-Motion từ IMU hoặc ngắt từ Hall).
   * `STATE_MONITOR`: Khi có rung động hoặc thay đổi từ trường, đánh thức CPU, thu thập cửa sổ 1.5s dữ liệu IMU và chạy suy luận TinyML.
   * `STATE_EVALUATE (Sensor Fusion)`:
     * **Confirmed Tamper (Mức cao):** `ML == Tamper_Open` ($\ge 75\%$) **VÀ** (`Light > ngưỡng` HOẶC `Hall mất từ trường`).
     * **Suspicious (Mức nghi ngờ):** `ML == Tamper_Open` trong bóng tối, HOẶC `Hall` tăng vọt bất thường (dấu hiệu dùng nam châm ngoài để giả mạo).
     * **Normal:** `ML == Idle` hoặc `Transport` và Light/Hall bình thường -> quay lại `STATE_SLEEP`.
2. **Kiểm thử thực tế:** Thử mang hộp đi lại, lắc nhẹ (xác nhận không báo động), sau đó thử rạch băng dính và mở nắp (xác nhận bắt đúng sự kiện).

* **Deliverable:** Hệ thống phát hiện xâm nhập đa tầng hoạt động ổn định, không báo nhầm khi di chuyển bình thường.

---

### Giai đoạn 5: Bảo mật phần cứng với Secure Vault High & NVM3 (Ngày 7 - 8)
**Mục tiêu:** Đảm bảo mọi bằng chứng xâm nhập đều được ký số bằng phần cứng và không thể bị xóa/sửa đổi (Tamper-Evident Logging).

1. **Cấu hình PSA Crypto & NVM3:**
   * Trong `.slcp`, thêm các component: `PSA Crypto`, `ECDSA`, `SHA-256`, `Secure Key Storage`, và `NVM3 Default Instance`.
2. **Quản lý khóa phần cứng (Secure Vault High):**
   * Trong lần khởi động đầu tiên (Provisioning), gọi API `psa_generate_key()` để tạo cặp khóa **ECDSA P-256** lưu trực tiếp trong Secure Vault (đặt thuộc tính khóa không thể xuất ra ngoài - non-exportable).
   * Xuất **Public Key** ra Serial/BLE để bên nhận hàng lưu lại làm khóa xác thực.
3. **Cài đặt Hash Chain & Ký số Log:**
   * Định nghĩa struct `tamper_event_t` chứa: `event_id`, `timestamp`, `event_type`, `ml_confidence`, `light_lux`, `hall_mT`, và `prev_hash[32]`.
   * Khi có sự kiện xâm nhập:
     1. Tính `SHA-256` của bản ghi trước đó đưa vào `prev_hash` (bản ghi đầu tiên dùng giá trị khởi tạo `0x00`).
     2. Dùng `psa_sign_message()` ký lên toàn bộ struct `tamper_event_t` bằng Private Key trong Secure Vault.
     3. Lưu cả `tamper_event_t` và chữ ký `signature[64]` vào bộ nhớ flash **NVM3** để không bị mất kể cả khi kẻ gian tháo pin.

* **Deliverable:** Log xâm nhập được lưu bền vững trong NVM3, có chữ ký số phần cứng và liên kết Hash Chain.

---

### Giai đoạn 6: Công cụ xác thực & Hoàn thiện Demo (Ngày 9 - 10)
**Mục tiêu:** Tạo công cụ phía máy tính (Host) để đọc log từ hộp hàng, kiểm tra tính toàn vẹn và chuẩn bị kịch bản trình diễn.

1. **Viết lệnh trích xuất Log trên Firmware:**
   * Thêm lệnh đơn giản qua UART (ví dụ gõ `DUMP_LOG` hoặc `GET_PUBKEY`) hoặc một GATT Characteristic trên BLE để xuất toàn bộ chuỗi log và chữ ký ra ngoài.
2. **Viết Script xác thực trên máy tính (Python Auditor):**
   * Dùng thư viện `cryptography` trong Python để đọc log từ kit, thực hiện 2 bước kiểm tra:
     1. **Verify Signature:** Dùng Public Key kiểm tra chữ ký ECDSA của từng bản ghi (chứng minh log do chính kit `BRD2608A` tạo ra, không bị làm giả).
     2. **Verify Hash Chain:** Tính lại SHA-256 liên tiếp từ bản ghi 1 đến bản ghi $N$ (chứng minh không có bản ghi nào bị xóa hoặc chỉnh sửa ở giữa).
   * Hiển thị báo cáo trạng thái kiện hàng trực quan trên terminal: `[SAFE - KHÔNG BỊ XÂM NHẬP]` hoặc `[COMPROMISED - PHÁT HIỆN XÂM NHẬP LÚC ...]`.
3. **Chạy thử kịch bản Demo hoàn chỉnh:**
   * Đóng hộp -> Cầm di chuyển (chứng minh không báo động giả) -> Rạch băng dính mở nắp -> Tháo nguồn/gắn lại nguồn -> Kết nối máy tính chạy Script Auditor -> Chứng minh log vẫn còn nguyên và chữ ký hợp lệ.

* **Deliverable:** Bản demo hoàn chỉnh từ phần cứng, AI biên (Edge AI) đến bảo mật phần cứng và phần mềm kiểm toán.