# 🌡️ ESP32 + DHT22 Telegram Sera Takip Botu

ESP32 üzerinde **FreeRTOS** ile çift çekirdekli çalışan, DHT22 sensöründen sıcaklık/nem okuyan ve **Telegram** üzerinden anlık rapor + kritik sıcaklık alarmı gönderen IoT projesi. [Wokwi](https://wokwi.com/) simülatörü ile donanım olmadan da test edilebilir.

## ✨ Özellikler

- **Çift çekirdek mimarisi (FreeRTOS):**
  - **Core 1 – SensorTask:** DHT22'den periyodik sıcaklık ve nem okuma
  - **Core 0 – TelegramTask:** Telegram mesajlarını dinleme (polling) ve alarm gönderimi
- **Mutex (Semaphore) koruması:** İki çekirdeğin paylaşılan sensör verisine güvenli erişimi
- **Event Group ile Wi-Fi senkronizasyonu:** Bağlantı kopunca otomatik yeniden bağlanma, Telegram görevi bağlantı kurulana kadar bekler
- **Sürekli alarm mantığı:** Sıcaklık eşik değeri (`30.0 °C`) aşıldığında 10 saniyede bir Telegram uyarısı; normale dönünce sayaç sıfırlanır
- **Yetkilendirme:** Bot yalnızca tanımlı `CHAT_ID`'den gelen komutlara cevap verir

## 🤖 Telegram Komutları

| Komut | Açıklama |
|---|---|
| `/start` | Botu başlatır, karşılama mesajı gönderir |
| `rapor` / `/rapor` | Anlık sıcaklık, nem ve sistem durumu raporu |

## 🔌 Donanım

| Bileşen | Bağlantı |
|---|---|
| ESP32 DevKit | — |
| DHT22 (data) | GPIO 4 |

## 🚀 Kurulum

### 1. Projeyi klonlayın

```bash
git clone https://github.com/MehmetCil04/esp32-dht22-telegram-bot.git
cd esp32-dht22-telegram-bot
```

### 2. Yapılandırma dosyasını oluşturun

`include/config.h.example` dosyasını `include/config.h` olarak kopyalayıp kendi bilgilerinizi girin:

```c
#define WIFI_SSID   "WIFI_AGINIZIN_ADI"   // Wokwi için: "Wokwi-GUEST"
#define WIFI_PASS   "WIFI_SIFRENIZ"        // Wokwi için: ""
#define BOT_TOKEN   "BURAYA_BOT_TOKEN"     // @BotFather'dan alın
#define CHAT_ID     "BURAYA_CHAT_ID"       // @userinfobot'tan alın
```

> ⚠️ `config.h` dosyası `.gitignore` içindedir; token'ınız asla depoya gönderilmez.

### 3. Derleyin ve yükleyin

[PlatformIO](https://platformio.org/) (VS Code eklentisi) ile:

```bash
pio run                  # Derle
pio run -t upload        # Gerçek ESP32'ye yükle
pio device monitor       # Seri portu izle (115200 baud)
```

### 4. (Opsiyonel) Wokwi ile simülasyon

Projede [wokwi.toml](wokwi.toml) ve [diagram.json](diagram.json) hazırdır. VS Code'a [Wokwi Simulator](https://marketplace.visualstudio.com/items?itemName=Wokwi.wokwi-vscode) eklentisini kurun, projeyi derleyin ve simülasyonu başlatın. Wi-Fi için `Wokwi-GUEST` ağı kullanılır.

## 📚 Kullanılan Kütüphaneler

- [DHT sensor library](https://github.com/adafruit/DHT-sensor-library) (Adafruit)
- [Adafruit Unified Sensor](https://github.com/adafruit/Adafruit_Sensor)
- [UniversalTelegramBot](https://github.com/witnessmenow/Universal-Arduino-Telegram-Bot)
- [ArduinoJson](https://arduinojson.org/)

Bağımlılıklar `platformio.ini` üzerinden otomatik yüklenir.

## 📁 Proje Yapısı

```
├── include/
│   ├── config.h.example   # Yapılandırma şablonu (config.h olarak kopyalayın)
├── src/
│   └── main.cpp           # FreeRTOS görevleri ve bot mantığı
├── diagram.json           # Wokwi devre şeması
├── wokwi.toml             # Wokwi simülatör ayarları
└── platformio.ini         # PlatformIO yapılandırması
```

## 📄 Lisans

MIT
