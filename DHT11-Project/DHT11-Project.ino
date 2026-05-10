#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define I2C_ADDRESS 0x3C

#define DHT_PIN 1
#define DHT_TYPE DHT11

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
DHT dht(DHT_PIN, DHT_TYPE);

const unsigned char epd_bitmap_temp[] PROGMEM = {
  0x03, 0x00, 0x04, 0x80, 0x04, 0x80, 0x06, 0x80, 0x04, 0x80, 0x06, 0x80, 0x04, 0x80, 0x06, 0x80,
  0x04, 0x80, 0x04, 0x80, 0x08, 0x40, 0x10, 0x20, 0x11, 0xe0, 0x13, 0xe0, 0x0f, 0xc0, 0x07, 0x80
};

const unsigned char epd_bitmap_humi[] PROGMEM = {
  0x03, 0x00, 0x03, 0x00, 0x04, 0x80, 0x0c, 0xc0, 0x08, 0x40, 0x10, 0x20, 0x20, 0x10, 0x40, 0x08,
  0x40, 0x08, 0x50, 0x08, 0x50, 0x08, 0x50, 0x08, 0x4c, 0x08, 0x20, 0x10, 0x10, 0x20, 0x0f, 0xc0
};

void setup() {
  Serial.begin(115200);
  Wire.begin(8, 9);
  dht.begin();

  if (!display.begin(SSD1306_SWITCHCAPVCC, I2C_ADDRESS)) while (1);
  display.clearDisplay();
  display.display();
}

void loop() {
  float humidity    = dht.readHumidity();
  float temperature = dht.readTemperature();

  display.clearDisplay();

  // ฝั่งซ้าย Temperature
  display.drawBitmap(23, 8, epd_bitmap_temp, 16, 16, SSD1306_WHITE);

  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(9, 34);
  if (isnan(temperature)) display.print("--");
  else display.print(temperature, 0);

  display.setTextSize(1);
  display.setCursor(37, 34);
   display.print("\xF7" "C");

  // ── เส้นคั่นแนวตั้ง ──
  display.drawLine(63, 2, 63, 61, SSD1306_WHITE);

  // ฝั่งขวา Humidity 
  display.drawBitmap(88, 8, epd_bitmap_humi, 16, 16, SSD1306_WHITE);

  display.setTextSize(2);
  display.setCursor(77, 34);
  if (isnan(humidity)) display.print("--");
  else display.print(humidity, 0);

  display.setTextSize(1);
  display.setCursor(107, 34);
  display.print("%");

  display.display();

  delay(2000);
}