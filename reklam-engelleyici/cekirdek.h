// Reklam engelleyicinin çekirdeği: alan adı listesi, DNS paketleri, önbellek ve yönlendirme.
// Arduino'ya bağlı değildir; sinama/ klasöründeki testler aynı dosyayı bilgisayarda çalıştırır.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <algorithm>
#include <vector>

// ---------------------------------------------------------------- alan adları
// Geçerliyse küçük harfe çevirip yazar ve uzunluğu verir, değilse 0. En az bir nokta gerekir.
inline size_t adTemizle(const char* s, size_t n, char* cikti, size_t yer) {
  while (n && s[n - 1] == '.') n--;
  if (n < 3 || n > 253 || n >= yer) return 0;
  size_t parca = 0;
  bool nokta = false, harf = false;
  for (size_t i = 0; i < n; i++) {
    char c = s[i];
    if (c >= 'A' && c <= 'Z') c += 32;
    if (c == '.') {
      if (!parca) return 0;
      parca = 0; nokta = true; harf = false;
    } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_') {
      if (++parca > 63) return 0;
      if (c < '0' || c > '9') harf = true;
    } else return 0;
    cikti[i] = c;
  }
  if (!nokta || !harf) return 0;                 // son parça yalnız rakamsa IP adresidir
  cikti[n] = 0;
  return n;
}

// 38 bitlik özet: üst 14 bit kova, alt 24 bit saklanan değer
const uint32_t KOVA = 1u << 14;
inline uint64_t adOzeti(const char* s, size_t n) {
  uint64_t h = 1469598103934665603ull;
  for (size_t i = 0; i < n; i++) { h ^= (uint8_t)s[i]; h *= 1099511628211ull; }
  h ^= h >> 33; h *= 0xff51afd7ed558ccdull; h ^= h >> 33;
  return h >> 26;
}

// Liste satırından alan adını çıkarır. Tanıdığı biçimler: düz ad, hosts dosyası, ||ad^
// Yalnızca bütün siteyi kapsayan kurallar alınır; @@, $, ## ve /yol içerenler atlanır.
inline size_t satirdanAd(const char* s, size_t n, char* cikti, size_t yer) {
  auto bosluk = [](char c) { return c == ' ' || c == '\t' || c == '\r'; };
  while (n && bosluk(*s)) { s++; n--; }
  for (size_t i = 0; i < n; i++)
    if (s[i] == '#') {
      if (i && !bosluk(s[i - 1])) return 0;      // site.com##.reklam: yalnızca sayfa içi kural
      n = i;
      break;
    }
  while (n && bosluk(s[n - 1])) n--;
  if (!n || *s == '!' || *s == '[') return 0;
  if (n > 3 && s[0] == '|' && s[1] == '|') {
    if (s[n - 1] != '^') return 0;
    return adTemizle(s + 2, n - 3, cikti, yer);
  }
  size_t i = 0;
  while (i < n && !bosluk(s[i])) i++;
  if (i < n) {                                   // hosts: "0.0.0.0 ad"
    bool ip = (i == 7 && !memcmp(s, "0.0.0.0", 7)) || (i == 9 && !memcmp(s, "127.0.0.1", 9)) || (i == 2 && !memcmp(s, "::", 2));
    if (!ip) return 0;
    while (i < n && bosluk(s[i])) i++;
    s += i; n -= i;
  } else if (n > 2 && s[0] == '*' && s[1] == '.') { s += 2; n -= 2; }
  return adTemizle(s, n, cikti, yer);
}

// ad ya da üst alanlarından biri f(parça, uzunluk) için doğruysa true: a.b.com -> a.b.com, b.com
template <class F> bool ustAlanlarda(const char* ad, size_t n, F f) {
  for (;;) {
    const char* nokta = (const char*)memchr(ad, '.', n);
    if (!nokta) return false;                    // yalın "com" sorulmaz
    if (f(ad, n)) return true;
    n -= nokta + 1 - ad;
    ad = nokta + 1;
  }
}

