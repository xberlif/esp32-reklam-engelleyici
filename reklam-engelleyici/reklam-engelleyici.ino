// ESP32 reklam engelleyici: evdeki DNS sorularını dinler, reklam adreslerini cevapsız bırakır.
// Kart: ESP32-C3, ESP32 ya da ESP32-S3 (4 MB). Kurulum ve ayarlar telefondan yapılır, kodda değişiklik gerekmez.
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <PBKDF2_HMACBuilder.h>
#include <Preferences.h>
#include <SHA2Builder.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <lwip/sockets.h>
#include <time.h>
#include "cekirdek.h"
#include "panel.h"

#define SURUM "1.0.0"
const char* SAYAC = "https://shop.konumcum.com/cihaz-sayaci";      // yalnızca izin verilirse kullanılır
const char* LISTE = "https://raw.githubusercontent.com/hagezi/dns-blocklists/main/wildcard/light-onlydomains.txt";
const uint32_t HAFTA = 7 * 86400;

Preferences bellek;
WebServer web(80);
DNSServer kapiDns;
SemaphoreHandle_t kilit;                       // çekirdek, sayaçlar ve kurallar
struct Kilit { Kilit() { xSemaphoreTake(kilit, portMAX_DELAY); } ~Kilit() { xSemaphoreGive(kilit); } };

bool kurulumda = false;
volatile bool yenidenBaslat = false;
String agAdi, agSifre, listeAdresi, sayimKimligi;
int sayimIzni = -1;                            // -1: sorulmadı, 0: hayır, 1: evet
IPAddress dnsler[2];
uint32_t duraklama = 0;                        // millis; 0 değilse engelleme bu ana kadar kapalı
uint32_t duraklamaBasi = 0;

// ------------------------------------------------------------------ flash
struct Bolum : Alan {
  const esp_partition_t* p = nullptr;
  uint32_t boy() override { return p->size; }
  bool sil(uint32_t y, uint32_t n) override { return esp_partition_erase_range(p, y, n) == ESP_OK; }
  bool yaz(uint32_t y, const void* v, uint32_t n) override { return esp_partition_write(p, y, v, n) == ESP_OK; }
  bool oku(uint32_t y, void* v, uint32_t n) override { return esp_partition_read(p, y, v, n) == ESP_OK; }
};
Bolum yuva[2];
const uint8_t* esli[2] = {nullptr, nullptr};
Liste liste;
int etkinYuva = -1;
uint32_t listeSira = 0, listeTarih = 0;

void listeleriAc() {
  for (int i = 0; i < 2; i++) {
    yuva[i].p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, (esp_partition_subtype_t)0x40, i ? "liste1" : "liste0");
    esp_partition_mmap_handle_t h;
    const void* v;
    if (!yuva[i].p || esp_partition_mmap(yuva[i].p, 0, yuva[i].p->size, ESP_PARTITION_MMAP_DATA, &v, &h) != ESP_OK) continue;
    esli[i] = (const uint8_t*)v;
    ListeBasligi b;
    memcpy(&b, v, sizeof b);
    Liste l;
    if (l.ac(esli[i], yuva[i].p->size) && (etkinYuva < 0 || b.sira > listeSira)) { liste = l; etkinYuva = i; listeSira = b.sira; listeTarih = b.tarih; }
  }
}

// ------------------------------------------------------------------ kullanıcı kuralları
struct Kural { String ad; uint64_t ozet; bool izin; };
std::vector<Kural> kurallar;
const size_t KURAL_EN_COK = 80;

void kuralEkle(const String& ad, bool izin) {
  uint64_t o = adOzeti(ad.c_str(), ad.length());
  for (auto& k : kurallar) if (k.ad == ad) { k.izin = izin; return; }
  kurallar.push_back({ad, o, izin});
}
void kurallariYaz() {
  String s;
  for (auto& k : kurallar) s += (k.izin ? "+" : "-") + k.ad + "\n";
  bellek.putString("kurallar", s);
}
void kurallariOku() {
  String s = bellek.getString("kurallar", "");
  for (int i = 0, j; (j = s.indexOf('\n', i)) > 0; i = j + 1) kuralEkle(s.substring(i + 1, j), s[i] == '+');
}

