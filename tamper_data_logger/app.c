#include <stdio.h>
#include <stdbool.h>
#include "sl_sleeptimer.h"
#include "sl_i2cspm_instances.h"
#include "sl_imu.h"
#include "sl_veml6035.h"
#include "sl_si7210.h"

#define SAMPLE_PERIOD_MS  10  // 100 Hz

static sl_sleeptimer_timer_handle_t sample_timer;
static volatile bool sample_flag = false;
static uint32_t sample_count = 0;

static float last_lux = 0.0f;
static float last_hall_mT = 0.0f;

static void sample_timer_cb(sl_sleeptimer_timer_handle_t *handle, void *data)
{
  (void)handle;
  (void)data;
  sample_flag = true;
}

void app_init(void)
{
  // 1. Khởi tạo IMU ở tần số 100 Hz
  sl_imu_init();
  sl_imu_configure(100.0f);

  // 2. Khởi tạo trực tiếp VEML6035 (Ánh sáng) và Si7210 (Hall) qua I2C sensor
  sl_veml6035_init(sl_i2cspm_sensor, true);
  sl_si7210_init(sl_i2cspm_sensor);

  // 3. Khởi chạy timer định kỳ 10 ms
  sl_sleeptimer_start_periodic_timer_ms(&sample_timer,
                                        SAMPLE_PERIOD_MS,
                                        sample_timer_cb,
                                        NULL,
                                        0,
                                        0);

  printf("timestamp_ms,ax,ay,az,gx,gy,gz,lux,hall_mT\r\n");
}

void app_process_action(void)
{
  if (!sample_flag) {
    return;
  }
  sample_flag = false;

  int16_t acc[3] = {0};
  int16_t gyro[3] = {0};

  // Đọc IMU 6 trục ở 100 Hz
  sl_imu_update();
  sl_imu_get_acceleration(acc);
  sl_imu_get_gyro(gyro);

  // Đọc Light & Hall ở 10 Hz (mỗi 100 ms) để không nghẽn I2C
  if (sample_count % 10 == 0) {
    sl_veml6035_get_als_lux(sl_i2cspm_sensor, &last_lux);
    sl_si7210_measure(sl_i2cspm_sensor, 20000, &last_hall_mT); // Dải đo 20 mT
  }

  uint32_t ts_ms = sl_sleeptimer_tick_to_ms(sl_sleeptimer_get_tick_count());

  printf("%lu,%d,%d,%d,%d,%d,%d,%.1f,%.2f\r\n",
         (unsigned long)ts_ms,
         acc[0], acc[1], acc[2],
         gyro[0], gyro[1], gyro[2],
         last_lux,
         last_hall_mT);

  sample_count++;
}
