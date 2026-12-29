// Çekirdeğin bilgisayardaki sınaması. Kullanım: sina [liste.txt ...]
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <random>
#include <set>
#include <string>
#include "../reklam-engelleyici/cekirdek.h"

static int sayi = 0;
#define OLMALI(x) do { sayi++; if (!(x)) { printf("HATA %s:%d  %s\n", __FILE__, __LINE__, #x); exit(1); } } while (0)

struct SahteFlash : Alan {                       // gerçek flash gibi: silinmemiş yere yazılamaz
  std::vector<uint8_t> b; uint32_t kopar = ~0u, yazilan = 0;
  SahteFlash(uint32_t n) : b(n, 0x55) {}
  uint32_t boy() override { return b.size(); }
  bool sil(uint32_t y, uint32_t n) override { OLMALI(y % SEKTOR == 0 && n % SEKTOR == 0 && y + n <= b.size()); std::fill_n(b.begin() + y, n, 0xFF); return true; }
  bool yaz(uint32_t y, const void* p, uint32_t n) override {
    OLMALI(y + n <= b.size() && n % 16 == 0);
    if ((yazilan += n) > kopar) return false;    // elektrik kesintisi
    for (uint32_t i = 0; i < n; i++) { OLMALI(b[y + i] == 0xFF); b[y + i] = ((const uint8_t*)p)[i]; }
    return true;
  }
  bool oku(uint32_t y, void* p, uint32_t n) override { OLMALI(y + n <= b.size()); memcpy(p, &b[y], n); return true; }
};
static std::string ad(const char* s) { char c[256]; size_t n = satirdanAd(s, strlen(s), c, sizeof c); return std::string(c, n); }

static std::vector<uint8_t> soruYap(const char* a, uint16_t tur, uint16_t kimlik) {
  std::vector<uint8_t> p = {uint8_t(kimlik >> 8), uint8_t(kimlik), 1, 0, 0, 1, 0, 0, 0, 0, 0, 0};
  for (std::string s = a; !s.empty();) { size_t i = s.find('.'); std::string k = s.substr(0, i); p.push_back(k.size()); p.insert(p.end(), k.begin(), k.end()); s = i == std::string::npos ? "" : s.substr(i + 1); }
  p.insert(p.end(), {0, uint8_t(tur >> 8), uint8_t(tur), 0, 1});
  return p;
}
static std::vector<uint8_t> cevapYap(std::vector<uint8_t> p, uint32_t ttl, uint8_t kod = 0) {
  p[2] = 0x81; p[3] = 0x80 | kod;
  if (!kod) { p[7] = 1; p.insert(p.end(), {0xC0, 12, 0, 1, 0, 1, uint8_t(ttl >> 24), uint8_t(ttl >> 16), uint8_t(ttl >> 8), uint8_t(ttl), 0, 4, 1, 2, 3, 4}); }
  return p;
}
struct SahteDis : Dis {
  std::vector<std::vector<uint8_t>> ist, yuk; std::vector<int> hangi; std::vector<Istemci> kim; std::vector<Sonuc> olaylar; uint32_t r = 7;
  void istemciye(const Istemci& i, const uint8_t* p, size_t n) override { kim.push_back(i); ist.emplace_back(p, p + n); }
  void yukariya(int h, const uint8_t* p, size_t n) override { hangi.push_back(h); yuk.emplace_back(p, p + n); }
  uint32_t rastgele() override { return r = r * 1103515245 + 12345, r >> 8; }
  bool engelliMi(const char* a, size_t n) override { return ustAlanlarda(a, n, [](const char* p, size_t k) { return std::string(p, k) == "reklam.com"; }); }
  void olay(const Istemci&, const Soru&, Sonuc s) override { olaylar.push_back(s); }
};

static void satirlar() {
  OLMALI(ad("ads.example.com") == "ads.example.com");
  OLMALI(ad("  ADS.Example.com.  ") == "ads.example.com");
  OLMALI(ad("0.0.0.0 ads.example.com # not") == "ads.example.com");
  OLMALI(ad("127.0.0.1\tads.example.com\r") == "ads.example.com");
  OLMALI(ad("||ads.example.com^") == "ads.example.com");
  OLMALI(ad("*.ads.example.com") == "ads.example.com");
  for (const char* s : {"", "#", "# ads.example.com", "! x.com", "[Adblock]", "site.com##.reklam", "site.com#@#.x", "@@||iyi.com^", "||x.com^$third-party", "||x.com/yol^", "/regex/", "localhost",
                        "0.0.0.0 0.0.0.0", "0.0.0.0", "1.2.3.4 x.com", "::1 localhost", "a..com", ".com", "x .com", "||", "||^", "|", "*."}) OLMALI(ad(s) == "");
}