// ------------------------------------------------------------------ sayaçlar
struct Sorgu { char ad[72]; uint32_t ip, zaman; uint16_t tur; Sonuc r; };
struct Cihaz { uint32_t ip = 0, sorgu = 0, engel = 0, son = 0; };
const int SORGU_YERI = 60, CIHAZ_YERI = 32;
Sorgu sorgular[SORGU_YERI];
Cihaz cihazlar[CIHAZ_YERI];
uint32_t sorguNo = 0, toplam = 0, engel = 0, bellektan = 0, cevapsiz = 0;
struct { uint32_t sorgu, engel; } saatler[24];
uint32_t saatNo = 0;

int dinle = -1, disari = -1;
uint32_t ipOku(const IPAddress& a) { return (uint32_t)a; }             // ağ bayt sırası
void yolla(int s, uint32_t ip, uint16_t kapi, const uint8_t* p, size_t n) {
  sockaddr_in a{};
  a.sin_family = AF_INET; a.sin_addr.s_addr = ip; a.sin_port = kapi;
  sendto(s, p, n, MSG_DONTWAIT, (sockaddr*)&a, sizeof a);
}

struct Baglanti : Dis {
  void istemciye(const Istemci& i, const uint8_t* p, size_t n) override { yolla(dinle, i.ip, i.kapi, p, n); }
  void yukariya(int h, const uint8_t* p, size_t n) override { yolla(disari, ipOku(dnsler[h]), htons(53), p, n); }
  uint32_t rastgele() override { return esp_random(); }
  bool engelliMi(const char* ad, size_t n) override {
    if (duraklama) {
      if (millis() - duraklamaBasi < duraklama) return false;
      duraklama = 0;
    }
    int karar = -1;                            // önce kullanıcının kuralı, en özel olanı kazanır
    if (!kurallar.empty()) ustAlanlarda(ad, n, [&](const char* a, size_t k) {
      uint64_t o = adOzeti(a, k);
      for (auto& x : kurallar) if (x.ozet == o) { karar = !x.izin; return true; }
      return false;
    });
    if (karar >= 0) return karar;
    return ustAlanlarda(ad, n, [](const char* a, size_t k) { return liste.varMi(a, k); });
  }
  void olay(const Istemci& i, const Soru& s, Sonuc r) override {
    uint32_t simdi = millis();
    if (r == CEVAPSIZ) { cevapsiz++; return; }                          // soru gelirken zaten sayıldı
    uint32_t sa = simdi / 3600000;
    if (sa != saatNo) { for (uint32_t x = saatNo + 1; x <= sa && x <= saatNo + 24; x++) saatler[x % 24] = {0, 0}; saatNo = sa; }
    toplam++; saatler[sa % 24].sorgu++;
    if (r == ENGELLENDI) { engel++; saatler[sa % 24].engel++; }
    if (r == ONBELLEK) bellektan++;
    Sorgu& q = sorgular[sorguNo++ % SORGU_YERI];
    strlcpy(q.ad, s.ad, sizeof q.ad);
    q.ip = i.ip; q.tur = s.tur; q.r = r; q.zaman = simdi;
    Cihaz* c = &cihazlar[0];
    for (auto& x : cihazlar) {
      if (x.ip == i.ip) { c = &x; break; }
      if (!x.ip ? c->ip != 0 : (c->ip && simdi - x.son > simdi - c->son)) c = &x;
    }
    if (c->ip != i.ip) *c = {i.ip, 0, 0, 0};
    c->sorgu++; c->son = simdi; c->engel += r == ENGELLENDI;
  }
} baglanti;
DnsSunucu* dns = nullptr;

int udpAc(uint16_t kapi) {
  int s = socket(AF_INET, SOCK_DGRAM, 0);
  sockaddr_in a{};
  a.sin_family = AF_INET; a.sin_port = htons(kapi); a.sin_addr.s_addr = INADDR_ANY;
  if (s >= 0 && bind(s, (sockaddr*)&a, sizeof a) < 0) { close(s); s = -1; }
  return s;
}

