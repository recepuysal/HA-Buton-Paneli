# HA Buton Paneli

[![Platform](https://img.shields.io/badge/platform-ESP8266-1a1a2e)](https://www.espressif.com/en/products/socs/esp8266)
[![Framework](https://img.shields.io/badge/framework-Arduino-00979D)](https://www.arduino.cc/)
[![Board](https://img.shields.io/badge/board-Wemos%20D1%20Mini-2b5ea7)](https://www.wemos.cc/)
[![MQTT](https://img.shields.io/badge/protocol-MQTT-660066)](https://mqtt.org/)
[![Home Assistant](https://img.shields.io/badge/Home%20Assistant-MQTT%20Discovery-41BDF5)](https://www.home-assistant.io/)
[![License: MIT](https://img.shields.io/badge/license-MIT-brightgreen)](LICENSE)

Wemos D1 Mini (ESP8266) tabanlı, 4 fiziksel butonu **MQTT üzerinden Home Assistant'a otomatik tanıtan** basit bir buton paneli. Butona basıldığında Home Assistant'ta bir "buton basıldı" olayı (event) tetiklenir ve bu olay otomasyonlarda kullanılabilir (ışık açma/kapatma, sahne çalıştırma, herhangi bir HA aksiyonu vb.).

Cihaz herhangi bir ek yapılandırma gerektirmeden, açılır açılmaz Home Assistant'ta **"Buton Paneli"** adında bir cihaz ve altında 4 adet buton varlığı (entity) olarak belirir (MQTT Discovery).

![Çalışma mantığı](assets/architecture-diagram.svg)

## Özellikler

- 4 bağımsız buton girişi, dahili pull-up dirençleri ile (harici direnç gerekmez)
- Yazılımsal debounce (buton titremesi filtreleme)
- Home Assistant MQTT Discovery ile otomatik cihaz/entity oluşturma
- Bağlantı koptuğunda otomatik WiFi ve MQTT yeniden bağlanma
- MQTT Last Will and Testament (LWT) ile çevrimiçi/çevrimdışı durumu Home Assistant'a bildirme
- Seri port üzerinden ayrıntılı bağlantı/durum logları

## Donanım

- Wemos D1 Mini (ESP8266)
- 4 adet anlık buton (push button / momentary switch)
- Jumper kablolar

### Bağlantı Şeması

Her butonun bir ucu ilgili pine, diğer ucu **GND**'ye bağlanır. Dahili pull-up dirençleri yazılım tarafından etkinleştirildiği için harici direnç kullanmanıza gerek yoktur.

![Bağlantı şeması](assets/wiring-diagram.svg)

| Buton | Wemos Pini | GPIO |
|---|---|---|
| Buton 1 | D1 | GPIO5 |
| Buton 2 | D2 | GPIO4 |
| Buton 3 | D5 | GPIO14 |
| Buton 4 | D6 | GPIO12 |

> D3, D4, D8 ve D0 pinleri kasıtlı olarak kullanılmadı; bu pinler ESP8266'nın boot (açılış) davranışını etkileyebiliyor ve buton olarak kullanıldığında cihazın flash moduna takılması gibi sorunlara yol açabiliyor.

## Yazılım Gereksinimleri

- [PlatformIO](https://platformio.org/) (VS Code eklentisi veya CLI)
- Çalışan bir Home Assistant kurulumu
- Home Assistant'ta **Mosquitto broker** eklentisi (MQTT broker) kurulu ve çalışır durumda

## Kurulum

### 1. Depoyu klonlayın

```sh
git clone https://github.com/recepuysal/HA-Buton-Paneli.git
cd HA-Buton-Paneli
```

### 2. Kendi bilgilerinizi girin

WiFi ve MQTT bilgileri güvenlik nedeniyle depoya dahil edilmemiştir (bkz. [Güvenlik Notu](#güvenlik-notu)). Örnek dosyayı kopyalayıp kendi bilgilerinizi girin:

```sh
copy include\secrets.h.example include\secrets.h
```

`include/secrets.h` dosyasını açıp aşağıdaki alanları doldurun:

```cpp
#define WIFI_SSID "WIFI_AGINIZIN_ADI"
#define WIFI_PASSWORD "WIFI_SIFRENIZ"

#define MQTT_SERVER "192.168.1.10"   // Home Assistant / MQTT broker IP adresi
#define MQTT_PORT 1883
#define MQTT_USER "mqtt_kullanici_adi"
#define MQTT_PASSWORD "mqtt_sifresi"
```

> ESP8266 sadece **2.4 GHz** WiFi ağlarına bağlanabilir, 5 GHz ağları göremez.

### 3. Derleyin ve yükleyin

```sh
pio run                     # sadece derle
pio run --target upload     # derle ve Wemos'a yukle
pio device monitor          # seri port loglarini izle (115200 baud)
```

## Home Assistant Kurulumu

### 1. MQTT entegrasyonunu ekleyin

Home Assistant'ta Mosquitto broker eklentisi zaten kuruluysa:

1. **Ayarlar → Cihazlar ve Servisler → Entegrasyon Ekle** → "MQTT" arayın.
2. "Mosquitto broker eklentisi bulundu" kartı çıkarsa **Onayla**'ya tıklayın.
3. Manuel form çıkarsa: Broker adresi, port (`1883`), kullanıcı adı ve şifre olarak `secrets.h` dosyasına girdiğiniz bilgileri kullanın.

> Not: MQTT entegrasyonu içindeki **"Cihaz Ekle" (manuel MQTT cihazı)** formuna hiç ihtiyacınız yok. O form, discovery desteklemeyen cihazlar içindir. Bu proje kendini otomatik tanıttığı için o adımı atlayabilirsiniz.

### 2. Cihazın otomatik belirmesini bekleyin

Wemos açılıp WiFi ve MQTT'ye bağlandığında, **Ayarlar → Cihazlar ve Servisler → MQTT** sayfasında otomatik olarak **"Buton Paneli"** adında bir cihaz ve altında **Buton 1, Buton 2, Buton 3, Buton 4** adında 4 entity belirir. İsimlerini buradan istediğiniz gibi değiştirebilirsiniz.

### 3. Otomasyon oluşturun

**Ayarlar → Otomasyonlar → Otomasyon Oluştur → Yeni Otomasyon**:

- **Tetikleyici**: "Cihaz" seçin → cihaz olarak "Buton Paneli"yi, tetikleyici olarak istediğiniz butonu ("Buton 1 basıldı" vb.) seçin.
- **Eylem**: Işık açma/kapatma, sahne çalıştırma veya istediğiniz herhangi bir Home Assistant aksiyonunu ekleyin.

## Nasıl Çalışır (Teknik Detaylar)

### MQTT konu (topic) yapısı

| Amaç | Konu | Retained |
|---|---|---|
| Cihaz çevrimiçi/çevrimdışı durumu | `buton_paneli_01/status` | Evet |
| Discovery yapılandırması (her buton için) | `homeassistant/event/buton_paneli_01/buton_N/config` | Evet |
| Buton basma olayı | `buton_paneli_01/buton_N/event` | Hayır |

Buton basma olayı payload'u: `{"event_type":"pressed"}`

### Bağlantı yönetimi

- WiFi bağlantısı koparsa cihaz otomatik olarak yeniden dener; bir bağlantı denemesi en fazla 15 saniye sürer, süre dolarsa yeniden başlatılır (bu, henüz tamamlanmamış bir bağlantıyı erken kesmeyi önler).
- MQTT bağlantısı koparsa 5 saniyede bir yeniden denenir.
- MQTT LWT (Last Will) mesajı sayesinde cihaz beklenmedik şekilde kapanır/koparsa Home Assistant bunu "çevrimdışı" olarak görür.

### Debounce

Her buton için "steady state" tabanlı bir debounce algoritması kullanılır: pin okuması 50ms boyunca kararlı kaldığında durum değişikliği kabul edilir, kısa süreli titremeler (kontak sıçraması) yok sayılır.

## Sorun Giderme

**Seri monitörde sürekli "WiFi baglaniliyor" görüyorum, hiç bağlanmıyor:**
- `include/secrets.h` içindeki SSID ve şifrenin doğru olduğundan emin olun (büyük/küçük harf ve özel karakterlere dikkat).
- WiFi ağınızın 2.4 GHz olduğundan emin olun (ESP8266 5 GHz göremez).
- Sinyal gücünü kontrol edin, cihazı router'a yakın tutup tekrar deneyin.
- `pio device monitor` çıktısında "SSID_BULUNAMADI" görüyorsanız ağ adı yanlış ya da sinyal yok demektir; "BAGLANTI_HATASI" görüyorsanız şifre yanlıştır.

**WiFi bağlandı ama MQTT bağlanmıyor ("MQTT baglanti hatasi, rc=..."):**
- `rc=5`: kullanıcı adı/şifre yanlış.
- `rc=-2`: broker adresine ulaşılamıyor (IP adresini ve Mosquitto eklentisinin çalıştığını kontrol edin).
- MQTT kullanıcı adı/şifresinin Home Assistant'ta (Mosquitto eklentisi yapılandırması veya Ayarlar → Kişiler) tanımlı olduğundan emin olun.

**Cihaz MQTT'ye bağlandı ama Home Assistant'ta görünmüyor:**
- Home Assistant'taki MQTT entegrasyonu ayarlarında **"Enable discovery"** seçeneğinin açık olduğundan emin olun.
- Ayarlar → Cihazlar ve Servisler → MQTT sayfasını yenileyin, birkaç saniye bekleyin.

## Güvenlik Notu

`include/secrets.h` dosyası `.gitignore` ile bu depoya dahil edilmemiştir; WiFi şifreniz ve MQTT kimlik bilgileriniz asla GitHub'a yüklenmez. Sadece `include/secrets.h.example` şablon dosyası depoda bulunur.

## Lisans

Bu proje [MIT Lisansı](LICENSE) ile lisanslanmıştır.
