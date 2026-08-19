#include <Arduino.h>
#include <M5Unified.h>
#include <WiFi.h>
#include <esp_sleep.h>
#include <esp_sntp.h>
#include <sys/time.h>
#include <time.h>

#include "secrets.h"

namespace {

constexpr char TIMEZONE[] = "KST-9";
constexpr char NTP_SERVER_1[] = "kr.pool.ntp.org";
constexpr char NTP_SERVER_2[] = "time.google.com";
constexpr char NTP_SERVER_3[] = "pool.ntp.org";
constexpr unsigned long WIFI_TIMEOUT_MS = 15000;
constexpr unsigned long NTP_TIMEOUT_MS = 30000;
constexpr uint64_t ONE_MINUTE_US = 60ULL * 1000ULL * 1000ULL;
constexpr uint64_t WAKEUP_MARGIN_US = 50ULL * 1000ULL;
constexpr gpio_num_t WHEEL_DOWN_PIN = GPIO_NUM_39;

constexpr int TIME_REGION_X = 190;
constexpr int TIME_REGION_Y = 150;
constexpr int TIME_REGION_WIDTH = 580;
constexpr int TIME_REGION_HEIGHT = 240;
constexpr int DATE_REGION_X = 160;
constexpr int DATE_REGION_Y = 400;
constexpr int DATE_REGION_WIDTH = 640;
constexpr int DATE_REGION_HEIGHT = 110;
constexpr int BATTERY_REGION_X = 630;
constexpr int BATTERY_REGION_Y = 40;
constexpr int BATTERY_REGION_WIDTH = 310;
constexpr int BATTERY_REGION_HEIGHT = 70;

const char *const WEEKDAYS[] = {
    "Sunday",   "Monday", "Tuesday", "Wednesday",
    "Thursday", "Friday", "Saturday",
};

bool clockReady = false;
int lastDisplayedMinute = -1;
int lastDisplayedDay = -1;
char lastBatteryText[24] = "";

void prepareDisplay() {
  auto config = M5.config();
  config.output_power = false;
  config.internal_imu = false;
  config.internal_mic = false;
  config.internal_spk = false;
  config.clear_display = false;
  M5.begin(config);

  M5.Display.setRotation(1);
  M5.Display.setEpdMode(m5gfx::epd_quality);
  M5.Display.setTextColor(TFT_BLACK, TFT_WHITE);
  M5.Display.setTextDatum(textdatum_t::middle_center);
}

void showStatus(const char *title, const char *message) {
  const int centerX = M5.Display.width() / 2;
  const int centerY = M5.Display.height() / 2;

  M5.Display.setEpdMode(m5gfx::epd_text);
  M5.Display.setTextDatum(textdatum_t::middle_center);
  M5.Display.fillScreen(TFT_WHITE);
  M5.Display.setTextSize(5);
  M5.Display.drawString(title, centerX, centerY - 45);
  M5.Display.setTextSize(3);
  M5.Display.drawString(message, centerX, centerY + 35);
  M5.Display.display();
}

bool connectToWifi() {
  showStatus("WiFi", "Connecting...");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  const unsigned long startedAt = millis();
  while (WiFi.status() != WL_CONNECTED &&
         millis() - startedAt < WIFI_TIMEOUT_MS) {
    delay(250);
  }

  return WiFi.status() == WL_CONNECTED;
}

bool synchronizeClock() {
  showStatus("NTP", "Synchronizing...");
  sntp_set_sync_status(SNTP_SYNC_STATUS_RESET);
  configTzTime(TIMEZONE, NTP_SERVER_1, NTP_SERVER_2, NTP_SERVER_3);

  const unsigned long startedAt = millis();
  while (millis() - startedAt < NTP_TIMEOUT_MS) {
    if (sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {
      return true;
    }
    delay(100);
  }

  return false;
}

void updateHardwareRtc() {
  if (!M5.Rtc.isEnabled()) {
    return;
  }

  const time_t now = time(nullptr);
  struct tm utcTime;
  gmtime_r(&now, &utcTime);
  M5.Rtc.setDateTime(&utcTime);
}

void turnOffWifi() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
}

void formatBatteryText(char *buffer, size_t bufferSize) {
  const int batteryLevel = M5.Power.getBatteryLevel();
  const int batteryVoltage = M5.Power.getBatteryVoltage();
  if (batteryLevel >= 0 && batteryVoltage > 0) {
    snprintf(buffer, bufferSize, "BATTERY %d%%  %dmV",
             batteryLevel, batteryVoltage);
  } else if (batteryLevel >= 0) {
    snprintf(buffer, bufferSize, "BATTERY %d%%  ----mV", batteryLevel);
  } else {
    snprintf(buffer, bufferSize, "BATTERY --  ----mV");
  }
}

void drawTime(const struct tm &localTime) {
  char timeText[6];
  strftime(timeText, sizeof(timeText), "%H:%M", &localTime);

  M5.Display.setTextDatum(textdatum_t::middle_center);
  M5.Display.setTextSize(14);
  M5.Display.drawString(timeText, M5.Display.width() / 2,
                        M5.Display.height() / 2);
}

void drawDate(const struct tm &localTime) {
  char dateText[32];
  snprintf(dateText, sizeof(dateText), "%04d-%02d-%02d  %s",
           localTime.tm_year + 1900, localTime.tm_mon + 1,
           localTime.tm_mday, WEEKDAYS[localTime.tm_wday]);

  M5.Display.setTextDatum(textdatum_t::middle_center);
  M5.Display.setTextSize(4);
  M5.Display.drawString(dateText, M5.Display.width() / 2,
                        M5.Display.height() - 85);
}

void drawBattery(const char *batteryText) {
  M5.Display.setTextSize(2);
  M5.Display.setTextDatum(textdatum_t::middle_right);
  M5.Display.drawString(batteryText, M5.Display.width() - 30, 75);
  M5.Display.setTextDatum(textdatum_t::middle_center);
}

void drawFullClock(const struct tm &localTime) {
  char batteryText[sizeof(lastBatteryText)];
  formatBatteryText(batteryText, sizeof(batteryText));

  M5.Display.setEpdMode(m5gfx::epd_quality);
  M5.Display.fillScreen(TFT_WHITE);

  M5.Display.setTextSize(3);
  M5.Display.setTextDatum(textdatum_t::middle_left);
  M5.Display.drawString("KOREA STANDARD TIME", 30, 75);
  drawBattery(batteryText);
  drawTime(localTime);
  drawDate(localTime);
  M5.Display.display();
  M5.Display.waitDisplay();

  snprintf(lastBatteryText, sizeof(lastBatteryText), "%s", batteryText);
  lastDisplayedMinute = localTime.tm_min;
  lastDisplayedDay = localTime.tm_yday;
}

void updateTime(const struct tm &localTime) {
  M5.Display.setEpdMode(m5gfx::epd_fast);
  M5.Display.fillRect(TIME_REGION_X, TIME_REGION_Y, TIME_REGION_WIDTH,
                      TIME_REGION_HEIGHT, TFT_WHITE);
  drawTime(localTime);
  M5.Display.display();
  M5.Display.waitDisplay();
}

void updateDate(const struct tm &localTime) {
  M5.Display.setEpdMode(m5gfx::epd_fast);
  M5.Display.fillRect(DATE_REGION_X, DATE_REGION_Y, DATE_REGION_WIDTH,
                      DATE_REGION_HEIGHT, TFT_WHITE);
  drawDate(localTime);
  M5.Display.display();
  M5.Display.waitDisplay();
  lastDisplayedDay = localTime.tm_yday;
}

void updateBattery() {
  char batteryText[sizeof(lastBatteryText)];
  formatBatteryText(batteryText, sizeof(batteryText));
  if (strcmp(batteryText, lastBatteryText) == 0) {
    return;
  }

  M5.Display.setEpdMode(m5gfx::epd_fast);
  M5.Display.fillRect(BATTERY_REGION_X, BATTERY_REGION_Y,
                      BATTERY_REGION_WIDTH, BATTERY_REGION_HEIGHT, TFT_WHITE);
  drawBattery(batteryText);
  M5.Display.display();
  M5.Display.waitDisplay();
  snprintf(lastBatteryText, sizeof(lastBatteryText), "%s", batteryText);
}

void refreshClock(const struct tm &localTime) {
  if (localTime.tm_min == 0) {
    drawFullClock(localTime);
    return;
  }

  updateTime(localTime);
  if (localTime.tm_yday != lastDisplayedDay) {
    updateDate(localTime);
  }
  updateBattery();
  lastDisplayedMinute = localTime.tm_min;
}

bool sleepUntilNextMinute() {
  struct timeval now;
  gettimeofday(&now, nullptr);

  const uint64_t elapsedUs =
      (static_cast<uint64_t>(now.tv_sec) % 60ULL) * 1000000ULL + now.tv_usec;
  const uint64_t sleepUs = ONE_MINUTE_US - elapsedUs + WAKEUP_MARGIN_US;

  M5.Display.waitDisplay();
  M5.Display.powerSaveOn();
  esp_sleep_enable_ext0_wakeup(WHEEL_DOWN_PIN, 0);
  M5.Power.lightSleep(sleepUs, false);
  const bool wheelDownClicked =
      esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0;
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_EXT0);
  M5.Display.powerSaveOff();