void dnsGorevi(void*) {
  static uint8_t t[DNS_EN_COK];
  uint32_t kapiZamani = 0;
  for (;;) {
    if (dinle < 0) dinle = udpAc(53);
    if (disari < 0 || millis() - kapiZamani > 600000) {                 // çıkış kapısı ara ara değişir, tahmin edilemesin
      Kilit k;
      int yeni = udpAc(10000 + esp_random() % 50000);
      if (yeni >= 0) { if (disari >= 0) close(disari); disari = yeni; kapiZamani = millis(); }
    }
    if (dinle < 0 || disari < 0) { delay(500); continue; }
    fd_set f;
    FD_ZERO(&f); FD_SET(dinle, &f); FD_SET(disari, &f);
    timeval sure{0, 100000};
    int r = select(std::max(dinle, disari) + 1, &f, nullptr, nullptr, &sure);
    if (r < 0) { Kilit k; close(dinle); close(disari); dinle = disari = -1; delay(200); continue; }
    for (int s : {dinle, disari}) {
      if (r <= 0 || !FD_ISSET(s, &f)) continue;
      for (int adet = 0; adet < 16; adet++) {
        sockaddr_in a; socklen_t ab = sizeof a;
        int n = recvfrom(s, t, sizeof t, MSG_DONTWAIT, (sockaddr*)&a, &ab);
        if (n <= 0) break;
        Kilit k;
        if (s == dinle) dns->istek({a.sin_addr.s_addr, a.sin_port}, t, n, millis());
        else if (a.sin_port == htons(53) && (a.sin_addr.s_addr == ipOku(dnsler[0]) || a.sin_addr.s_addr == ipOku(dnsler[1]))) dns->cevap(t, n, millis());
      }
    }
    Kilit k;
    dns->zaman(millis());
  }
}

// ------------------------------------------------------------------ liste güncelleme ve sayım
volatile bool listeIste = false, mesgul = false, sayimSil = false;
String listeDurumu = "Liste bekleniyor";
volatile int listeYuzde = 0;
uint32_t sonrakiDeneme = 0;

bool saatVar() { return time(nullptr) > 1700000000; }
void durumYaz(const String& s) { Kilit k; listeDurumu = s; }

bool listeyiIndir(String& hata) {
  String adres;
  { Kilit k; adres = listeAdresi; }
  Bolum gecici;
  gecici.p = esp_ota_get_next_update_partition(nullptr);                // yazılım güncellemesinin boş yuvası, geçici alan olur
  int hedef = etkinYuva == 0 ? 1 : 0;
  if (!gecici.p || !esli[hedef]) { hata = "Flash düzeni yanlış, partitions.csv ile yeniden yükleyin"; return false; }

  NetworkClientSecure ag;
  ag.useBuiltinCACertBundle();                                          // sunucunun sertifikası doğrulanır
  HTTPClient h;
  h.useHTTP10(true);
  h.setTimeout(15000);
  h.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  h.setUserAgent("esp32-reklam-engelleyici/" SURUM);
  if (!h.begin(ag, adres)) { hata = "Adres geçersiz"; return false; }
  int kod = h.GET();
  if (kod != 200) { hata = "Liste indirilemedi (" + (kod < 0 ? h.errorToString(kod) : String(kod)) + ")"; h.end(); return false; }

  int boy = h.getSize(), alinan = 0;
  auto kurucu = std::unique_ptr<ListeKurucu>(new ListeKurucu(gecici, yuva[hedef]));
  auto t = std::unique_ptr<uint8_t[]>(new uint8_t[2048]);
  NetworkClient* s = h.getStreamPtr();
  uint32_t son = millis();
  while (boy < 0 || alinan < boy) {
    int n = s->available() ? s->read(t.get(), 2048) : 0;
    if (n > 0) {
      kurucu->metin(t.get(), n);
      alinan += n; son = millis();
      if (boy > 0) listeYuzde = (int64_t)alinan * 90 / boy;
      delay(1);
    } else if (!s->connected() && !s->available()) break;
    else if (millis() - son > 20000) break;
    else delay(5);
  }
  h.end();
  if ((boy > 0 && alinan != boy) || alinan < 1000) { hata = "İndirme yarıda kaldı"; return false; }
  listeYuzde = 92;
  uint32_t enAz = 1000;
  if (!kurucu->bitir(listeSira + 1, saatVar() ? time(nullptr) : 0, enAz, 48 * 1024)) { hata = kurucu->hata; return false; }
  Liste l;
  if (!l.ac(esli[hedef], yuva[hedef].p->size)) { hata = "Liste doğrulanamadı"; return false; }
  Kilit k;
  liste = l; etkinYuva = hedef; listeSira++; listeTarih = saatVar() ? time(nullptr) : 0;
  dns->onbellegiBosalt();
  return true;
}

