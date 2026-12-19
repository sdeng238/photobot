// Photobot - ESP32-CAM and MXW01 thermal printer

#include <Arduino.h>
#include "esp_camera.h"
#include "img_converters.h"
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>

#define PRINTER_NAME "MXW01"

constexpr int BUTTON_PIN = 13;
constexpr int LED_PIN = 14;
constexpr int PRINT_WIDTH = 384;
constexpr int PHOTO_HEIGHT = 288;
constexpr int BYTES_PER_ROW = PRINT_WIDTH / 8;
constexpr int PHOTO_BRIGHTNESS = 0;
constexpr bool ROTATE_180 = false;

uint8_t bitmap[BYTES_PER_ROW * PHOTO_HEIGHT];

BLEUUID serviceUUID((uint16_t)0xAE30);
BLEUUID commandUUID((uint16_t)0xAE01);
BLEUUID notifyUUID((uint16_t)0xAE02);
BLEUUID imageUUID((uint16_t)0xAE03);

BLEAdvertisedDevice* printer = nullptr;
BLEClient* client = nullptr;
BLERemoteCharacteristic* commandChar = nullptr;
BLERemoteCharacteristic* notifyChar = nullptr;
BLERemoteCharacteristic* imageChar = nullptr;
bool cameraReady = false;
bool bleReady = false;

volatile bool printAcknowledged = false;
volatile bool printAccepted = false;
volatile bool printComplete = false;

// Find the printer by its BLE name.
class ScanCallbacks : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice device) override {
    if (device.haveName() && device.getName() == PRINTER_NAME) {
      if (printer == nullptr) {
        Serial.println("MXW01 discovered!");
        printer = new BLEAdvertisedDevice(device);
      }
      BLEDevice::getScan()->stop();
    }
  }
};

ScanCallbacks scanCallbacks;

void notificationCallback(
    BLERemoteCharacteristic* characteristic,
    uint8_t* data, size_t length, bool isNotify) {
  if (length < 3 || data[0] != 0x22 || data[1] != 0x21) {
    return;
  }
  if (data[2] == 0xA9 && length >= 8) {
    printAccepted = (data[6] == 0x00);
    printAcknowledged = true;
  }
  if (data[2] == 0xAA) {
    printComplete = true;
  }
}

uint8_t crc8(const uint8_t* data, size_t length) {
  uint8_t crc = 0;
  for (size_t i = 0; i < length; ++i) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; ++bit) {
      crc = (crc & 0x80) ? (crc << 1) ^ 0x07 : crc << 1;
    }
  }
  return crc;
}

bool printerConnected() {
  return client && client->isConnected();
}

bool sendCommand(uint8_t command, const uint8_t* payload,
                 uint16_t length) {
  uint8_t packet[32];
  if (!printerConnected() || !commandChar ||
      length > sizeof(packet) - 8) {
    return false;
  }

  packet[0] = 0x22;
  packet[1] = 0x21;
  packet[2] = command;
  packet[3] = 0x00;
  packet[4] = length & 0xFF;
  packet[5] = length >> 8;
  memcpy(packet + 6, payload, length);
  packet[6 + length] = crc8(payload, length);
  packet[7 + length] = 0xFF;
  commandChar->writeValue(packet, length + 8, false);
  delay(100);
  return printerConnected();
}

bool ensurePrinter() {
  if (printerConnected() && commandChar && notifyChar && imageChar) {
    return true;
  }

  if (!bleReady) {
    BLEDevice::init("Photobot");
    bleReady = true;
  }

  commandChar = nullptr;
  notifyChar = nullptr;
  imageChar = nullptr;

  if (printer == nullptr) {
    Serial.println("Scanning for MXW01...");
    BLEScan* scan = BLEDevice::getScan();
    scan->setAdvertisedDeviceCallbacks(&scanCallbacks);
    scan->setActiveScan(true);
    scan->start(10, false);
    if (printer == nullptr) {
      Serial.println("Printer not found!");
      return false;
    }
  }

  if (!client) {
    client = BLEDevice::createClient();
  }

  if (!printerConnected() && !client->connect(printer)) {
    Serial.println("BLE connection failed!");
    delete printer;
    printer = nullptr;
    return false;
  }

  BLERemoteService* service = client->getService(serviceUUID);
  if (!service) {
    Serial.println("AE30 service not found!");
    client->disconnect();
    return false;
  }

  commandChar = service->getCharacteristic(commandUUID);
  notifyChar = service->getCharacteristic(notifyUUID);
  imageChar = service->getCharacteristic(imageUUID);

  if (!commandChar || !notifyChar || !imageChar ||
      !notifyChar->canNotify()) {
    Serial.println("Missing printer characteristics or notifications!");
    client->disconnect();
    return false;
  }

  notifyChar->registerForNotify(notificationCallback);
  delay(1000);

  // Query printer status.
  uint8_t status[] = {
    0x22, 0x21, 0xA1, 0x00, 0x01, 0x00, 0x00, 0x00, 0xFF
  };
  commandChar->writeValue(status, sizeof(status), false);
  delay(1500);
  return printerConnected();
}