// ---------------------------------------------------------------- flash'taki liste
// Yerleşim: [başlık 4096][dizin (KOVA+1) x 4][değerler, 3'er bayt, kova içinde sıralı]
const uint32_t SEKTOR = 4096, LISTE_IMZA = 0x314C4552;      // "REL1"
const uint32_t DIZIN_YERI = SEKTOR, VERI_YERI = SEKTOR + (KOVA + 1) * 4;

struct ListeBasligi { uint32_t imza, sira, adet, ozet; uint32_t tarih; uint32_t kontrol; };

inline uint32_t karma32(uint32_t h, const uint8_t* p, size_t n) {
  while (n--) { h ^= *p++; h *= 16777619u; }
  return h;
}
inline uint32_t baslikKontrol(const ListeBasligi& b) { return karma32(2166136261u, (const uint8_t*)&b, offsetof(ListeBasligi, kontrol)); }

class Liste {
  const uint8_t* t = nullptr;
  uint32_t adet_ = 0;
  uint32_t dizin(uint32_t k) const { uint32_t v; memcpy(&v, t + DIZIN_YERI + k * 4, 4); return v; }
 public:
  // p: yuvanın belleğe eşlenmiş hali. Bozuk ya da yarım listeyi kabul etmez.
  bool ac(const uint8_t* p, size_t boy) {
    t = nullptr; adet_ = 0;
    ListeBasligi b;
    memcpy(&b, p, sizeof b);
    if (b.imza != LISTE_IMZA || b.kontrol != baslikKontrol(b) || !b.adet || b.adet > (boy - VERI_YERI) / 3) return false;
    if (karma32(2166136261u, p + DIZIN_YERI, VERI_YERI - DIZIN_YERI + b.adet * 3) != b.ozet) return false;
    t = p; adet_ = b.adet;
    for (uint32_t k = 0; k < KOVA; k++) if (dizin(k) > dizin(k + 1)) { t = nullptr; adet_ = 0; return false; }
    if (dizin(0) != 0 || dizin(KOVA) != adet_) { t = nullptr; adet_ = 0; return false; }
    return true;
  }
  void kapat() { t = nullptr; adet_ = 0; }
  uint32_t adet() const { return adet_; }
  bool varMi(const char* ad, size_t n) const {
    if (!t) return false;
    uint64_t h = adOzeti(ad, n);
    uint32_t ara = h & 0xFFFFFF, a = dizin(h >> 24), z = dizin((h >> 24) + 1);
    while (a < z) {
      uint32_t o = (a + z) / 2;
      const uint8_t* p = t + VERI_YERI + o * 3;
      uint32_t v = p[0] | p[1] << 8 | (uint32_t)p[2] << 16;
      if (v == ara) return true;
      if (v < ara) a = o + 1; else z = o;
    }
    return false;
  }
};

// Flash yüzeyi: yaz() sırayla, silinmiş alana yazar.
struct Alan {
  virtual ~Alan() {}
  virtual uint32_t boy() = 0;
  virtual bool sil(uint32_t yer, uint32_t n) = 0;            // SEKTOR katları
  virtual bool yaz(uint32_t yer, const void* p, uint32_t n) = 0;
  virtual bool oku(uint32_t yer, void* p, uint32_t n) = 0;
};

// Ardışık yazıcı: baytları 4096'lık parçalarla yollar, her sektörü yazmadan hemen önce siler.
class SirayaYaz {
  Alan& a; uint32_t yer; std::vector<uint8_t> t; bool tamam = true;
 public:
  SirayaYaz(Alan& a, uint32_t yer) : a(a), yer(yer) { t.reserve(SEKTOR); }
  void ekle(const void* v, size_t n) {
    const uint8_t* p = (const uint8_t*)v;
    while (n) {
      size_t k = std::min(n, (size_t)SEKTOR - t.size());
      t.insert(t.end(), p, p + k);
      p += k; n -= k;
      if (t.size() == SEKTOR) bosalt();
    }
  }
  bool bosalt() {
    if (t.empty()) return tamam;
    if (tamam) tamam = yer + SEKTOR <= a.boy() && a.sil(yer, SEKTOR);
    while (t.size() % 16) t.push_back(0xFF);
    if (tamam) tamam = a.yaz(yer, t.data(), t.size());
    yer += SEKTOR; t.clear();
    return tamam;
  }
};

