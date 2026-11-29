# Motorlu Kamera Slider – Bluetooth (HM-10) sürümü

[English](README.md)

JJrobots Camera Slider (DEVIA M0 kartı) için Bluetooth (BLE) kontrolü:

| Klasör | İçerik |
|---|---|
| `firmware/CameraSlider_v7_BLE/` | Güncellenmiş Arduino kodu (v1.20-BLE) |
| `app/` | iOS + Android uygulaması (Expo / React Native, `react-native-ble-plx`) |
| `original-firmware/` | JJrobots'un orijinal v1.10 kodu (dokunulmadı, karşılaştırma için) |
| `docs/hardware.md` | DEVIA kartı: şema (arşivden PDF), pin haritası, kartın yerine ne kullanılabilir, mekanik notlar |

Wi-Fi kontrolü de çalışmaya devam eder: firmware her iki kanaldan da aynı komutları dinler.

## 1. Kablolama (HM-10 → DEVIA kartı)

HM-10, kartın boştaki **SERVO1 / SERVO2** pinlerine ikinci bir donanım UART'ı (SERCOM2) olarak bağlanır.

| HM-10 | DEVIA kartı | SAMD21 |
|---|---|---|
| VCC | Servo başlığındaki 5 V (veya 3.3 V) | – |
| GND | GND | – |
| TXD | **D3** (SERVO1) | PA09, SERCOM2 PAD1 (RX) |
| RXD | **D4** (SERVO2) | PA08, SERCOM2 PAD0 (TX) |

- SAMD21 3.3 V mantıkla çalışır, HM-10 da öyle. Seviye dönüştürücüye gerek yoktur.
- Çoğu HM-10 / AT-09 / BT05 kartında regülatör vardır, VCC'ye 5 V verilebilir. Çıplak modüllere (regülatörsüz) **sadece 3.3 V** verin.
- Baud hızı fabrika ayarı olan **9600**'dür (`BLE_BAUD`, `Configuration.h`).

## 2. Firmware

Arduino IDE → kart: **Arduino/Genuino Zero (Native USB Port)** ("Arduino SAMD Boards" paketi). `firmware/CameraSlider_v7_BLE/CameraSlider_v7_BLE.ino` dosyasını açıp yükleyin.

Orijinale göre değişenler:

- **Bluetooth:** HM-10 için `BLESerial` (SERCOM2, D3/D4) eklendi. Wi-Fi ve BLE aynı 20 baytlık protokolü kullanır.
- **Wi-Fi isteğe bağlı:** sadece Bluetooth kullanacaksanız `Configuration.h` içinde `WIFI_ENABLED 0` yapın. Açılışta ESP8266 kurulumu atlanır (birkaç saniye daha hızlı açılır; çalışan bir ESP8266 yoksa yaklaşık 40 sn beklemekten kurtulursunuz) ve Wi-Fi portu dinlenmez.
- **Durum bilgisi:** slider BLE üzerinden `S,<durum>,<konum mm>,<açı 0.1°>,<geri sayım sn>,<ray mm>` satırı gönderir. Hareket sırasında 5 Hz, dururken 1 Hz.
- **600 mm sınırı:** `ROBOT_MAX_X 600`. Uygulamadan gelen ray uzunluğu 10–600 mm arasına kırpılır. Varsayılan `SliderSize` 600 yapıldı.
- **Pan redüksiyonu 80/16 = 5:1:** `Y_AXIS_STEPS_PER_UNIT` 32 → **44.44** adım/derece. Eski değer kamerayı olması gerekenden %28 az döndürüyordu.
- **Gecikmeli başlatma artık kodu bloklamıyor:** orijinaldeki 16 saniyelik `delay()` döngüsü kaldırıldı. Geri sayım sırasında **STOP** çalışır ve geri sayımı iptal eder.
- **Hız değiştirme (J5CS) durumu değiştirmiyor:** orijinalde slider dururken hız değiştirilirse sonraki "Start" komutu reddediliyordu.
- **Reddedilen komutlar** (örneğin hareket halindeyken "Start") artık durumu bozmuyor.
- Küçük hatalar: `ESPsendCommand` artık bir değer döndürüyor, `setMotorM1Speed` içinde TC3 yerine TC5 senkronu bekleniyor.