// Yalnızca kullanıcı "Evet" dediyse: rastgele numara, sürüm ve kart türü. Başka hiçbir şey gitmez.
bool sayimYolla(const char* ne) {
  NetworkClientSecure ag;
  ag.useBuiltinCACertBundle();
  HTTPClient h;
  h.setTimeout(10000);
  h.setUserAgent("esp32-reklam-engelleyici/" SURUM);
  if (!h.begin(ag, SAYAC)) return false;
  h.addHeader("Content-Type", "application/json");
  int kod = h.POST(String("{\"ne\":\"") + ne + "\",\"kimlik\":\"" + sayimKimligi + "\",\"surum\":\"" SURUM "\",\"kart\":\"" CONFIG_IDF_TARGET "\"}");
  h.end();
  return kod == 204;
}

void arkaGorev(void*) {
  uint32_t sayimZamani = millis(), sayimAra = 120000 + esp_random() % 180000;
  for (;; delay(1000)) {
    if (WiFi.status() != WL_CONNECTED) continue;
    bool eski = liste.adet() && saatVar() && (!listeTarih || time(nullptr) - listeTarih > HAFTA);
    bool sirasi = (int32_t)(millis() - sonrakiDeneme) >= 0;
    if ((listeIste || ((eski || !liste.adet()) && sirasi)) && !Update.isRunning() && !yenidenBaslat) {
      mesgul = true; listeIste = false; listeYuzde = 0;
      durumYaz("İndiriliyor");
      String hata;
      bool oldu = listeyiIndir(hata);
      sonrakiDeneme = millis() + (oldu ? 3600000UL : liste.adet() ? 6 * 3600000UL : 60000UL);
      durumYaz(oldu ? "Güncel" : hata);
      Serial.printf("Liste: %s, %lu alan adi, bos bellek %lu\n", oldu ? "tamam" : hata.c_str(), (unsigned long)liste.adet(), (unsigned long)ESP.getMinFreeHeap());
      mesgul = false;
    }
    if (sayimSil && sayimKimligi.length()) {                           // izin geri alındı: sunucudaki kayıt da silinir
      if (sayimYolla("sil")) { sayimSil = false; sayimKimligi = ""; bellek.remove("kimlik"); bellek.remove("sayimSil"); }
      else delay(30000);
    } else if (sayimIzni == 1 && !sayimSil && millis() - sayimZamani > sayimAra) {
      if (!sayimKimligi.length()) {
        char k[33];
        for (int i = 0; i < 4; i++) sprintf(k + i * 8, "%08lx", (unsigned long)esp_random());
        sayimKimligi = k;
        bellek.putString("kimlik", sayimKimligi);
      }
      sayimZamani = millis();
      sayimAra = sayimYolla("var") ? 86400000UL : 3600000UL;
    }
  }
}

// ------------------------------------------------------------------ panel
String oturumlar[4];
int oturumNo = 0, yanlis = 0;
uint32_t yanlisZamani = 0;