// Listeyi bilgisayar olmadan cihazda kurar: gelen metindeki adların özetleri önce geçici alana
// düz yazılır, sonra RAM'e sığan kova aralıklarıyla sıralanıp hedef yuvaya konur.
class ListeKurucu {
  Alan &gecici, &hedef;
  SirayaYaz yazici;
  char satir[300]; size_t n = 0; bool tasti = false;
  uint32_t ham = 0; bool dolu = false;
 public:
  uint32_t adet = 0;
  const char* hata = nullptr;
  ListeKurucu(Alan& gecici, Alan& hedef) : gecici(gecici), hedef(hedef), yazici(gecici, 0) {}

  void metin(const uint8_t* p, size_t k) {
    for (; k; k--, p++) {
      if (*p == '\n') satirBitti();
      else if (n < sizeof satir) satir[n++] = *p;
      else tasti = true;
    }
  }
  bool bitir(uint32_t sira, uint32_t tarih, uint32_t enAz, size_t ram) {
    satirBitti();
    if (!yazici.bosalt()) return olmadi("Geçici alana yazılamadı");
    if (dolu) return olmadi("Liste bu cihaz için çok büyük");
    if (ham < enAz) return olmadi("Liste beklenenden kısa, eskisi korunuyor");
    std::vector<uint16_t> say(KOVA);
    std::vector<uint8_t> tampon(5 * 256);
    if (!gez(tampon, [&](uint64_t h) { uint16_t& s = say[h >> 24]; if (s < 65535) s++; })) return olmadi("Geçici alan okunamadı");

    if (!hedef.sil(0, SEKTOR)) return olmadi("Flash silinemedi");       // başlık en son yazılır
    // Dizin, veriden önce durur ama adetler tekrarlar ayıklanınca belli olur; o yüzden RAM'de fark tutulur.
    const size_t enCok = std::max<size_t>(ram / 4, 1024);
    std::vector<uint32_t> dilim;
    dilim.reserve(enCok);
    uint32_t sinir = (hedef.boy() - VERI_YERI) / 3;
    // Veri, dizinle aynı sektörü paylaşır: ilk parça (dizinin son 4 baytı) sonradan yazılacağı için ayrı tutulur.
    std::vector<uint8_t> bas;                                          // VERI_YERI ile sonraki sektör arası
    uint32_t veriSektoru = (VERI_YERI + SEKTOR - 1) / SEKTOR * SEKTOR;
    size_t basBoy = veriSektoru - VERI_YERI;
    bas.reserve(basBoy);
    SirayaYaz v(hedef, veriSektoru);
    for (uint32_t k = 0; k < KOVA;) {
      uint32_t ilk = k; size_t top = 0;
      while (k < KOVA && top + say[k] <= enCok) top += say[k++];
      if (k == ilk) return olmadi("Liste dengesiz");
      dilim.clear();
      // 38 bit yerine: dilim içi kova sırası (en çok 14 bit) RAM'de ayrı sıralanır
      // Kova farkı 8 bite sığacak kadar daraltılır ki değer 32 bitte kalsın.
      if (k - ilk > 256) { k = ilk + 256; }
      if (!gez(tampon, [&](uint64_t h) { uint32_t b = h >> 24; if (b >= ilk && b < k) dilim.push_back((b - ilk) << 24 | (uint32_t)(h & 0xFFFFFF)); })) return olmadi("Geçici alan okunamadı");
      std::sort(dilim.begin(), dilim.end());
      dilim.erase(std::unique(dilim.begin(), dilim.end()), dilim.end());
      for (uint32_t b = ilk; b < k; b++) say[b] = 0;
      for (uint32_t x : dilim) {
        say[ilk + (x >> 24)]++;
        uint8_t u[3] = {(uint8_t)x, (uint8_t)(x >> 8), (uint8_t)(x >> 16)};
        for (uint8_t y : u) { if (bas.size() < basBoy) bas.push_back(y); else v.ekle(&y, 1); }
      }
      adet += dilim.size();
      if (adet > sinir) return olmadi("Liste bu cihaz için çok büyük");
    }
    if (!v.bosalt()) return olmadi("Liste yazılamadı");
    SirayaYaz d(hedef, DIZIN_YERI);
    uint32_t t = 0;
    d.ekle(&t, 4);
    for (uint32_t k = 0; k < KOVA; k++) { t += say[k]; d.ekle(&t, 4); }
    d.ekle(bas.data(), bas.size());
    if (!d.bosalt()) return olmadi("Dizin yazılamadı");

    uint32_t o = 2166136261u, son = VERI_YERI + adet * 3;
    for (uint32_t y = DIZIN_YERI; y < son; y += tampon.size()) {
      uint32_t k = std::min<uint32_t>(tampon.size(), son - y);
      if (!hedef.oku(y, tampon.data(), k)) return olmadi("Liste geri okunamadı");
      o = karma32(o, tampon.data(), k);
    }
    ListeBasligi b{LISTE_IMZA, sira, adet, o, tarih, 0};
    b.kontrol = baslikKontrol(b);
    uint8_t yazi[32] = {0};
    memcpy(yazi, &b, sizeof b);
    return hedef.yaz(0, yazi, sizeof yazi) || olmadi("Başlık yazılamadı");
  }

