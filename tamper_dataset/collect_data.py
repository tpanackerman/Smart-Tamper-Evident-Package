import argparse
import csv
import os
import time
import serial

def main():
    parser = argparse.ArgumentParser(description="Thu thập dữ liệu Smart Tamper từ BRD2608A")
    parser.add_argument("--port", default="/dev/ttyACM0", help="Cổng Serial (vd: /dev/ttyACM0)")
    parser.add_argument("--baud", type=int, default=115200, help="Baudrate")
    parser.add_argument("--label", required=True, choices=["Idle", "Transport", "Tamper_Open", "Tamper_Shock"])
    parser.add_argument("--duration", type=int, default=120, help="Thời gian thu (giây)")
    args = parser.parse_args()

    out_dir = os.path.join("data", args.label)
    os.makedirs(out_dir, exist_ok=True)
    filename = os.path.join(out_dir, f"{args.label}_{int(time.time())}.csv")

    print(f"[*] Chuẩn bị thu nhãn '{args.label}' trong {args.duration}s...")
    print("[*] Nhấn Enter để bắt đầu (có 3 giây chuẩn bị)...")
    input()
    for i in range(3, 0, -1):
        print(f"    Bắt đầu sau {i}...")
        time.sleep(1)

    ser = serial.Serial(args.port, args.baud, timeout=1)
    ser.reset_input_buffer()

    start_time = time.time()
    rows_saved = 0

    with open(filename, "w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(["timestamp_ms", "ax", "ay", "az", "gx", "gy", "gz", "lux", "hall_mT", "label"])

        while (time.time() - start_time) < args.duration:
            raw = ser.readline().decode("utf-8", errors="ignore").strip()
            parts = raw.split(",")
            if len(parts) == 9 and parts[0].isdigit():
                writer.writerow(parts + [args.label])
                rows_saved += 1
                if rows_saved % 100 == 0:
                    elapsed = int(time.time() - start_time)
                    print(f"    [{elapsed}s/{args.duration}s] Đã thu {rows_saved} mẫu | Lux={parts[7]} Hall={parts[8]}")

    ser.close()
    print(f"[+] Hoàn tất! Đã lưu {rows_saved} mẫu vào {filename}")

if __name__ == "__main__":
    main()
