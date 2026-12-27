#include <AccelStepper.h>

// ── Lazer Role ────────────────────────────────────────────
#define Laser_Pin 8 // lazer role pini

// ───────────────Y Ekseni ──────────────────────────────────
#define STEP_PIN_Y   4   // Y step pul
#define DIR_PIN_Y    7   // Y dir
#define ENDSTOP_Y    11   // Y ekseni endstop

const float ADIM_PER_DERECE_Y = 6400.0 / 360.0;
const int MAX_SPEED_Y  = 100000;
const int ACCEL_Y      = 20000;
const float MIN_DERECE_Y = 0.0;
const float MAX_DERECE_Y = 335.0;

AccelStepper motorY(AccelStepper::DRIVER, STEP_PIN_Y, DIR_PIN_Y);

// ── TB6600 - X Ekseni ─────────────────────────────────────
#define PUL_PIN      3   // TB6600 PUL+
#define DIR_PIN_X    5   // TB6600 DIR+
#define ENDSTOP_X    6   // X ekseni endstop

const float ADIM_PER_DERECE_X = 8300.0 / 360.0;
const int MAX_SPEED_X = 100000;
const int ACCEL_X     = 20000;
const float MIN_DERECE_X = 0.0;
const float MAX_DERECE_X = 335.0;

AccelStepper motorX(AccelStepper::DRIVER, PUL_PIN, DIR_PIN_X);

// ── Durum değişkenleri ────────────────────────────────────
long hedefX = 0;
long hedefY = 0;
bool homingXTamam = false;
bool homingYTamam = false;
bool laser_ch = false; 

// ── Yardımcı fonksiyonlar ─────────────────────────────────
long derecedenAdimX(float d) { return (long)(d * ADIM_PER_DERECE_X); }
long derecedenAdimY(float d) { return (long)(d * ADIM_PER_DERECE_Y); }

bool endstopX() {  return digitalRead(ENDSTOP_X) == HIGH; }
bool endstopY() {  return digitalRead(ENDSTOP_Y) == HIGH; }
// ── Homing: X (TB6600) ────────────────────────────────────
void homingX() {
  SerialUSB.println("[X] Homing basliyor...");
  homingXTamam = false;

  motorX.setMaxSpeed(2000);
  motorX.setAcceleration(1000);
  motorX.move(-99999999);

  while (!endstopX()) motorX.run();

  motorX.stop();
  motorX.setCurrentPosition(0);
  hedefX = 0;

  motorX.setMaxSpeed(MAX_SPEED_X);
  motorX.setAcceleration(ACCEL_X);

  homingXTamam = true;
  SerialUSB.println("[X] Homing tamamlandi — 0 derece");
}

// ── Homing: Y (TB6600) ────────────────────────────────
void homingY() {
  SerialUSB.println("[Y] Homing basliyor...");
  homingYTamam = false;

  motorY.setMaxSpeed(500);
  motorY.setAcceleration(300);
  motorY.move(-99999999);

  while (!endstopY()) motorY.run();

  motorY.stop();
  motorY.setCurrentPosition(0);
  hedefY = 0;

  motorY.setMaxSpeed(MAX_SPEED_Y);
  motorY.setAcceleration(ACCEL_Y);

  homingYTamam = true;
  SerialUSB.println("[Y] Homing tamamlandi — 0 derece");
}

// ── Komut işleyici ────────────────────────────────────────
// Desteklenen formatlar:
//   "X90"       → Sadece X'i 90°'ye götür
//   "Y180"      → Sadece Y'yi 180°'ye götür
//   "X90Y180"   → X ve Y'yi AYNI ANDA başlat
//   "Y45X270"   → Sıra farketmez, yine aynı anda
//   "S"         → Her iki ekseni durdur
//   "H"         → Her iki ekseni homing yap
//   "HX"        → Sadece X homing
//   "HY"        → Sadece Y homing

