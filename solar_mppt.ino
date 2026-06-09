#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);

#define RELAY_PIN 7

// ===== CONSTANTS =====
const float R1 = 10000.0;
const float R2 = 3300.0;
const float VREF = 5.0;
const float ADC_RES = 1023.0;
const float R_SHUNT = 3.0; 
const float DIVIDER_FACTOR = (R1 + R2) / R2; 

const float BATT_FULL = 14.4;
const float BATT_LOW  = 11.5;
const float EPSILON = 0.05;

const unsigned long SAMPLE_INTERVAL  = 400;
const unsigned long DISPLAY_INTERVAL = 1500; 

// ===== VARIABLES =====
float V_batt  = 0.0;
float V_panel = 0.0;
float I_panel = 0.0;
float P_panel = 0.0;
float P_max   = 0.0;
float V_mpp   = 0.0;
float P_prev  = 0.0;
float V_prev  = 0.0;

unsigned long lastSample  = 0;
unsigned long lastDisplay = 0;
bool screen = false;

float readAverage(int pin) {
  long sum = 0;
  for (int i = 0; i < 15; i++) { // Slightly more samples for stability
    sum += analogRead(pin);
    delay(2);
  }
  return sum / 15.0;
}

void readSensors() {
  // 1. Battery Voltage (A0)
  V_batt = (readAverage(A0) * VREF / ADC_RES) * DIVIDER_FACTOR;

  // 2. Panel Voltage (A3)
  float v3_pin = (readAverage(A3) * VREF / ADC_RES);
  V_panel = v3_pin * DIVIDER_FACTOR;

  // 3. Panel Current (A2 vs A3)
  // IMPORTANT: Current is the voltage DROP across the shunt.
  // We compare A3 (before shunt) and A2 (after shunt).
  float v2_pin = (readAverage(A2) * VREF / ADC_RES);
  float voltageDrop = v3_pin - v2_pin; 
  
  I_panel = voltageDrop / R_SHUNT;

  if (I_panel < 0.01) I_panel = 0.0; // Noise filter
  P_panel = V_panel * I_panel;
}

void runMPPT() {

  if (P_panel > P_max) {
    P_max = P_panel;
    V_mpp = V_panel;
  }
}

void runProtection() {
  if (V_batt < BATT_FULL && V_panel > (V_batt + 0.5)) {
    digitalWrite(RELAY_PIN, HIGH); 
  } else {
    digitalWrite(RELAY_PIN, LOW);
  }
}

void updateDisplay() {
  lcd.clear();
  if (!screen) {
    lcd.setCursor(0, 0);
    lcd.print("PV:"); lcd.print(V_panel, 1);
    lcd.print("V I:"); lcd.print(I_panel, 2);
    lcd.setCursor(0, 1);
    lcd.print("P:"); lcd.print(P_panel, 1);
    lcd.print("W MP:"); lcd.print(P_max, 1);
  } else {
    lcd.setCursor(0, 0);
    lcd.print("Batt:"); lcd.print(V_batt, 2); lcd.print("V");
    lcd.setCursor(0, 1);
    if (digitalRead(RELAY_PIN)) lcd.print("Status: CHARGING");
    else lcd.print("Status: IDLE");
  }
  screen = !screen;
}

void setup() {
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);
  Serial.begin(9600);
  lcd.init();
  lcd.backlight();
  lcd.print("  SOLAR MPPT  ");
  delay(2000);
}

void loop() {
  unsigned long now = millis();
  if (now - lastSample >= SAMPLE_INTERVAL) {
    lastSample = now;
    readSensors();
    runMPPT();
    runProtection();
  }
  if (now - lastDisplay >= DISPLAY_INTERVAL) {
    lastDisplay = now;
    updateDisplay();
  }
}
