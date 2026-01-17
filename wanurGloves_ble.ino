#include <Arduino.h>
#include <BleKeyboard.h>
#include <HX711.h>

// ==========================================
// 1. PINOUT
// ==========================================
#define LOADCELL_DOUT 6
#define LOADCELL_SCK  7
#define GRAVITY 9.8

#define ROW_PIN 4
int COL_PINS[4] = {10, 5, 20, 21}; 

// PERBAIKAN 1: Ukuran array ditambah 1 untuk Null Terminator (\0)
char huruf[20]; // Buffer terima agak gedean dikit biar aman
char keymap[5] = {'f','g','h','j', '\0'}; // Tambah \0 di akhir

// ==========================================
// 2. OBJEK GLOBAL
// ==========================================
HX711 scale;
BleKeyboard bleKeyboard("MediGrip-Controller", "ESP32C3", 100);

unsigned long lastKeyTime[4] = {0,0,0,0};
unsigned long lastHeartbeat = 0;
unsigned long lastLoadcellPrint = 0;

void setup() {
  // 1. CPU Speed Check
  // setCpuFrequencyMhz(80); 

  Serial.begin(115200);
  // delay(4000);
  Serial.println("\n\n=== MEDIGRIP SYSTEM (OFFLINE MODE) ===");

  // --- 2. BLE SETUP ---
  bleKeyboard.begin();
  Serial.println("[1] BLE Keyboard Started. Menunggu koneksi Bluetooth...");

  // --- 3. LOADCELL SETUP ---
  scale.begin(LOADCELL_DOUT, LOADCELL_SCK);
  Serial.print("[2] Cek Loadcell... ");
  scale.set_scale(170.0); // <-- Nanti Anda perlu kalibrasi nilai ini agar akurat
  scale.tare(); // Reset ke 0 saat nyala
  Serial.println("OK (Tared).");

  // --- 4. GPIO SETUP ---
  pinMode(ROW_PIN, OUTPUT);
  digitalWrite(ROW_PIN, LOW);
  for(int i=0; i<4; i++) pinMode(COL_PINS[i], INPUT_PULLUP);
  
  Serial.println("=== LOOP START ===");
}

void loop() {
  // --- BAGIAN 1: TERIMA UPDATE KEYMAP DARI HP ---
  if (bleKeyboard.getDataChar(huruf, sizeof(huruf))) {
    // Pastikan data yang diterima cukup panjang (misal 4 huruf)
    if (strlen(huruf) >= 4) {
      for(int i=0; i<4; i++){
        keymap[i] = huruf[i];
      }
      keymap[4] = '\0'; // Kunci penutup string
      
      Serial.print("Keymap Diupdate: ");
      Serial.println(keymap);
    }
  }

  // --- BAGIAN 2: DETAK JANTUNG (STATUS) ---
  if (millis() - lastHeartbeat > 3000) {
      lastHeartbeat = millis();
      if(bleKeyboard.isConnected()) {
        Serial.println("(BLE Connected) "); 
      } else {
        Serial.print("(Waiting BLE) ");
      }
  }

  // --- BAGIAN 3: BLE KEYBOARD (TOMBOL FISIK) ---
  for (int i = 0; i < 4; i++) {
    if (digitalRead(COL_PINS[i]) == LOW) {
      if (millis() - lastKeyTime[i] > 150) { 
        lastKeyTime[i] = millis();
        
        Serial.printf("\n[KEY] Tombol %d ditekan -> Kirim '%c'", i, keymap[i]); 
        
        if (bleKeyboard.isConnected()) {
            bleKeyboard.write(keymap[i]);
        }
      }
    }
  }

  // --- BAGIAN 4: LOADCELL & KIRIM DATA ---
  // Kita baca setiap 500ms (2 kali sedetik) - Ini aman buat BLE
  if (millis() - lastLoadcellPrint > 500) {
    lastLoadcellPrint = millis();
    
    // Default nilai 0 jika sensor error
    long reading = 0; 
    
    if (scale.is_ready()) {
        // Baca data raw
        reading = abs(scale.get_units(1)); 

        
        // Debugging di Serial Monitor
        // Serial.print("Loadcell: "); Serial.println(reading);
    }

    // KIRIM KE HP LEWAT SINI (JANGAN DI LUAR IF INI)
    if (bleKeyboard.isConnected()) {
        // Ubah angka Long/Int menjadi String agar bisa dikirim
        String dataKirim = String(reading);
        
        // Kirim angka tekanannya (misal "1500")
        bleKeyboard.sendMyData(dataKirim.c_str()); 
        
        // Debug
        // Serial.print(" >> Sent to HP: "); Serial.println(dataKirim);
    }
  }

  delay(100); // Delay kecil untuk stabilitas CPU
}