String rastgeleYazi() { char b[33]; for (int i = 0; i < 4; i++) sprintf(b + i * 8, "%08lx", (unsigned long)esp_random()); return b; }
String parolaOzeti(const String& p, const String& tuz) {
  SHA256Builder s;
  PBKDF2_HMACBuilder b(&s, p, tuz, 4000);
  b.begin(); b.calculate();
  return b.toString();
}
void parolaYaz(const String& p) { String t = rastgeleYazi(); bellek.putString("tuz", t); bellek.putString("parola", parolaOzeti(p, t)); }
bool parolaDogru(const String& p) {
  String a = parolaOzeti(p, bellek.getString("tuz")), b = bellek.getString("parola");
  if (a.length() != b.length() || !a.length()) return false;
  uint8_t fark = 0;
  for (size_t i = 0; i < a.length(); i++) fark |= a[i] ^ b[i];
  return !fark;
}
bool girisli() {
  String c = web.header("Cookie");
  int i = c.indexOf("oturum=");
  if (i < 0) return false;
  String o = c.substring(i + 7, i + 39);
  for (auto& x : oturumlar) if (x.length() == 32 && x == o) return true;
  return false;
}
// Değişiklik yapan istekler ayrıca X-Reklam başlığı ister; başka bir site bunu ekleyemez.
bool izinli(bool degisiklik) {
  if (girisli() && (!degisiklik || web.header("X-Reklam") == "1")) return true;
  web.send(401, "text/plain; charset=utf-8", "Oturum kapalı");
  return false;
}
void sayfa(const char* s) {
  web.sendHeader("Content-Security-Policy", "default-src 'self' 'unsafe-inline'; frame-ancestors 'none'");
  web.sendHeader("X-Content-Type-Options", "nosniff");
  web.sendHeader("Cache-Control", "no-store");
  web.send_P(200, "text/html; charset=utf-8", s);
}
String js(const String& s) {
  String c = "\"";
  for (char x : s) { if (x == '"' || x == '\\') c += '\\'; if ((uint8_t)x >= 32) c += x; }
  return c + "\"";
}
String ipYazi(uint32_t ip) { return IPAddress(ip).toString(); }

void durum() {
  if (!izinli(false)) return;
  String c;
  c.reserve(9000);
  Kilit k;
  uint32_t simdi = millis();
  uint32_t kalan = duraklama && simdi - duraklamaBasi < duraklama ? (duraklama - (simdi - duraklamaBasi)) / 1000 : 0;
  c = "{\"surum\":\"" SURUM "\",\"toplam\":" + String(toplam) + ",\"engel\":" + engel + ",\"bellektan\":" + bellektan + ",\"cevapsiz\":" + cevapsiz + ",\"sure\":" + simdi / 1000 + ",\"duraklama\":" + kalan +
      ",\"ip\":" + js(WiFi.localIP().toString()) + ",\"sinyal\":" + WiFi.RSSI() + ",\"bos\":" + ESP.getFreeHeap() + ",\"sabit\":" + (bellek.getBool("sabit") ? "true" : "false") +
      ",\"dns\":[" + js(dnsler[0].toString()) + "," + js(dnsler[1].toString()) + "],\"sayim\":" + sayimIzni +
      ",\"liste\":{\"adres\":" + js(listeAdresi) + ",\"adet\":" + liste.adet() + ",\"tarih\":" + listeTarih + ",\"durum\":" + js(listeDurumu) + ",\"mesgul\":" + (mesgul || listeIste ? "true" : "false") + ",\"yuzde\":" + listeYuzde + "},\"saatler\":[";
  uint32_t sa = simdi / 3600000;
  for (int i = 23; i >= 0; i--) {
    bool var = sa >= (uint32_t)i && saatNo + 24 > sa - i && sa - i <= saatNo;
    c += "[" + String(var ? saatler[(sa - i) % 24].sorgu : 0) + "," + (var ? saatler[(sa - i) % 24].engel : 0) + (i ? "]," : "]");
  }
  c += "],\"cihazlar\":[";
  bool ilk = true;
  for (auto& x : cihazlar) if (x.ip) { c += (ilk ? "[" : ",[") + js(ipYazi(x.ip)) + "," + x.sorgu + "," + x.engel + "]"; ilk = false; }
  c += "],\"sorgular\":[";
  for (uint32_t i = 0; i < SORGU_YERI && i < sorguNo; i++) {
    Sorgu& q = sorgular[(sorguNo - 1 - i) % SORGU_YERI];
    c += (i ? ",[" : "[") + js(q.ad) + "," + js(ipYazi(q.ip)) + "," + q.tur + "," + (int)q.r + "," + (simdi - q.zaman) / 1000 + "]";
  }
  c += "],\"kurallar\":[";
  for (size_t i = 0; i < kurallar.size(); i++) c += (i ? ",[" : "[") + js(kurallar[i].ad) + (kurallar[i].izin ? ",1]" : ",0]");
  c += "]}";
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", c);
}

void tamam(const char* s = "Kaydedildi") { web.send(200, "text/plain; charset=utf-8", s); }
void olmaz(const char* s) { web.send(400, "text/plain; charset=utf-8", s); }

