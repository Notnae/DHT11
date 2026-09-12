#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define I2C_ADDRESS 0x3C

#define DHT_PIN 1
#define DHT_TYPE DHT11

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
DHT dht(DHT_PIN, DHT_TYPE);

// ── UUID มาตรฐาน Nordic UART Service (แก้ปัญหา SPP ไม่ขึ้นในแอป) ──
#define SERVICE_UUID           "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define CHARACTERISTIC_UUID_RX "6E400002-B5A3-F393-E0A9-E50E24DCCA9E" // ขารับคำสั่งจากมือถือ (Write)
#define CHARACTERISTIC_UUID_TX "6E400003-B5A3-F393-E0A9-E50E24DCCA9E" // ขาส่งค่ากลับมือถือ (Notify)

BLECharacteristic *pTxCharacteristic = nullptr;
bool deviceConnected = false;
bool isDisplayOn = true; // สถานะจอเริ่มต้น: เปิด

const unsigned char epd_bitmap_temp[] PROGMEM = {
  0x03, 0x00, 0x04, 0x80, 0x04, 0x80, 0x06, 0x80, 0x04, 0x80, 0x06, 0x80, 0x04, 0x80, 0x06, 0x80,
  0x04, 0x80, 0x04, 0x80, 0x08, 0x40, 0x10, 0x20, 0x11, 0xe0, 0x13, 0xe0, 0x0f, 0xc0, 0x07, 0x80
};

const unsigned char epd_bitmap_humi[] PROGMEM = {
  0x03, 0x00, 0x03, 0x00, 0x04, 0x80, 0x0c, 0xc0, 0x08, 0x40, 0x10, 0x20, 0x20, 0x10, 0x40, 0x08,
  0x40, 0x08, 0x50, 0x08, 0x50, 0x08, 0x50, 0x08, 0x4c, 0x08, 0x20, 0x10, 0x10, 0x20, 0x0f, 0xc0
};

// ── ดักจับสถานะเชื่อมต่อของบลูทูธ ──
class MyServerCallbacks: public BLEServerCallbacks {
    void onConnect(BLEServer* pServer) {
      deviceConnected = true;
      Serial.println("BLE Client Connected");
    }

    void onDisconnect(BLEServer* pServer) {
      deviceConnected = false;
      Serial.println("BLE Client Disconnected, restarting advertising...");
      pServer->getAdvertising()->start(); // เปิดกระจายสัญญาณใหม่อัตโนมัติเมื่อหลุด
    }
};

// ── คลาสรับคำสั่งเปิด/ปิดจอจากมือถือ ──
class ControlCallbacks: public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *pCharacteristic) {
      String value = pCharacteristic->getValue();
      
      // ตัดช่องว่างหรือตัวขึ้นบรรทัดใหม่ (\r, \n) ออก
      value.trim();

      if (value.length() > 0) {
        char cmd = value[0];
        if (cmd == '1' || value.equalsIgnoreCase("ON")) {
          isDisplayOn = true;
          display.ssd1306_command(SSD1306_DISPLAYON);
          Serial.println("Display: ON");

          if (deviceConnected && pTxCharacteristic != nullptr) {
            pTxCharacteristic->setValue("OLED: ON\n");
            pTxCharacteristic->notify();
          }
        } else if (cmd == '0' || value.equalsIgnoreCase("OFF")) {
          isDisplayOn = false;
          display.clearDisplay();
          display.display();
          display.ssd1306_command(SSD1306_DISPLAYOFF);
          Serial.println("Display: OFF");

          if (deviceConnected && pTxCharacteristic != nullptr) {
            pTxCharacteristic->setValue("OLED: OFF\n");
            pTxCharacteristic->notify();
          }
        }
      }
    }
};

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n--- ESP32-C3 Starting with BLE (Nordic UART) ---");

  Wire.begin(8, 9);
  dht.begin();

  if (!display.begin(SSD1306_SWITCHCAPVCC, I2C_ADDRESS)) {
    Serial.println("SSD1306 allocation failed!");
    while (1);
  }
  display.clearDisplay();
  display.display();

  // ── เริ่มต้นระบบ BLE ──
  BLEDevice::init("ESP32C3-OLED");
  BLEServer *pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());

  BLEService *pService = pServer->createService(SERVICE_UUID);

  // ขาส่งข้อความกลับมือถือ (TX)
  pTxCharacteristic = pService->createCharacteristic(
                        CHARACTERISTIC_UUID_TX,
                        BLECharacteristic::PROPERTY_NOTIFY
                      );
  pTxCharacteristic->addDescriptor(new BLE2902());

  // ขารับคำสั่งจากมือถือ (RX)
  BLECharacteristic *pRxCharacteristic = pService->createCharacteristic(
                                           CHARACTERISTIC_UUID_RX,
                                           BLECharacteristic::PROPERTY_WRITE |
                                           BLECharacteristic::PROPERTY_WRITE_NR
                                         );
  pRxCharacteristic->setCallbacks(new ControlCallbacks());

  pService->start();

  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->setScanResponse(true);
  pAdvertising->setMinPreferred(0x06);
  pAdvertising->setMinPreferred(0x12);
  BLEDevice::startAdvertising();

  Serial.println("BLE Ready, waiting for connection...");
}

void loop() {
  static unsigned long lastRead = 0;
  unsigned long now = millis();

  if (now - lastRead >= 2000) {
    lastRead = now;

    float humidity    = dht.readHumidity();
    float temperature = dht.readTemperature();

    if (isnan(humidity) || isnan(temperature)) {
      Serial.println("Failed to read from DHT sensor!");
    } else {
      Serial.print("Temp: ");
      Serial.print(temperature, 1);
      Serial.print(" °C | Humi: ");
      Serial.print(humidity, 1);
      Serial.println(" %");
    }

    if (isDisplayOn) {
      display.clearDisplay();

      // Temperature
      display.drawBitmap(23, 8, epd_bitmap_temp, 16, 16, SSD1306_WHITE);
      display.setTextSize(2);
      display.setTextColor(SSD1306_WHITE);
      display.setCursor(9, 34);
      if (isnan(temperature)) display.print("--");
      else display.print(temperature, 0);

      display.setTextSize(1);
      display.setCursor(37, 34);
      display.print("\xF7" "C");

      // Divider Line
      display.drawLine(63, 2, 63, 61, SSD1306_WHITE);

      // Humidity
      display.drawBitmap(88, 8, epd_bitmap_humi, 16, 16, SSD1306_WHITE);
      display.setTextSize(2);
      display.setCursor(77, 34);
      if (isnan(humidity)) display.print("--");
      else display.print(humidity, 0);

      display.setTextSize(1);
      display.setCursor(107, 34);
      display.print("%");

      display.display();
    }
  }
}
