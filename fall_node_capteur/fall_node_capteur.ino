#include <Wire.h>
#include <U8g2lib.h>

#define SDA_PIN 8
#define SCL_PIN 9
const uint8_t MPU_ADDR = 0x68;

U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

// Seuils (en g) et durees (en ms) : a regler avec vos essais
const float SEUIL_CHUTE_LIBRE = 0.5;
const float SEUIL_IMPACT      = 2.5;
const float SEUIL_IMMOBILE    = 0.20;   // ecart max a 1 g apres le choc
const unsigned long FENETRE_MS = 1000;  // chute libre avant impact
const unsigned long ATTENTE_MS = 500;   // on laisse passer le choc
const unsigned long VERIF_MS   = 1000;  // duree de verification d'immobilite
const unsigned long ALERTE_MS  = 5000;  // duree d'affichage de l'alerte
const unsigned long PERIODE_MS = 20;    // 50 Hz

enum Etat { NORMAL, CANDIDAT, VERIF, ALERTE };
Etat etat = NORMAL;

float ax, ay, az, mag, gmag;
float gx, gy, gz;
float gOffX = 0, gOffY = 0, gOffZ = 0, accScale = 1.0;
bool mpuOk = false;
unsigned long tEchantillon = 0, tAffichage = 0;
unsigned long tChuteLibre = 0, tImpact = 0, tVerif = 0, tAlerte = 0;
float pic = 0, gpic = 0, mouvMax = 0;
bool libreVue = false;
unsigned long eventId = 0;

void ecrireReg(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}

bool initMPU() {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x75);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(MPU_ADDR, (uint8_t)1) != 1) return false;
  uint8_t id = Wire.read();
  Serial.print("WHO_AM_I = 0x");
  Serial.println(id, HEX);
  ecrireReg(0x6B, 0x00);  // sortie de veille
  ecrireReg(0x1C, 0x10);  // accelerometre +-8 g
  ecrireReg(0x1B, 0x10);  // gyroscope +-1000 dps
  ecrireReg(0x1A, 0x03);  // filtre passe-bas
  return true;
}

bool lireMPU() {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(MPU_ADDR, (uint8_t)14) != 14) return false;
  int16_t rax = (Wire.read() << 8) | Wire.read();
  int16_t ray = (Wire.read() << 8) | Wire.read();
  int16_t raz = (Wire.read() << 8) | Wire.read();
  Wire.read(); Wire.read();  // temperature ignoree
  int16_t rgx = (Wire.read() << 8) | Wire.read();
  int16_t rgy = (Wire.read() << 8) | Wire.read();
  int16_t rgz = (Wire.read() << 8) | Wire.read();
  ax = rax / 4096.0 * accScale;
  ay = ray / 4096.0 * accScale;
  az = raz / 4096.0 * accScale;
  mag = sqrt(ax * ax + ay * ay + az * az);
  gx = rgx / 32.8 - gOffX;
  gy = rgy / 32.8 - gOffY;
  gz = rgz / 32.8 - gOffZ;
  gmag = sqrt(gx * gx + gy * gy + gz * gz);
  return true;
}

void calibrer() {
  Serial.println("Calibration : ne touchez pas la carte...");
  const int N = 200;
  float sx = 0, sy = 0, sz = 0, sm = 0;
  int n = 0;
  for (int i = 0; i < N; i++) {
    if (lireMPU()) { sx += gx; sy += gy; sz += gz; sm += mag; n++; }
    delay(10);
  }
  if (n < N / 2) { Serial.println("Calibration echouee"); return; }
  gOffX = sx / n; gOffY = sy / n; gOffZ = sz / n;
  accScale = 1.0 / (sm / n);
  Serial.printf("Offsets gyro: %.1f %.1f %.1f dps, echelle accel: %.4f\n",
                gOffX, gOffY, gOffZ, accScale);
}

void afficher() {
  char buf[32];
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(0, 10, "FALL MONITOR / node01");
  snprintf(buf, sizeof(buf), "Accel: %.2f g", mag);
  u8g2.drawStr(0, 26, buf);
  if (!mpuOk) {
    u8g2.drawStr(0, 42, "MPU6050 ERREUR");
  } else if (etat == ALERTE) {
    u8g2.drawStr(0, 42, "POSSIBLE FALL");
    snprintf(buf, sizeof(buf), "Pic: %.2f g  #%lu", pic, eventId);
    u8g2.drawStr(0, 54, buf);
  } else if (etat == NORMAL) {
    u8g2.drawStr(0, 42, "Etat: NORMAL");
  } else if (etat == CANDIDAT) {
    u8g2.drawStr(0, 42, "Etat: CANDIDAT");
  } else {
    u8g2.drawStr(0, 42, "Etat: VERIF");
  }
  u8g2.drawStr(0, 63, "MQTT: absent");
  u8g2.sendBuffer();
}

void setup() {
  Serial.begin(115200);
  delay(3000);
  Wire.setPins(SDA_PIN, SCL_PIN);
  Wire.begin();
  Wire.setClock(400000);
  u8g2.begin();
  mpuOk = initMPU();
  Serial.println(mpuOk ? "MPU6050 OK" : "MPU6050 ERREUR");
  if (mpuOk) calibrer();
  Serial.println("t_ms,ax,ay,az,mag,gmag,etat");
}

void loop() {
  unsigned long now = millis();
  if (now - tEchantillon < PERIODE_MS) return;
  tEchantillon = now;

  mpuOk = lireMPU();
  if (!mpuOk) {
    if (now - tAffichage > 500) { tAffichage = now; afficher(); }
    return;
  }

  if (mag < SEUIL_CHUTE_LIBRE) tChuteLibre = now;

  switch (etat) {
    case NORMAL:
      if (mag > SEUIL_IMPACT) {
        pic = mag;
        gpic = gmag;
        libreVue = (tChuteLibre > 0 && (now - tChuteLibre) < FENETRE_MS);
        tImpact = now;
        etat = CANDIDAT;
      }
      break;
    case CANDIDAT:
      if (mag > pic) pic = mag;
      if (gmag > gpic) gpic = gmag;
      if (now - tImpact >= ATTENTE_MS) {
        tVerif = now;
        mouvMax = 0;
        etat = VERIF;
      }
      break;
    case VERIF: {
      float ecart = fabs(mag - 1.0);
      if (ecart > mouvMax) mouvMax = ecart;
      if (now - tVerif >= VERIF_MS) {
        if (mouvMax < SEUIL_IMMOBILE) {
          eventId++;
          etat = ALERTE;
          tAlerte = now;
          Serial.printf("#EVENT,id=%lu,pic_g=%.2f,gyro_dps=%.0f,chute_libre=%d,mouv_apres=%.2f\n",
                        eventId, pic, gpic, libreVue ? 1 : 0, mouvMax);
        } else {
          Serial.printf("#REJET,pic_g=%.2f,mouv_apres=%.2f\n", pic, mouvMax);
          etat = NORMAL;
        }
      }
      break;
    }
    case ALERTE:
      if (now - tAlerte >= ALERTE_MS) etat = NORMAL;
      break;
  }

  Serial.printf("%lu,%.3f,%.3f,%.3f,%.3f,%.1f,%d\n", now, ax, ay, az, mag, gmag, (int)etat);

  if (now - tAffichage >= 200) {
    tAffichage = now;
    afficher();
  }
}