 private:
  bool olmadi(const char* s) { hata = s; return false; }
  void satirBitti() {
    char ad[256]; size_t k;
    if (!tasti && n && (k = satirdanAd(satir, n, ad, sizeof ad))) {
      if ((ham + 1) * 5 > gecici.boy() / SEKTOR * SEKTOR) dolu = true;
      else {
        uint64_t h = adOzeti(ad, k);
        uint8_t u[5];
        for (int i = 0; i < 5; i++) u[i] = h >> (8 * i);
        yazici.ekle(u, 5);
        ham++;
      }
    }
    n = 0; tasti = false;
  }
  template <class F> bool gez(std::vector<uint8_t>& t, F f) {
    for (uint32_t i = 0; i < ham;) {
      uint32_t k = std::min<uint32_t>(t.size() / 5, ham - i);
      if (!gecici.oku(i * 5, t.data(), k * 5)) return false;
      for (uint32_t j = 0; j < k; j++) {
        const uint8_t* p = &t[j * 5];
        f((uint64_t)p[4] << 32 | (uint32_t)p[3] << 24 | p[2] << 16 | p[1] << 8 | p[0]);
      }
      i += k;
    }
    return true;
  }
};

// ---------------------------------------------------------------- DNS
const size_t DNS_EN_COK = 1472;
inline uint16_t oku16(const uint8_t* p) { return p[0] << 8 | p[1]; }
inline uint32_t oku32(const uint8_t* p) { return (uint32_t)oku16(p) << 16 | oku16(p + 2); }
inline void yaz16(uint8_t* p, uint16_t v) { p[0] = v >> 8; p[1] = v; }
inline void yaz32(uint8_t* p, uint32_t v) { yaz16(p, v >> 16); yaz16(p + 2, v); }

struct Soru { char ad[256]; size_t n; uint16_t tur; size_t son; };   // son: soru bölümünün bittiği yer

