#include <Wire.h>
#include <U8g2lib.h>

#define SDA_PIN 8
#define SCL_PIN 9

U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

// Donne un nom selon l'adresse I2C trouvee
const char* nomPeripherique(byte addr) {
  switch (addr) {
    case 0x3C:
    case 0x3D:
      return "OLED SSD1306";
    case 0x68:
    case 0x69:
      return "MPU6050";
    default:
      return "peripherique inconnu";
  }
}

// Teste si une adresse repond sur le bus
bool presente(byte addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}

void setup() {
  Serial.begin(115200);
  delay(3000);
  Wire.setPins(SDA_PIN, SCL_PIN);
  Wire.begin();
  Wire.setClock(400000);
  u8g2.begin();
  Serial.println("Scan I2C (SDA=GPIO8, SCL=GPIO9)...");
}

void loop() {
  // 1) Scan complet, affiche dans le Moniteur Serie
  byte count = 0;
  for (byte addr = 1; addr < 127; addr++) {
    if (presente(addr)) {
      Serial.printf("Trouve : 0x%02X -> %s\n", addr, nomPeripherique(addr));
      count++;
    }
  }
  if (count == 0) {
    Serial.println("Aucun peripherique !");
  } else {
    Serial.printf("Total : %d peripherique(s)\n", count);
  }
  Serial.println("---");

  // 2) Affichage sur l'ecran OLED
  bool oled = presente(0x3C);
  bool mpu = presente(0x68);

  char l1[32];
  char l2[32];
  char l3[32];
  snprintf(l1, sizeof(l1), "OLED 0x3C: %s", oled ? "detecte" : "absent");
  snprintf(l2, sizeof(l2), "MPU6050 0x68: %s", mpu ? "detecte" : "absent");
  snprintf(l3, sizeof(l3), "Total : %d periph.", count);

  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(0, 10, "SCAN I2C");
  u8g2.drawStr(0, 28, l1);
  u8g2.drawStr(0, 42, l2);
  u8g2.drawStr(0, 58, l3);
  u8g2.sendBuffer();

  delay(3000);
}