bool initCamera() {
  if (!psramFound()) {
    Serial.println("PSRAM not found");
    return false;
  }

  // AI Thinker ESP32-CAM pinout
  camera_config_t config = {};
  config.pin_pwdn = 32;
  config.pin_reset = -1;
  config.pin_xclk = 0;
  config.pin_sccb_sda = 26;
  config.pin_sccb_scl = 27;
  config.pin_d7 = 35;
  config.pin_d6 = 34;
  config.pin_d5 = 39;
  config.pin_d4 = 36;
  config.pin_d3 = 21;
  config.pin_d2 = 19;
  config.pin_d1 = 18;
  config.pin_d0 = 5;
  config.pin_vsync = 25;
  config.pin_href = 23;
  config.pin_pclk = 22;
  config.xclk_freq_hz = 20000000;
  config.ledc_timer = LEDC_TIMER_0;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size = FRAMESIZE_VGA;
  config.jpeg_quality = 12;
  config.fb_count = 1;
  config.fb_location = CAMERA_FB_IN_PSRAM;

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed: 0x%x\n", err);
    return false;
  }

  Serial.println("Camera initialized!");
  delay(1000); // Wait for auto exposure.
  return true;
}

// Pack eight pixels per byte, least significant bit first.
void setBlackPixel(int x, int y) {
  bitmap[y * BYTES_PER_ROW + x / 8] |= (1U << (x % 8));
}

// Bayer matrix for ordered dithering
const uint8_t bayer[4][4] = {
  { 0,  8,  2, 10},
  {12,  4, 14,  6},
  { 3, 11,  1,  9},
  {15,  7, 13,  5}
};

bool capturePhotoBitmap() {
  // Discard the old frame.
  camera_fb_t* fb = esp_camera_fb_get();
  if (fb) {
    esp_camera_fb_return(fb);
  }
  fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Capture failed!");
    return false;
  }

  const int w = fb->width;
  const int h = fb->height;
  if (w <= 0 || h <= 0) {
    esp_camera_fb_return(fb);
    Serial.println("Invalid frame size");
    return false;
  }

  size_t rgbBytes = (size_t)w * h * 3;
  uint8_t* rgb = (uint8_t*)ps_malloc(rgbBytes);
  if (!rgb) {
    esp_camera_fb_return(fb);
    Serial.println("Cannot allocate RGB buffer in PSRAM.");
    return false;
  }

  bool decoded = fmt2rgb888(fb->buf, fb->len, fb->format, rgb);
  esp_camera_fb_return(fb);
  if (!decoded) {
    Serial.println("JPEG decoding failed!");
    free(rgb);
    return false;
  }

  memset(bitmap, 0, sizeof(bitmap));

  // Crop and resize to fit the paper.
  int cropW = w;
  int cropH = h;
  if ((int64_t)w * PHOTO_HEIGHT > (int64_t)h * PRINT_WIDTH) {
    cropW = h * PRINT_WIDTH / PHOTO_HEIGHT;
  } else {
    cropH = w * PHOTO_HEIGHT / PRINT_WIDTH;
  }
  const int left = (w - cropW) / 2;
  const int top = (h - cropH) / 2;

  for (int y = 0; y < PHOTO_HEIGHT; ++y) {
    for (int x = 0; x < PRINT_WIDTH; ++x) {
      int dx = ROTATE_180 ? PRINT_WIDTH - 1 - x : x;
      int dy = ROTATE_180 ? PHOTO_HEIGHT - 1 - y : y;
      int sx = left + dx * cropW / PRINT_WIDTH;
      int sy = top + dy * cropH / PHOTO_HEIGHT;
      size_t p = ((size_t)sy * w + sx) * 3;
      // Convert RGB to grayscale.
      int gray = (rgb[p] + 2 * rgb[p + 1] + rgb[p + 2]) / 4;
      gray = constrain(gray + PHOTO_BRIGHTNESS, 0, 255);
      int threshold = bayer[y % 4][x % 4] * 16 + 8;
      if (gray < threshold) {
        setBlackPixel(x, y);
      }
    }
    if (y % 32 == 0) {
      delay(1);
    }
  }

  free(rgb);
  Serial.println("Bitmap ready");
  return true;
}