// Tek sorulu, düzgün paketi okur. Ad küçük harfe çevrilir.
inline bool soruOku(const uint8_t* p, size_t n, Soru& s) {
  if (n < 17 || oku16(p + 4) != 1) return false;
  size_t i = 12; s.n = 0;
  for (;;) {
    if (i >= n) return false;
    uint8_t k = p[i++];
    if (!k) break;
    if (k > 63 || i + k > n || s.n + k + 1 > 254) return false;
    if (s.n) s.ad[s.n++] = '.';
    for (uint8_t j = 0; j < k; j++) {
      char c = p[i++];
      if (c >= 'A' && c <= 'Z') c += 32;
      s.ad[s.n++] = (c > 32 && c < 127 && c != '.') ? c : '?';       // ekrana güvenle yazılabilsin
    }
  }
  s.ad[s.n] = 0;
  if (i + 4 > n || oku16(p + i + 2) != 1) return false;                // yalnız IN sınıfı
  s.tur = oku16(p + i);
  s.son = i + 4;
  return true;
}

enum Engel { SIFIR, YOK };                                             // 0.0.0.0 ya da "böyle bir ad yok"

// Sorudan cevap üretir. Cevapta yalnızca soru ve varsa tek kayıt bulunur.
inline size_t engelCevabi(const uint8_t* soru, const Soru& s, Engel tur, uint8_t* c) {
  memcpy(c, soru, s.son);
  c[2] = 0x80 | (soru[2] & 0x79);                                      // cevap; opcode ve RD korunur
  c[3] = 0x80 | (tur == YOK ? 3 : 0);
  bool a = tur == SIFIR && s.tur == 1, aaaa = tur == SIFIR && s.tur == 28;
  yaz16(c + 6, a || aaaa); yaz16(c + 8, 0); yaz16(c + 10, 0);
  size_t n = s.son;
  if (a || aaaa) {
    size_t k = a ? 4 : 16;
    yaz16(c + n, 0xC00C); yaz16(c + n + 2, s.tur); yaz16(c + n + 4, 1); yaz32(c + n + 6, 30);
    yaz16(c + n + 10, k); memset(c + n + 12, 0, k);
    n += 12 + k;
  }
  return n;
}
inline size_t hataCevabi(const uint8_t* soru, const Soru& s, uint8_t kod, uint8_t* c) {
  size_t n = engelCevabi(soru, s, YOK, c);
  c[3] = 0x80 | kod;
  return n;
}

// Cevaptaki TTL alanlarını f(yer) ile gezer; paket bozuksa false
template <class F> bool ttlGez(const uint8_t* p, size_t n, size_t i, F f) {
  uint32_t kayit = (uint32_t)oku16(p + 6) + oku16(p + 8) + oku16(p + 10);
  while (kayit--) {
    for (;;) {
      if (i >= n) return false;
      uint8_t k = p[i];
      if (k >= 0xC0) { i += 2; break; }
      if (k > 63) return false;
      i += k + 1;
      if (!k) break;
    }
    if (i + 10 > n) return false;
    if (oku16(p + i) != 41) f(i + 4);                                  // 41: EDNS, TTL değildir
    i += 10 + oku16(p + i + 8);
    if (i > n) return false;
  }
  return true;
}

struct Istemci { uint32_t ip; uint16_t kapi; };
enum Sonuc : uint8_t { GECTI, ENGELLENDI, ONBELLEK, CEVAPSIZ };

struct Dis {                                                           // dış dünya
  virtual ~Dis() {}
  virtual void istemciye(const Istemci& i, const uint8_t* p, size_t n) = 0;
  virtual void yukariya(int hangi, const uint8_t* p, size_t n) = 0;    // 0: birinci, 1: yedek DNS
  virtual uint32_t rastgele() = 0;
  virtual bool engelliMi(const char* ad, size_t n) = 0;
  virtual void olay(const Istemci& i, const Soru& s, Sonuc r) = 0;
};

// Beklemeden yönlendirir: bir soru cevap beklerken diğerleri akmaya devam eder.
class DnsSunucu {
  struct Bekleyen { bool dolu = false; uint8_t deneme; uint16_t kimlik, yeni; Istemci kim; uint32_t zaman; std::vector<uint8_t> soru; };
  struct Kayit { uint64_t ozet = 0; uint32_t zaman, omur, kullanim; std::vector<uint8_t> soru, cevap; };
  std::vector<Bekleyen> bek;
  std::vector<Kayit> kay;
  size_t onbellekSiniri, onbellekBoyu = 0;
  Dis& dis;
  uint8_t c[DNS_EN_COK];