void islem() {
  if (!izinli(true)) return;
  String ne = web.arg("ne"), d = web.arg("deger");
  if (ne == "izin" || ne == "engelle" || ne == "kaldir") {
    char ad[256];
    if (!adTemizle(d.c_str(), d.length(), ad, sizeof ad) || strlen(ad) > 100) return olmaz("Geçerli bir site adı yazın, örnek: ornek.com");
    Kilit k;
    if (ne == "kaldir") kurallar.erase(std::remove_if(kurallar.begin(), kurallar.end(), [&](const Kural& x) { return x.ad == ad; }), kurallar.end());
    else {
      size_t boy = 0;
      for (auto& x : kurallar) boy += x.ad.length() + 2;
      if (kurallar.size() >= KURAL_EN_COK || boy + strlen(ad) > 3500) return olmaz("Kural listesi dolu, önce birkaç kuralı silin");
      kuralEkle(ad, ne == "izin");
    }
    kurallariYaz(); dns->onbellegiBosalt();
    return tamam();
  }
  if (ne == "duraklat") { Kilit k; duraklama = constrain(d.toInt(), 0, 1440) * 60000UL; duraklamaBasi = millis(); dns->onbellegiBosalt(); return tamam(duraklama ? "Engelleme duraklatıldı" : "Engelleme açık"); }
  if (ne == "liste") {
    if (mesgul) return olmaz("Liste şu anda güncelleniyor");
    if (d.length()) {
      if (!d.startsWith("https://") || d.length() > 300) return olmaz("Adres https:// ile başlamalı");
      Kilit k;
      listeAdresi = d; bellek.putString("liste", d);
    }
    listeIste = true;
    return tamam("Liste indiriliyor");
  }
  if (ne == "dns") {
    IPAddress a, b;
    int v = d.indexOf(',');
    if (v < 0 || !a.fromString(d.substring(0, v)) || !b.fromString(d.substring(v + 1)) || a.type() != IPv4 || b.type() != IPv4 || !(uint32_t)a || !(uint32_t)b) return olmaz("İki IPv4 adresi yazın");
    if (a == WiFi.localIP() || b == WiFi.localIP()) return olmaz("Cihazın kendi adresi yazılamaz");
    { Kilit k; dnsler[0] = a; dnsler[1] = b; dns->onbellegiBosalt(); }
    bellek.putString("dns1", a.toString()); bellek.putString("dns2", b.toString());
    WiFi.setDNS(a, b);
    return tamam();
  }
  if (ne == "sayim") {
    bool evet = d == "1";
    if (evet) { sayimSil = false; bellek.remove("sayimSil"); }
    else if (sayimKimligi.length()) { sayimSil = true; bellek.putBool("sayimSil", true); }
    sayimIzni = evet; bellek.putInt("sayim", evet);
    return tamam(evet ? "Teşekkürler, cihazınız sayıma katıldı" : "Sayımdan çıktınız");
  }
  if (ne == "sabit") {
    if (d == "1") { bellek.putUInt("ip", WiFi.localIP()); bellek.putUInt("gecit", WiFi.gatewayIP()); bellek.putUInt("maske", WiFi.subnetMask()); }
    bellek.putBool("sabit", d == "1");
    return tamam(d == "1" ? "Bu IP adresi sabitlendi" : "IP adresini yine modem verecek");
  }
  if (ne == "parola") {
    if (yanlis >= 5 && millis() - yanlisZamani < 60000) return olmaz("Bir dakika bekleyin");
    if (!parolaDogru(web.arg("eski"))) { yanlis++; yanlisZamani = millis(); return olmaz("Eski parola yanlış"); }
    if (d.length() < 8 || d.length() > 64) return olmaz("Yeni parola 8 ile 64 karakter arası olmalı");
    parolaYaz(d);
    for (auto& o : oturumlar) o = "";
    return tamam("Parola değişti, yeniden girin");
  }
  if (ne == "yenidenBaslat") { yenidenBaslat = true; return tamam("Yeniden başlıyor"); }
  olmaz("Bilinmeyen işlem");
}

