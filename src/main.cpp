#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include "DHT.h"
#include "config.h"

// --- Nesneler ---
DHT dht(DHT_PIN, DHT_TYPE);
WiFiClientSecure secured_client;
UniversalTelegramBot bot(BOT_TOKEN, secured_client);

EventGroupHandle_t wifiEventGroup;
const int WIFI_CONNECTED_BIT = BIT0;

// ==========================================
// YENİ: PAYLAŞILAN VERİ VE MUTEX KİLİDİ
// ==========================================
struct SensorData {
    float temperature;
    float humidity;
    bool isCritical;
} currentData;

SemaphoreHandle_t dataMutex; // İki çekirdeğin çarpışmasını önleyen kilit

// ==========================================
// GÖREV PROTOTİPLERİ VE FONKSİYONLAR
// ==========================================
void vSensorTask(void *pvParameters);
void vTelegramTask(void *pvParameters);
void handleNewMessages(int numNewMessages);

void WiFiEvent(WiFiEvent_t event) {
    switch (event) {
        case SYSTEM_EVENT_STA_GOT_IP:
            Serial.print("Wokwi Agina Baglandi. IP: ");
            Serial.println(WiFi.localIP());
            xEventGroupSetBits(wifiEventGroup, WIFI_CONNECTED_BIT);
            break;
        case SYSTEM_EVENT_STA_DISCONNECTED:
            xEventGroupClearBits(wifiEventGroup, WIFI_CONNECTED_BIT);
            WiFi.reconnect();
            break;
        default: break;
    }
}

void setup() {
    Serial.begin(115200);
    dht.begin();

    secured_client.setInsecure(); // Wokwi SSL Bypass

    // FreeRTOS Objeleri
    wifiEventGroup = xEventGroupCreate();
    dataMutex = xSemaphoreCreateMutex(); // Mutex'i yarat

    // Verilerin ilk değerleri
    currentData.temperature = 0.0;
    currentData.humidity = 0.0;
    currentData.isCritical = false;

    WiFi.onEvent(WiFiEvent);
    WiFi.begin(WIFI_SSID, WIFI_PASS);

    xTaskCreatePinnedToCore(vTelegramTask, "TelegramTask", 8192, NULL, 1, NULL, 0);
    xTaskCreatePinnedToCore(vSensorTask, "SensorTask", 2048, NULL, 1, NULL, 1);
}

void loop() {
    vTaskDelete(NULL);
}

// ==========================================
// GÖREV 1: Sensör Okuma (Core 1)
// ==========================================
void vSensorTask(void *pvParameters) {
    while (true) {
        float t = dht.readTemperature();
        float h = dht.readHumidity();

        if (!isnan(t)) {
            // VERİYİ GÜNCELLEMEDEN ÖNCE MUTEX KİLİDİNİ AL
            if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
                currentData.temperature = t;
                currentData.humidity = h;
                currentData.isCritical = (t > TEMP_THRESHOLD);
                
                // İŞİM BİTTİ, KİLİDİ AÇ
                xSemaphoreGive(dataMutex);
            }
            Serial.printf("Sensör Okundu: %.1f°C\n", t);
        }
        
        vTaskDelay(pdMS_TO_TICKS(SENSOR_READ_DELAY_MS));
    }
}

// ==========================================
// GÖREV 2: Telegram Bot Yönetimi (Core 0)
// ==========================================
void vTelegramTask(void *pvParameters) {
    unsigned long lastAlarmTime = 0;
    const unsigned long ALARM_INTERVAL = 10000; // Eşik geçilirse 10 saniyede bir alarm at
    SensorData localData;

    while (true) {
        xEventGroupWaitBits(wifiEventGroup, WIFI_CONNECTED_BIT, pdFALSE, pdTRUE, portMAX_DELAY);

        // 1. TELEGRAM'DAN GELEN MESAJLARI KONTROL ET (Polling)
        // Eğer okunmamış mesaj varsa, handleNewMessages fonksiyonuna gönder
        int numNewMessages = bot.getUpdates(bot.last_message_received + 1);
        while (numNewMessages) {
            handleNewMessages(numNewMessages);
            numNewMessages = bot.getUpdates(bot.last_message_received + 1);
        }

        // 2. GÜNCEL SENSÖR VERİSİNİ MUTEX İLE KOPYALA
        if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
            localData = currentData; 
            xSemaphoreGive(dataMutex);
        }

        // 3. SÜREKLİ ALARM MANTIĞI
        if (localData.isCritical) {
            // Son alarmın üzerinden ALARM_INTERVAL (10 sn) geçtiyse tekrar mesaj at
            if (millis() - lastAlarmTime > ALARM_INTERVAL) {
                String msg = "🚨 *SÜREKLİ UYARI* 🚨\nSıcaklık düşürülemiyor: " + String(localData.temperature, 1) + " °C";
                Serial.println("Sürekli alarm tetiklendi!");
                bot.sendMessage(CHAT_ID, msg, "Markdown");
                lastAlarmTime = millis(); // Sayacı sıfırla
            }
        } else {
            // Sıcaklık normale dönerse sayacı sıfırlayalım ki tekrar ısındığında anında mesaj atsın
            lastAlarmTime = 0;
        }

        // Telegram sunucularını yormamak (Banlanmamak) için 2 saniye uyu
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}

// ==========================================
// GELEN MESAJLARI İŞLEME YÖNETİCİSİ
// ==========================================
void handleNewMessages(int numNewMessages) {
    Serial.println("Telegram'dan yeni mesaj geldi!");

    for (int i = 0; i < numNewMessages; i++) {
        String chat_id = bot.messages[i].chat_id;
        String text = bot.messages[i].text;
        
        // Gelen metni küçük harfe çevir (Kullanıcı Rapor, RAPOR veya rapor yazabilir)
        text.toLowerCase();

        // Eğer kullanıcı sadece bizim yetkilendirdiğimiz CHAT_ID ise cevap ver (Güvenlik)
        if (chat_id == CHAT_ID) {
            
            if (text == "/start") {
                bot.sendMessage(chat_id, "Sera Takip Botu Aktif! Anlık verileri görmek için *rapor* yazın.", "Markdown");
            } 
            else if (text == "rapor" || text == "/rapor" || text == "durum raporu") {
                
                // Kullanıcı rapor istedi, Mutex ile o anki en güncel veriyi çek
                SensorData snap;
                if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
                    snap = currentData;
                    xSemaphoreGive(dataMutex);
                }

                String msg = "📊 *Anlık Sistem Raporu*\n\n";
                msg += "🌡️ Sıcaklık: " + String(snap.temperature, 1) + " °C\n";
                msg += "💧 Nem: %" + String(snap.humidity, 1) + "\n";
                
                if (snap.isCritical) {
                    msg += "\n⚠️ *DURUM KRİTİK!* Eşik değer aşıldı.";
                } else {
                    msg += "\n✅ Sistem normal çalışıyor.";
                }

                bot.sendMessage(chat_id, msg, "Markdown");
            } 
            else {
                bot.sendMessage(chat_id, "Anlaşılmadı. Sadece *rapor* komutunu tanıyorum.", "Markdown");
            }
        }
    }
}