  static uint64_t anahtar(const uint8_t* p, size_t n, const Soru& s) { // ad + tür + EDNS/DO/CD farkı
    uint64_t h = adOzeti(s.ad, s.n) << 24 ^ (uint64_t)s.tur << 8 ^ (p[3] & 0x10);
    return (h * 1099511628211ull ^ karma32(2166136261u, p + s.son, n - s.son)) | 1;
  }
  void sil(Kayit& k) {
    onbellekBoyu -= k.soru.size() + k.cevap.size();
    k.ozet = 0; std::vector<uint8_t>().swap(k.soru); std::vector<uint8_t>().swap(k.cevap);
  }
  static bool ayniSoru(const uint8_t* a, const uint8_t* b, size_t son) { // büyük-küçük harf farkı önemsiz
    for (size_t i = 12; i < son; i++) {
      uint8_t x = a[i], y = b[i];
      if (x >= 'A' && x <= 'Z') x += 32;
      if (y >= 'A' && y <= 'Z') y += 32;
      if (x != y) return false;
    }
    return true;
  }
  void sor(Bekleyen& b, uint32_t simdi) {
    b.zaman = simdi;
    yaz16(b.soru.data(), b.yeni);
    dis.yukariya(b.deneme & 1, b.soru.data(), b.soru.size());
  }

 public:
  uint32_t dolulukHatasi = 0;
  DnsSunucu(Dis& d, size_t bekleyen, size_t kayit, size_t bayt) : bek(bekleyen), kay(kayit), onbellekSiniri(bayt), dis(d) {}
  void onbellegiBosalt() { for (auto& k : kay) if (k.ozet) sil(k); }
  size_t onbellekBayt() const { return onbellekBoyu; }

  void istek(const Istemci& kim, const uint8_t* p, size_t n, uint32_t simdi) {
    Soru s;
    if (n > 600 || n < 12 || (p[2] & 0x80)) return;                    // cevap paketine cevap verilmez
    if ((p[2] & 0x78) || !soruOku(p, n, s)) {
      memcpy(c, p, 12);
      c[2] = 0x80 | (p[2] & 0x79); c[3] = 0x80 | ((p[2] & 0x78) ? 4 : 1);
      memset(c + 4, 0, 8);
      dis.istemciye(kim, c, 12);
      return;
    }
    // Firefox bu adı sorar; "yok" cevabı alınca kendi şifreli DNS'ine kaçmaz
    if (!strcmp(s.ad, "use-application-dns.net")) { dis.istemciye(kim, c, engelCevabi(p, s, YOK, c)); return; }
    if (s.n && dis.engelliMi(s.ad, s.n)) {
      dis.istemciye(kim, c, engelCevabi(p, s, SIFIR, c));
      dis.olay(kim, s, ENGELLENDI);
      return;
    }
    uint64_t a = anahtar(p, n, s);
    for (auto& k : kay) {
      if (k.ozet != a || k.soru.size() != n || !ayniSoru(k.soru.data(), p, n)) continue;
      uint32_t gecen = (simdi - k.zaman) / 1000;
      if (gecen >= k.omur) { sil(k); break; }
      size_t m = k.cevap.size();
      memcpy(c, k.cevap.data(), m);
      memcpy(c, p, 2);
      c[2] = (c[2] & ~1) | (p[2] & 1);
      memcpy(c + 12, p + 12, s.son - 12);                              // sorunun harfleri aynen döner
      uint32_t kalan = k.omur - gecen;
      ttlGez(c, m, s.son, [&](size_t y) { yaz32(c + y, std::min(oku32(c + y), kalan)); });
      k.kullanim = simdi;
      dis.istemciye(kim, c, m);
      dis.olay(kim, s, ONBELLEK);
      return;
    }
    Bekleyen* bos = nullptr;
    for (auto& b : bek) {
      if (!b.dolu) { if (!bos) bos = &b; continue; }
      if (b.kim.ip == kim.ip && b.kim.kapi == kim.kapi && b.kimlik == oku16(p) && b.soru.size() == n && ayniSoru(b.soru.data(), p, s.son)) return;  // tekrar
    }
    if (!bos) { dolulukHatasi++; dis.istemciye(kim, c, hataCevabi(p, s, 2, c)); return; }
    bos->dolu = true; bos->deneme = 0; bos->kim = kim; bos->kimlik = oku16(p);
    bos->soru.assign(p, p + n);
    for (bool cakisti = true; cakisti;) {
      bos->yeni = dis.rastgele();
      cakisti = false;
      for (auto& b : bek) if (&b != bos && b.dolu && b.yeni == bos->yeni) cakisti = true;
    }
    sor(*bos, simdi);
    dis.olay(kim, s, GECTI);
  }