void giris() {
  if (yanlis >= 5 && millis() - yanlisZamani < 60000) return (void)web.send(429, "text/plain; charset=utf-8", "Çok fazla deneme. Bir dakika bekleyin.");
  if (yanlis >= 5) yanlis = 0;
  if (web.header("X-Reklam") != "1" || !parolaDogru(web.arg("parola"))) { yanlis++; yanlisZamani = millis(); return (void)web.send(403, "text/plain; charset=utf-8", "Parola yanlış"); }
  yanlis = 0;
  String o = rastgeleYazi();
  oturumlar[oturumNo++ % 4] = o;
  web.sendHeader("Set-Cookie", "oturum=" + o + "; HttpOnly; SameSite=Strict; Path=/; Max-Age=2592000");
  tamam("Hoş geldiniz");
}

bool yuklemeIzni = false;
String yuklemeHatasi;
void yazilimParcasi() {
  HTTPUpload& u = web.upload();
  if (u.status == UPLOAD_FILE_START) {
    yuklemeIzni = girisli() && web.header("X-Reklam") == "1" && !mesgul && !kurulumda;
    yuklemeHatasi = yuklemeIzni ? "" : "Oturum kapalı ya da liste güncelleniyor";
    if (yuklemeIzni && !Update.begin(UPDATE_SIZE_UNKNOWN)) { yuklemeIzni = false; yuklemeHatasi = Update.errorString(); }
  } else if (!yuklemeIzni) return;
  else if (u.status == UPLOAD_FILE_WRITE) { if (Update.write(u.buf, u.currentSize) != u.currentSize) { yuklemeHatasi = Update.errorString(); Update.abort(); yuklemeIzni = false; } }
  else if (u.status == UPLOAD_FILE_END) { if (!Update.end(true)) { yuklemeHatasi = Update.errorString(); yuklemeIzni = false; } }
  else { Update.abort(); yuklemeIzni = false; yuklemeHatasi = "Yükleme kesildi"; }
}
void yazilimBitti() {
  if (!izinli(true)) return;
  if (!yuklemeIzni) return olmaz(yuklemeHatasi.length() ? yuklemeHatasi.c_str() : "Dosya gelmedi");
  yuklemeIzni = false; yenidenBaslat = true;
  tamam("Yüklendi, cihaz yeniden başlıyor");
}

// ------------------------------------------------------------------ ilk kurulum
void aglar() {
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_FAILED) WiFi.scanNetworks(true);
  String c = "[";
  for (int i = 0; i < n; i++) if (WiFi.SSID(i).length()) c += String(c.length() > 1 ? "," : "") + "[" + js(WiFi.SSID(i)) + "," + WiFi.RSSI(i) + "]";
  if (n >= 0) WiFi.scanDelete();
  web.send(200, "application/json", c + "]");
}
void kur() {
  String ag = web.arg("ag"), p = web.arg("parola"), s = web.arg("sayim");
  if (!ag.length() || ag.length() > 32 || web.arg("sifre").length() > 64) return olmaz("Wi-Fi adını seçin");
  if (p.length() < 8 || p.length() > 64) return olmaz("Panel parolası en az 8 karakter olmalı");
  if (s != "0" && s != "1") return olmaz("Kullanım sayımı için Evet ya da Hayır seçin");
  bellek.putString("ag", ag); bellek.putString("sifre", web.arg("sifre"));
  bellek.putInt("sayim", s.toInt()); bellek.putBool("baglandi", false);
  parolaYaz(p);
  yenidenBaslat = true;
  tamam();
}

void gucAyarla(bool dusuk) { if (dusuk) WiFi.setTxPower(WIFI_POWER_8_5dBm); }   // bazı küçük C3 kartların anteni tam güçte bağlanamıyor

bool agaBaglan() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("reklam-engelleyici");
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  if (bellek.getBool("sabit")) WiFi.config(IPAddress(bellek.getUInt("ip")), IPAddress(bellek.getUInt("gecit")), IPAddress(bellek.getUInt("maske")), dnsler[0], dnsler[1]);
  for (int i = 0; i < 2; i++) {
    WiFi.begin(agAdi.c_str(), agSifre.c_str());
    gucAyarla(i);
    for (uint32_t t = millis(); millis() - t < 15000; delay(100)) if (WiFi.status() == WL_CONNECTED) return true;
    WiFi.disconnect();
    delay(300);
  }
  WiFi.begin(agAdi.c_str(), agSifre.c_str());
  return false;
}