static std::vector<uint8_t> dosya(const char* f) { std::ifstream i(f, std::ios::binary); return {std::istreambuf_iterator<char>(i), {}}; }

static void listeSina(const char* f, uint32_t yuva) {
  auto v = dosya(f);
  OLMALI(!v.empty());
  std::set<std::string> dogru;
  for (size_t i = 0, j; i < v.size(); i = j + 1) {
    for (j = i; j < v.size() && v[j] != '\n';) j++;
    char c[256]; size_t n = satirdanAd((char*)&v[i], j - i, c, sizeof c);
    if (n) dogru.insert(std::string(c, n));
  }
  SahteFlash g(0x160000), h(yuva);
  ListeKurucu k(g, h);
  std::mt19937 r(1);
  for (size_t i = 0; i < v.size();) { size_t n = std::min<size_t>(1 + r() % 1460, v.size() - i); k.metin(&v[i], n); i += n; }  // ağdan parça parça
  bool t = k.bitir(1, 0, 1000, 48 * 1024);
  if (!t) { printf("%s: %zu ad, kurulmadı: %s\n", f, dogru.size(), k.hata); OLMALI(!Liste().ac(h.b.data(), yuva)); return; }
  Liste l;
  OLMALI(l.ac(h.b.data(), yuva));
  for (auto& a : dogru) OLMALI(l.varMi(a.data(), a.size()));
  int yanlis = 0; const int DENEME = 5000000;
  for (int i = 0; i < DENEME; i++) { char a[40]; int n = snprintf(a, sizeof a, "s%u-%d.example.net", (unsigned)r(), i); yanlis += l.varMi(a, n); }
  printf("%s: %zu ad, cihazda %u kayıt, eksik 0, yanlış eşleşme %d / %d\n", f, dogru.size(), l.adet(), yanlis, DENEME);
  OLMALI(yanlis < 60);
  for (int i = 0; i < 200; i++) { auto b = h.b; b[r() % (VERI_YERI + l.adet() * 3)] ^= 1 << r() % 8; Liste x; if (b != h.b && x.ac(b.data(), yuva)) { size_t q = std::mismatch(b.begin(), b.end(), h.b.begin()).first - b.begin(); OLMALI(q >= sizeof(ListeBasligi) && q < SEKTOR); } }
}

static void kesinti() {                          // yarıda kalan güncelleme geçerli liste sayılmamalı
  std::string m;
  for (int i = 0; i < 20000; i++) m += "r" + std::to_string(i) + ".com\n";
  for (uint32_t kes = 0; kes < 140000; kes += 4096) {
    SahteFlash g(0x160000), h(0x98000);
    h.kopar = kes;
    ListeKurucu k(g, h);
    k.metin((const uint8_t*)m.data(), m.size());
    if (!k.bitir(1, 0, 1000, 32768)) OLMALI(!Liste().ac(h.b.data(), h.b.size()));
  }
  SahteFlash g(0x160000), h(0x98000);
  ListeKurucu k(g, h);
  k.metin((const uint8_t*)"a.com\nb.com", 11);
  OLMALI(!k.bitir(1, 0, 1000, 32768) && k.hata);
  SahteFlash g2(0x160000), h2(0x98000);
  ListeKurucu k2(g2, h2);
  k2.metin((const uint8_t*)"a.com\nb.com\na.com", 17);
  Liste l;
  OLMALI(k2.bitir(1, 0, 1, 32768) && k2.adet == 2 && l.ac(h2.b.data(), h2.b.size()) && l.varMi("a.com", 5) && l.varMi("b.com", 5) && !l.varMi("c.com", 5));
}