  // Gönderenin gerçekten bizim DNS olduğu çağıran tarafından denetlenir.
  void cevap(const uint8_t* p, size_t n, uint32_t simdi) {
    Soru s;
    if (n > DNS_EN_COK || n < 12 || !(p[2] & 0x80) || !soruOku(p, n, s)) return;
    for (auto& b : bek) {
      if (!b.dolu || b.yeni != oku16(p) || b.soru.size() < s.son || !ayniSoru(b.soru.data(), p, s.son)) continue;
      uint8_t kod = p[3] & 15;
      if ((kod == 2 || kod == 5) && b.deneme == 0) { b.deneme = 1; sor(b, simdi); return; }   // hata verdi, yedeğe sor
      memcpy(c, p, n);
      yaz16(c, b.kimlik);
      dis.istemciye(b.kim, c, n);
      sakla(b.soru, c, n, s, simdi);
      b.dolu = false;
      return;
    }
  }

  void zaman(uint32_t simdi) {
    for (auto& b : bek) {
      if (!b.dolu || simdi - b.zaman < (b.deneme ? 2000u : 1200u)) continue;
      if (++b.deneme < 3) { sor(b, simdi); continue; }
      Soru s;
      yaz16(b.soru.data(), b.kimlik);
      if (soruOku(b.soru.data(), b.soru.size(), s)) {
        dis.istemciye(b.kim, c, hataCevabi(b.soru.data(), s, 2, c));
        dis.olay(b.kim, s, CEVAPSIZ);
      }
      b.dolu = false;
    }
  }

 private:
  void sakla(const std::vector<uint8_t>& soru, const uint8_t* p, size_t n, const Soru& s, uint32_t simdi) {
    uint8_t kod = p[3] & 15;
    if ((p[2] & 2) || (kod != 0 && kod != 3) || n > 700) return;       // kesik, hatalı ya da çok büyük
    uint32_t omur = 3600; bool var = false;
    if (!ttlGez(p, n, s.son, [&](size_t y) { omur = std::min(omur, oku32(p + y)); var = true; }) || !var) return;
    if (kod == 3 || !oku16(p + 6)) omur = std::min<uint32_t>(omur, 60);
    if (!omur) return;
    size_t boy = soru.size() + n;
    uint64_t a = anahtar(soru.data(), soru.size(), s);
    Kayit* yer = nullptr;
    for (auto& k : kay) if (k.ozet == a) { sil(k); yer = &k; break; }
    for (;;) {
      Kayit* eski = nullptr;
      for (auto& k : kay) {
        if (!k.ozet) { if (!yer) yer = &k; }
        else if (!eski || simdi - k.kullanim > simdi - eski->kullanim) eski = &k;
      }
      if (yer && onbellekBoyu + boy <= onbellekSiniri) break;
      if (!eski) return;
      sil(*eski);
    }
    yer->soru = soru; yer->cevap.assign(p, p + n);
    yer->ozet = a; yer->zaman = yer->kullanim = simdi; yer->omur = omur;
    onbellekBoyu += boy;
  }
};
