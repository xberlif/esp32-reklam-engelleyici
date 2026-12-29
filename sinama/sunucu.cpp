// Çekirdeği bilgisayarda gerçek bir DNS sunucusu olarak çalıştırır: sunucu liste.txt kapı [üst DNS] [yedek]
#include <arpa/inet.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <random>
#include "../reklam-engelleyici/cekirdek.h"

struct Bellek : Alan {
  std::vector<uint8_t> b; Bellek(uint32_t n) : b(n, 0xFF) {}
  uint32_t boy() override { return b.size(); }
  bool sil(uint32_t y, uint32_t n) override { std::fill_n(b.begin() + y, n, 0xFF); return true; }
  bool yaz(uint32_t y, const void* p, uint32_t n) override { memcpy(&b[y], p, n); return true; }
  bool oku(uint32_t y, void* p, uint32_t n) override { memcpy(p, &b[y], n); return true; }
};
static Liste liste; static int dinle, disari; static sockaddr_in ust[2];
struct D : Dis {
  std::random_device r;
  void istemciye(const Istemci& i, const uint8_t* p, size_t n) override { sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = i.ip; a.sin_port = i.kapi; sendto(dinle, p, n, 0, (sockaddr*)&a, sizeof a); }
  void yukariya(int h, const uint8_t* p, size_t n) override { sendto(disari, p, n, 0, (sockaddr*)&ust[h], sizeof ust[h]); }
  uint32_t rastgele() override { return r(); }
  bool engelliMi(const char* a, size_t n) override { return ustAlanlarda(a, n, [](const char* p, size_t k) { return liste.varMi(p, k); }); }
  void olay(const Istemci&, const Soru& s, Sonuc r) override { static const char* ad[] = {"gecti", "ENGEL", "bellek", "CEVAPSIZ"}; printf("%s %s %u\n", ad[r], s.ad, s.tur); fflush(stdout); }
};
static uint32_t simdi() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

int main(int n, char** v) {
  if (n < 3) return 2;
  Bellek g(0x160000), h(0x98000); ListeKurucu k(g, h);
  std::ifstream i(v[1], std::ios::binary); std::vector<char> m{std::istreambuf_iterator<char>(i), {}};
  k.metin((uint8_t*)m.data(), m.size());
  if (!k.bitir(1, 0, 1000, 48 * 1024) || !liste.ac(h.b.data(), h.b.size())) { printf("Liste kurulamadı: %s\n", k.hata ? k.hata : "?"); return 1; }
  for (int x = 0; x < 2; x++) { ust[x].sin_family = AF_INET; ust[x].sin_port = htons(53); inet_pton(AF_INET, n > 3 + x ? v[3 + x] : x ? "1.1.1.1" : "9.9.9.9", &ust[x].sin_addr); }
  dinle = socket(AF_INET, SOCK_DGRAM, 0); disari = socket(AF_INET, SOCK_DGRAM, 0);
  sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(atoi(v[2])); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (bind(dinle, (sockaddr*)&a, sizeof a)) { perror("bind"); return 1; }
  static D d; static DnsSunucu s(d, 40, 128, 28 * 1024);
  printf("Hazır, %u adres\n", liste.adet()); fflush(stdout);
  for (;;) {
    pollfd p[2] = {{dinle, POLLIN, 0}, {disari, POLLIN, 0}};
    poll(p, 2, 100);
    for (int x = 0; x < 2; x++) if (p[x].revents & POLLIN) {
      uint8_t t[DNS_EN_COK]; sockaddr_in f; socklen_t fb = sizeof f;
      int k = recvfrom(p[x].fd, t, sizeof t, 0, (sockaddr*)&f, &fb);
      if (k <= 0) continue;
      if (!x) s.istek({f.sin_addr.s_addr, f.sin_port}, t, k, simdi());
      else if (f.sin_port == htons(53) && (f.sin_addr.s_addr == ust[0].sin_addr.s_addr || f.sin_addr.s_addr == ust[1].sin_addr.s_addr)) s.cevap(t, k, simdi());
    }
    s.zaman(simdi());
  }
}