static void dns() {
  SahteDis d; DnsSunucu s(d, 4, 8, 4096);
  Istemci a{1, 1000}, b{2, 2000};
  auto q = soruYap("x.Reklam.com", 1, 0x1234);
  s.istek(a, q.data(), q.size(), 0);
  OLMALI(d.ist.size() == 1 && d.yuk.empty() && oku16(&d.ist[0][0]) == 0x1234 && d.ist[0][7] == 1 && !memcmp(&d.ist[0][d.ist[0].size() - 4], "\0\0\0\0", 4));
  q = soruYap("reklam.com", 28, 1); s.istek(a, q.data(), q.size(), 0); OLMALI(d.ist[1].size() == q.size() + 28);
  q = soruYap("reklam.com", 65, 1); s.istek(a, q.data(), q.size(), 0); OLMALI(d.ist[2].size() == q.size() && d.ist[2][7] == 0 && (d.ist[2][3] & 15) == 0);
  q = soruYap("notreklam.com", 1, 5); s.istek(a, q.data(), q.size(), 0); OLMALI(d.yuk.size() == 1);
  s.istek(a, q.data(), q.size(), 100); OLMALI(d.yuk.size() == 1);                     // tekrar yeni soru açmaz
  auto sahte = cevapYap(d.yuk[0], 100); sahte[0] ^= 1;
  s.cevap(sahte.data(), sahte.size(), 10); OLMALI(d.ist.size() == 3);                  // yanlış kimlik
  sahte = cevapYap(soruYap("baska.com", 1, oku16(&d.yuk[0][0])), 100);
  s.cevap(sahte.data(), sahte.size(), 10); OLMALI(d.ist.size() == 3);                  // yanlış ad
  auto c = cevapYap(d.yuk[0], 100);
  s.cevap(c.data(), c.size(), 10); OLMALI(d.ist.size() == 4 && oku16(&d.ist[3][0]) == 5);
  q = soruYap("NOTreklam.com", 1, 9); s.istek(b, q.data(), q.size(), 40010);           // önbellekten, 40 sn sonra
  OLMALI(d.yuk.size() == 1 && d.ist.size() == 5 && d.kim[4].ip == 2 && oku16(&d.ist[4][0]) == 9 && !memcmp(&d.ist[4][13], "NOT", 3));
  OLMALI(oku32(&d.ist[4][q.size() + 6]) == 60);
  s.istek(b, q.data(), q.size(), 100011); OLMALI(d.yuk.size() == 2);                   // süresi doldu
  s.zaman(101300); OLMALI(d.yuk.size() == 3 && d.hangi[2] == 1);                       // yedek DNS'e geçti
  s.zaman(103400); OLMALI(d.yuk.size() == 4 && d.hangi[3] == 0);
  s.zaman(105500); OLMALI(d.ist.size() == 6 && (d.ist[5][3] & 15) == 2 && d.olaylar.back() == CEVAPSIZ);
  for (int i = 0; i < 5; i++) { q = soruYap(("s" + std::to_string(i) + ".com").c_str(), 1, i); s.istek(a, q.data(), q.size(), 200000); }
  OLMALI(s.dolulukHatasi == 1 && (d.ist.back()[3] & 15) == 2);
  q = soruYap("use-application-dns.net", 1, 3); s.istek(a, q.data(), q.size(), 0); OLMALI((d.ist.back()[3] & 15) == 3);
  // sınırlar: önbellek taşmaz
  SahteDis d2; DnsSunucu s2(d2, 32, 64, 2000);
  for (int i = 0; i < 500; i++) { q = soruYap(("s" + std::to_string(i) + ".com").c_str(), 1, i); s2.istek(a, q.data(), q.size(), i); auto y = cevapYap(d2.yuk.back(), 300); s2.cevap(y.data(), y.size(), i); OLMALI(s2.onbellekBayt() <= 2000); }
}

static void bozukPaketler() {                    // rastgele bozulmuş paketler bellek dışına taşmamalı (ASan ile)
  std::mt19937 r(3); SahteDis d; DnsSunucu s(d, 16, 32, 8000);
  for (int i = 0; i < 600000; i++) {
    auto q = soruYap(i % 3 ? "a.b.reklam.com" : "www.ornek.com", r() % 2 ? 1 : 28, r());
    size_t oncekiYuk = d.yuk.size();
    if (r() % 3 == 0) for (int k = r() % 4; k-- > 0;) q[r() % q.size()] = r();
    if (r() % 5 == 0) q.resize(r() % (q.size() + 1));
    std::vector<uint8_t> tam(q.begin(), q.end());
    s.istek({uint32_t(r() % 5), uint16_t(r())}, tam.data(), tam.size(), i);
    if (d.yuk.size() > oncekiYuk) {
      auto c = cevapYap(d.yuk.back(), r() % 500, r() % 4 ? 0 : 3);
      if (r() % 2) for (int k = r() % 5; k-- > 0;) c[r() % c.size()] = r();
      if (r() % 6 == 0) c.resize(r() % (c.size() + 1));
      s.cevap(c.data(), c.size(), i);
    }
    s.zaman(i);
    if (d.ist.size() > 1000) { d.ist.clear(); d.yuk.clear(); d.kim.clear(); d.hangi.clear(); d.olaylar.clear(); }
  }
  sayi++;
}

int main(int n, char** v) {
  satirlar(); kesinti(); dns(); bozukPaketler();
  for (int i = 1; i < n; i++) listeSina(v[i], 0x98000);
  printf("Bütün sınamalar geçti (%d denetim)\n", sayi);
}
