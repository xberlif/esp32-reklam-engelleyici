# ESP32 reklam engelleyici

[![Derle ve sına](https://github.com/xberlif/esp32-reklam-engelleyici/actions/workflows/derle.yml/badge.svg)](https://github.com/xberlif/esp32-reklam-engelleyici/actions/workflows/derle.yml)

Evdeki bütün telefon, bilgisayar ve televizyonlarda reklam ve izleme adreslerini engelleyen küçük bir cihaz. Tek parça bir ESP32 kart ve bir USB şarj aleti yeter; lehim, bilgisayarda liste hazırlama ve kod değiştirme yok.

**[Tarayıcıdan kur](https://xberlif.github.io/esp32-reklam-engelleyici/)** (bilgisayarda Chrome ya da Edge ile)

<img src="gorsel/panel.png" width="300" alt="Panel: engelleme oranı, son sorgular ve izin ver düğmesi"> <img src="gorsel/kurulum.png" width="300" alt="Telefondan kurulum ekranı">

> **Durum:** Kod üç kart için derlendi, engelleme çekirdeği bilgisayarda gerçek listeler ve gerçek DNS sorularıyla sınandı. **Gerçek kartta henüz denenmedi.** Denerseniz sonucu [Issues](https://github.com/xberlif/esp32-reklam-engelleyici/issues) bölümüne yazın.

## Nasıl çalışır?

Bir site açılırken telefonunuz önce "bu adres nerede?" diye sorar (DNS). Cihaz bu soruları dinler:

- Adres reklam listesindeyse "burada bir şey yok" der, reklam hiç inmez.
- Değilse soruyu gerçek DNS sunucusuna iletir ve cevabı hatırlar.

## Neler yapar?

- Telefondan kurulur, ayarların hepsi Türkçe panelden yapılır.
- Engel listesini kendisi indirir ve haftada bir yeniler. Yarıda kalan ya da bozuk liste eskisinin yerine geçmez.
- Bozulan siteye panelden tek dokunuşla izin verilir.
- Engelleme 5 ya da 30 dakika duraklatılabilir.
- Bir soru beklerken diğerleri beklemez; birinci DNS cevap vermezse yedeğe geçer.
- Modem kapanıp açılınca ağa kendisi döner.
- Panel parolalıdır; parolayı kurulumda siz belirlersiniz, hazır parola yoktur.
- Yazılım, panelden kablosuz güncellenir.

## Neyi engelleyemez?

- **YouTube, Instagram ve benzeri uygulama içi reklamlar.** Reklam, videoyla aynı adresten gelir.
- Kendi şifreli DNS'ini kullanan uygulamalar ve VPN'ler.
- Sayfada boş kalan reklam çerçeveleri görünebilir.

## Hangi kart?

| Kart | Not |
|---|---|
| **ESP32-C3** | Önerilen. Küçük ve ucuz, USB girişi üstünde. [ESP32-C3 Mini](https://shop.konumcum.com/urun/esp32-c3-mini-wifi-bluetooth-board-3727) |
| ESP32 (WROOM-32) | Elinizde varsa olur. [ESP32 geliştirme kartı](https://shop.konumcum.com/urun/esp32-esp-wroom-32d-wifi-bt-4-2721) |
| ESP32-S3 | Olur, bu iş için fazla güçlüdür |

Flash belleği en az 4 MB olmalı. Hepsi yalnızca 2,4 GHz Wi-Fi kullanır.

## Kurulum

### 1. Programı karta yükleyin

**Kolay yol:** Kartı USB ile bilgisayara takın, Chrome ya da Edge ile [kurulum sayfasını](https://xberlif.github.io/esp32-reklam-engelleyici/) açıp **Kur** düğmesine basın.

**Arduino IDE ile:**

1. Kart Yöneticisi'nden **esp32** paketini kurun (4.0.0 ya da üstü).
2. `reklam-engelleyici/reklam-engelleyici.ino` dosyasını açın, kartınızı seçin.
3. **Tools > Partition Scheme > Minimal SPIFFS** seçin. ESP32-C3'te **USB CDC On Boot: Enabled** yapın.
4. Yükleyin. Ek kütüphane gerekmez.

### 2. Telefondan ayarlayın

1. Telefonda **Reklam-Engelleyici** adlı Wi-Fi ağına bağlanın. Kurulum ekranı açılmazsa tarayıcıya `192.168.4.1` yazın.
2. Ev ağınızı seçin, şifresini ve yeni bir panel parolası girin, kullanım sayımı sorusunu cevaplayın.
3. Telefonu ev ağınıza geri alın ve **http://reklam.local** adresini açın. Açılmazsa modemin cihaz listesinde `reklam-engelleyici` adını bulup IP adresini yazın.

> Kurulum ağı şifresizdir. Kurulumu bitirene kadar kısa süre açık kalır.

### 3. Evdeki cihazları yönlendirin

1. Panelde **Bu IP adresini sabitle**'ye basın ya da modemden bu cihaza sabit IP verin.
2. Modemin **DHCP / LAN** ayarında **birinci DNS** alanına bu IP'yi yazın. İkinci DNS'i boş bırakın ya da aynı IP'yi yazın; oraya başka DNS yazarsanız reklamlar o yoldan geçer.
3. Cihazların Wi-Fi'ını kapatıp açın.

Modeminiz DNS değiştirmeye izin vermiyorsa IP'yi her cihazın Wi-Fi ayarında DNS alanına elle yazın.

> **Cihaz fişten çekilirse** onu kullanan cihazlarda internet açılmaz. Kaldıracaksanız önce modemdeki DNS ayarını eski haline getirin.

## Sorun çözme

| Belirti | Çözüm |
|---|---|
| Bir site ya da uygulama bozuldu | Panelde **Son sorgular**'da kırmızı adresi bulun, **İzin ver**'e basın |
| Reklamlar gelmeye devam ediyor | Panelde o cihazın IP'si görünüyor mu? Görünmüyorsa cihaz başka DNS kullanıyordur. Modemde IPv6 DNS varsa kapatın, telefonda "Özel DNS"i kapatın |
| Kurulum ağı yeniden çıktı | Wi-Fi şifresi yanlış girilmiştir |
| Kart modemi görmüyor | Ağınız yalnızca 5 GHz olabilir. Kartı modeme yaklaştırın, antenini metalden uzak tutun |
| Parolayı unuttum | Kart çalışırken **BOOT** düğmesini 5 saniye basılı tutun, her şey silinir ve kurulum baştan başlar |

## Gizlilik

- Sorgular yalnızca cihazın belleğinde tutulur, son 60 tanesi görünür ve elektrik kesilince silinir.
- Engellenmeyen sorular, seçtiğiniz DNS sağlayıcısına gider (başta Quad9, yedeği Cloudflare). Bu bağlantı şifresizdir.
- Cihaz ayrıca listeyi indirmek ve saati öğrenmek için internete bağlanır.

### Kullanım sayımı

Bu projeyi sürdürebilmemiz için kaç kişinin kullandığını bilmemiz gerekiyor. Bu yüzden kurulumda izninizi soruyoruz; hazır seçili bir cevap yoktur.

- **Evet derseniz** günde bir kez yalnızca şu gönderilir: rastgele bir numara, yazılım sürümü, kart türü.
- **Girdiğiniz siteler, Wi-Fi bilgileriniz ve cihazlarınız asla gönderilmez.** İnternet bağlantısı gereği sunucumuz IP adresinizi görür ama sayım kaydına yazmaz.
- **Hayır derseniz** hiçbir şey gönderilmez ve cihaz aynı şekilde çalışır.
- Panelden istediğiniz zaman çıkabilirsiniz; sunucudaki kaydınız da silinir.

Gönderen kod `sayimYolla` işlevidir, [buradan](reklam-engelleyici/reklam-engelleyici.ino) okuyabilirsiniz.

## Geliştirmek isteyenlere

| Dosya | İçindeki |
|---|---|
| `reklam-engelleyici/cekirdek.h` | Liste, DNS ve önbellek. Arduino'ya bağlı değildir |
| `reklam-engelleyici/reklam-engelleyici.ino` | Wi-Fi, flash, panel ve güncelleme |
| `reklam-engelleyici/panel.h` | Sayfalar |
| `sinama/` | Kartsız sınamalar, bilgisayarda çalışan DNS sunucusu ve panel taklidi |

Kartsız denemek için:

```bash
cd sinama && g++ -std=gnu++17 -O2 -o sina sina.cpp && ./sina
```

Alan adları metin olarak değil 38 bitlik özet olarak saklanır. 101.108 adreslik liste flash'ta yaklaşık 370 KB tutar, ek bellek istemez. Sınamada 5 milyon rastgele addan 2 tanesi yanlışlıkla eşleşti. En çok yaklaşık 184 bin adres sığar.

Sınırlar: yalnızca UDP ve IPv4 üzerinden dinler, DNS'in TCP yolu yoktur.

## Teşekkür

Listeleri hazırlayanlar: [HaGeZi](https://github.com/hagezi/dns-blocklists), [OISD](https://oisd.nl), [StevenBlack](https://github.com/StevenBlack/hosts). Listeler bu depoda dağıtılmaz, cihaz onları kaynağından indirir.

Adresleri özet olarak flash'ta tutma fikri [esp32-c3-adblock](https://github.com/M-Abozaid/esp32-c3-adblock) projesinden esinlendi. Buradaki kod sıfırdan yazıldı.