void setup() {
  Serial.begin(115200);
  kilit = xSemaphoreCreateMutex();
  pinMode(BOOT_PIN, INPUT_PULLUP);
  bellek.begin("reklam");
  agAdi = bellek.getString("ag", ""); agSifre = bellek.getString("sifre", "");
  listeAdresi = bellek.getString("liste", LISTE);
  sayimIzni = bellek.getInt("sayim", -1); sayimKimligi = bellek.getString("kimlik", ""); sayimSil = bellek.getBool("sayimSil", false);
  if (!dnsler[0].fromString(bellek.getString("dns1", "9.9.9.9"))) dnsler[0] = IPAddress(9, 9, 9, 9);
  if (!dnsler[1].fromString(bellek.getString("dns2", "1.1.1.1"))) dnsler[1] = IPAddress(1, 1, 1, 1);
  kurallariOku();
  listeleriAc();
  if (liste.adet()) listeDurumu = "Güncel";

  bool hataVar = false;
  kurulumda = !agAdi.length() || !bellek.getString("parola", "").length();
  if (!kurulumda && !agaBaglan() && !bellek.getBool("baglandi")) kurulumda = hataVar = true;   // hiç bağlanamadıysa şifre yanlıştır

  const char* basliklar[] = {"Cookie", "X-Reklam"};
  web.collectHeaders(basliklar, 2);
  if (kurulumda) {
    WiFi.disconnect();
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP("Reklam-Engelleyici");
#if CONFIG_IDF_TARGET_ESP32C3
    gucAyarla(true);
#endif
    WiFi.scanNetworks(true);
    kapiDns.start(53, "*", WiFi.softAPIP());
    web.on("/aglar", HTTP_GET, aglar);
    web.on("/hata", HTTP_GET, [hataVar] { web.send(200, "text/plain", hataVar ? "1" : "0"); });
    web.on("/kur", HTTP_POST, kur);
    web.onNotFound([] {
      if (web.hostHeader() == WiFi.softAPIP().toString()) return sayfa(KURULUM);
      web.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/");
      web.send(302, "text/plain", "");
    });
    Serial.println("Kurulum: Reklam-Engelleyici agina baglanin");
  } else {
    dns = new DnsSunucu(baglanti, 40, 128, 28 * 1024);
    configTzTime("<+03>-3", "pool.ntp.org", "time.cloudflare.com");
    web.on("/", HTTP_GET, [] { sayfa(girisli() ? PANEL : GIRIS); });
    web.on("/durum", HTTP_GET, durum);
    web.on("/islem", HTTP_POST, islem);
    web.on("/giris", HTTP_POST, giris);
    web.on("/yazilim", HTTP_POST, yazilimBitti, yazilimParcasi);
    web.onNotFound([] { web.send(404, "text/plain", "Yok"); });
    xTaskCreate(dnsGorevi, "dns", 5120, nullptr, 5, nullptr);
    xTaskCreate(arkaGorev, "arka", 12288, nullptr, 1, nullptr);
  }
  web.begin();
}

void loop() {
  static uint32_t kopma = 0, basili = 0;
  static bool hazir = false;
  web.handleClient();
  if (kurulumda) kapiDns.processNextRequest();
  else if (WiFi.status() == WL_CONNECTED) {
    kopma = millis();
    if (!hazir) {                                                       // her bağlanışta
      hazir = true;
      WiFi.setDNS(dnsler[0], dnsler[1]);                                // cihaz kendine soru sormasın
      if (!bellek.getBool("baglandi")) bellek.putBool("baglandi", true);
      MDNS.end();
      if (MDNS.begin("reklam")) MDNS.addService("http", "tcp", 80);
      Serial.printf("Hazir: http://reklam.local  ya da http://%s\n", WiFi.localIP().toString().c_str());
    }
  } else {
    hazir = false;
    if (millis() - kopma > 20000) {                                     // modem kapanıp açılınca kendisi döner
      kopma = millis();
      WiFi.disconnect();
      WiFi.begin(agAdi.c_str(), agSifre.c_str());
    }
  }
  if (digitalRead(BOOT_PIN)) basili = millis();
  else if (millis() - basili > 5000) {                                  // BOOT 5 saniye: ayarları sil, baştan kur
    Serial.println("Ayarlar siliniyor");
    bellek.clear();
    ESP.restart();
  }
  if (yenidenBaslat) { delay(800); ESP.restart(); }
  delay(2);
}