bool printBitmap() {
  if (!ensurePrinter()) {
    return false;
  }
  // Print intensity (A2)
  uint8_t intensity[] = {0x5D};
  if (!sendCommand(0xA2, intensity, sizeof(intensity))) {
    return false;
  }

  printAcknowledged = false;
  printAccepted = false;
  printComplete = false;
  // Request a monochrome print (A9).
  uint8_t request[] = {
    (uint8_t)(PHOTO_HEIGHT & 0xFF), (uint8_t)(PHOTO_HEIGHT >> 8), 0x30, 0x00
  };
  if (!sendCommand(0xA9, request, sizeof(request))) {
    return false;
  }

  unsigned long start = millis();
  while (!printAcknowledged && millis() - start < 5000 &&
         printerConnected()) {
    delay(10);
  }
  if (!printAcknowledged || !printAccepted || !printerConnected()) {
    Serial.println("Print request rejected, disconnected, or timed out.");
    return false;
  }

  // Send the bitmap in 20-byte BLE chunks.
  const size_t chunkSize = 20;
  const size_t bitmapBytes = sizeof(bitmap);

  for (size_t offset = 0; offset < bitmapBytes; offset += chunkSize) {
    if (!printerConnected()) {
      Serial.println("Printer disconnected during transfer.");
      return false;
    }
    size_t remaining = bitmapBytes - offset;
    size_t length = remaining < chunkSize ? remaining : chunkSize;
    imageChar->writeValue(bitmap + offset, length, false);
    delay(20);
  }

  // End image transmission (AD).
  uint8_t flush[] = {0x00};
  if (!sendCommand(0xAD, flush, sizeof(flush))) {
    return false;
  }

  start = millis();
  while (!printComplete && millis() - start < 30000 &&
         printerConnected()) {
    delay(10);
  }
  if (!printComplete) {
    Serial.println("Print completion timed out or disconnected!");
    return false;
  }
  return true;
}

void countdown() {
  for (int i = 3; i > 0; --i) {
    Serial.println(i);
    digitalWrite(LED_PIN, HIGH);
    delay(500);
    digitalWrite(LED_PIN, LOW);
    delay(500);
  }
}

void reportResult(bool ok) {
  digitalWrite(LED_PIN, LOW);
  Serial.println(ok ? "Print complete" : "Photo failed");
  if (!ok) {
    // Flash rapidly on error.
    for (int i = 0; i < 5; ++i) {
      digitalWrite(LED_PIN, HIGH);
      delay(100);
      digitalWrite(LED_PIN, LOW);
      delay(100);
    }
  }
}

bool takeAndPrint() {
  countdown();
  digitalWrite(LED_PIN, HIGH);
  return capturePhotoBitmap() && printBitmap();
}

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  delay(2500);

  cameraReady = initCamera();
  if (!cameraReady) {
    reportResult(false);
    return;
  }
  Serial.println("Photobot ready");
}

void loop() {
  if (cameraReady && digitalRead(BUTTON_PIN) == LOW) {
    delay(30); // Debounce
    if (digitalRead(BUTTON_PIN) == LOW) {
      reportResult(takeAndPrint());
      // Wait for release before taking another photo.
      while (digitalRead(BUTTON_PIN) == LOW) {
        delay(10);
      }
    }
  }
  delay(10);
}