### Kalibrasyon (önemli)

`X_AXIS_STEPS_PER_UNIT = 43.5` orijinal JJrobots değeridir. 600 mm'lik rayınızda doğruluğunu ölçün:

1. Uygulamada ray uzunluğunu **100 mm** yapın, takibi kapatın, arabayı motor ucuna koyup **Start**'a basın.
2. Arabanın gerçekte gittiği mesafeyi ölçün (ör. 92 mm).
3. Yeni değer = `43.5 × 100 / ölçülen`. `Configuration.h` ve `app/src/protocol.ts` (`X_STEPS_PER_MM`) dosyalarında güncelleyin.

Limit switch olmadığı için **Start** (baştan başlat) komutu arabanın o anda motor ucunda (0 noktasında) olduğunu varsayar.

## 3. Mobil uygulama

BLE native bir modül olduğu için **Expo Go'da çalışmaz**. Bir *development build* gerekir. Simülatörlerde Bluetooth olmadığından testi gerçek telefonda yapın.

```bash
cd app
npm install
```

**iPhone** (Mac + Xcode + Apple ID gerekir; telefon USB ile bağlı olmalı):

```bash
npx expo run:ios --device
```

**Android** (Android Studio / SDK gerekir; USB hata ayıklama açık olmalı):

```bash
npx expo run:android --device
```

Bilgisayarda Xcode / Android Studio yoksa EAS ile bulutta derleyebilirsiniz:

```bash
npx eas-cli@latest build --profile development --platform all
```

`app.json` içindeki `com.cameraslider.ble` paket adını kendi adınızla değiştirin (App Store / Play Store için zorunlu).

### Kullanım

1. Slider'ı açın. Uygulamanın arayüzü İngilizcedir. Uygulamada **Find slider** → HM-10'u (genelde `HMSoft`, `BT05`, `MLT-BT05`) seçin. Son bağlanılan cihaza bir sonraki açılışta otomatik bağlanılır.
2. **Rail length** (ray uzunluğu): arabanın gidip geleceği mesafe (≤ 600 mm).
3. **Object tracking** (nesne takibi) açıksa:
   - *Object distance from rail*: nesneden raya dik çizginin uzunluğu.
   - *Object position along rail*: başlangıç noktasından (motor ucu) bu dik çizginin raya değdiği noktaya olan mesafe.
   - Başlatmadan önce kamerayı nesneye çevirin.
4. **Speed** 0–100 arasıdır (üstel ölçek, ≈ 0.02–57 mm/sn). Hareket sırasında anında değişir.
5. **Start** = baştan, **Continue** = bulunduğu yerden, **Delayed** = 15 sn geri sayımla. **STOP** her zaman çalışır.

## Protokol

Uygulama → slider (20 bayt, int32 big-endian):

| Bayt | Alan |
|---|---|
| 0–3 | `J0CS` dur · `J1CS` başlat · `J2CS` devam · `J3CS` gecikmeli başlat · `J4CS` gecikmeli devam · `J5CS` hız |
| 4–7 | ray uzunluğu (mm) |
| 8–11 | nesnenin raya uzaklığı (mm), 0 = takip yok |
| 12–15 | nesne konumu (mm) |
| 16–19 | hız 0–100 |

BLE: servis `FFE0`, karakteristik `FFE1` (write without response + notify).

Slider → uygulama: `S,<durum>,<konum mm>,<açı ×10>,<geri sayım sn>,<ray mm>\n`. Durum: 0 durdu, 1 hareket, 2 yavaşlıyor, 3 geri sayım.

## Lisans ve teşekkür

Orijinal Camera Slider projesi ve firmware'i [JJrobots](https://www.instructables.com/MOTORIZED-CAMERA-SLIDER-With-TRACKING-SYSTEM-3D-Pr/)'a (Jose Julio ve Juan Pedro) aittir ve GPL v2 ile yayımlanmıştır. Bu depo da GPL v2 lisanslıdır (bkz. `LICENSE`). Bu proje JJrobots ile bağlantılı değildir; firma ve resmi uygulama artık erişilebilir olmadığı için topluluk tarafından sürdürülen bir devamdır.