void komutIsle(String veri) {
  veri.trim();
  veri.toUpperCase();
  SerialUSB.println("Komut: " + veri);

  // ── Dur ──
  if (veri == "S") {
    motorX.stop(); motorY.stop();
    SerialUSB.println("Her iki motor durduruldu.");
    return;
  }

  if (veri == "LO") { 
    digitalWrite(Laser_Pin, LOW);
    return;
  }

  if (veri == "LC") { 
    digitalWrite(Laser_Pin, HIGH);
    return;
  }

  // ── Homing ──
  if (veri == "H")  { homingX(); homingY(); return; }
  if (veri == "HX") { homingX(); return; }
  if (veri == "HY") { homingY(); return; }

  // ── X ve/veya Y hareketi ──
  // Komut içinde 'X' ve/veya 'Y' ara, değerini parse et
  bool xVar = false, yVar = false;
  float derX = -1, derY = -1;

  int xIdx = veri.indexOf('X');
  int yIdx = veri.indexOf('Y');

  if (xIdx != -1) {
    xVar = true;
    // X'den sonraki sayıyı oku (Y veya string sonu kadar)
    int bitis = (yIdx != -1 && yIdx > xIdx) ? yIdx : veri.length();
    derX = veri.substring(xIdx + 1, bitis).toFloat();
  }

  if (yIdx != -1) {
    yVar = true;
    // Y'den sonraki sayıyı oku (X veya string sonu kadar)
    int bitis = (xIdx != -1 && xIdx > yIdx) ? xIdx : veri.length();
    derY = veri.substring(yIdx + 1, bitis).toFloat();
  }

  if (!xVar && !yVar) {
    SerialUSB.println("Gecersiz komut! Ornekler: X90  Y180  X45Y270  H  HX  HY  S");
    return;
  }

  // X hedefini ayarla
  if (xVar) {
    if (!homingXTamam) {
      SerialUSB.println("[X] Once homing yapilmali! (HX komutu)");
    } else if (derX < MIN_DERECE_X || derX > MAX_DERECE_X) {
      SerialUSB.println("[X] Sinir disi! (0-335 derece)");
    } else {
      hedefX = derecedenAdimX(derX);
      motorX.moveTo(hedefX);
      SerialUSB.print("[X] Hedef: "); SerialUSB.print(derX);
      SerialUSB.print(" derece = "); SerialUSB.print(hedefX); SerialUSB.println(" adim");
    }
  }

  // Y hedefini ayarla — aynı fonksiyon çağrısında, motorlar loop()'ta koşar
  if (yVar) {
    if (!homingYTamam) {
      SerialUSB.println("[Y] Once homing yapilmali! (HY komutu)");
    } else if (derY < MIN_DERECE_Y || derY > MAX_DERECE_Y) {
      SerialUSB.println("[Y] Sinir disi! (0-335 derece)");
    } else {
      hedefY = derecedenAdimY(derY);
      motorY.moveTo(hedefY);
      SerialUSB.println(hedefY);
      SerialUSB.print("[Y] Hedef: "); SerialUSB.print(derY);
      SerialUSB.print(" derece = "); SerialUSB.print(hedefY); SerialUSB.println(" adim");
    }
  }
}

// ── Setup ─────────────────────────────────────────────────
void setup() {
  SerialUSB.begin(115200);

  pinMode(ENDSTOP_X, INPUT_PULLUP);
  pinMode(ENDSTOP_Y, INPUT_PULLUP);

  pinMode(Laser_Pin,OUTPUT);
  digitalWrite(Laser_Pin,HIGH);

  motorX.setMaxSpeed(MAX_SPEED_X);
  motorX.setAcceleration(ACCEL_X);

  motorY.setMaxSpeed(MAX_SPEED_Y);
  motorY.setAcceleration(ACCEL_Y);

  SerialUSB.println("=== Sistem Hazir ===");
  SerialUSB.println("Komutlar: X<derece>  Y<derece>  H  HX  HY  S");
}

// ── Loop ──────────────────────────────────────────────────
void loop() {

  // X endstop güvenlik
  if (homingXTamam && endstopX() && motorX.speed() < 0) {
    motorX.stop();
    motorX.setCurrentPosition(0);
    hedefX = 0;
    SerialUSB.println("[X][ENDSTOP] Sinira ulasildi — sifirlandi");
  }

  // Y endstop güvenlik
  if (homingYTamam && endstopY() && motorY.speed() < 0) {
    motorY.stop();
    motorY.setCurrentPosition(0);
    hedefY = 0;
    SerialUSB.println("[Y][ENDSTOP] Sinira ulasildi — sifirlandi");
  }

  // Seri komut al
  if (SerialUSB.available()) {
    char c = SerialUSB.read();
    static String veri = "";
    if (c == '\n' || c == '\r') {
     if (veri.length() > 0) {
       komutIsle(veri);
        veri = "";
      }
    } else {
      veri += c;
    }
  }

  // Her iki motoru çalıştır
  motorX.run();
  motorY.run();

  // X hedefe ulaşma bildirimi
  static long sonRaporX = 999999;
  if (homingXTamam && motorX.distanceToGo() == 0 && motorX.currentPosition() == hedefX) {
    if (sonRaporX != hedefX) {
      SerialUSB.print("[X] Hedefe ulasildi: ");
      SerialUSB.print(motorX.currentPosition() / ADIM_PER_DERECE_X);
      SerialUSB.println(" derece");
      sonRaporX = hedefX;
    }
  }

  // Y hedefe ulaşma bildirimi
  static long sonRaporY = 999999;
  if (homingYTamam && motorY.distanceToGo() == 0 && motorY.currentPosition() == hedefY) {
    if (sonRaporY != hedefY) {
      SerialUSB.print("[Y] Hedefe ulasildi: ");
      SerialUSB.print(motorY.currentPosition() / ADIM_PER_DERECE_Y);
      SerialUSB.println(" derece");
      sonRaporY = hedefY;
    }
  }
}