  if (wheelDownClicked) {
    while (digitalRead(WHEEL_DOWN_PIN) == LOW) {
      delay(10);
    }
  }

  return wheelDownClicked;
}

}  // namespace

void setup() {
  prepareDisplay();

  if (strcmp(WIFI_SSID, "YOUR_WIFI_SSID") == 0) {
    showStatus("WiFi setup required", "Edit include/secrets.h");
    return;
  }

  if (!connectToWifi()) {
    turnOffWifi();
    showStatus("WiFi connection failed", "Check SSID and password");
    return;
  }

  if (!synchronizeClock()) {
    turnOffWifi();
    showStatus("NTP sync failed", "Check the internet connection");
    return;
  }

  updateHardwareRtc();
  turnOffWifi();
  clockReady = true;

  const time_t now = time(nullptr);
  struct tm localTime;
  localtime_r(&now, &localTime);
  drawFullClock(localTime);
}

void loop() {
  const bool forceFullRefresh = sleepUntilNextMinute();

  if (!clockReady) {
    return;
  }

  const time_t now = time(nullptr);
  struct tm localTime;
  localtime_r(&now, &localTime);

  if (forceFullRefresh) {
    drawFullClock(localTime);
    return;
  }

  if (localTime.tm_min == lastDisplayedMinute) {
    return;
  }

  refreshClock(localTime);
}
