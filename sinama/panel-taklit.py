#!/usr/bin/env python3
"""Paneli kart olmadan tarayıcıda gösterir: python3 panel-taklit.py [kapı]. / panel, /k kurulum, /g giriş."""
import json, re, sys, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

s = (Path(__file__).parent.parent / "reklam-engelleyici/panel.h").read_text(encoding="utf-8")
SAYFA = dict(re.findall(r'const char (\w+)\[\] PROGMEM = R"HTML\((.*?)\)HTML"', s, re.S))
D = {"surum": "1.0.0", "toplam": 18432, "engel": 3910, "bellektan": 6120, "cevapsiz": 3, "sure": 93000, "duraklama": 0, "ip": "192.168.1.50", "sinyal": -58, "bos": 121000, "sabit": False,
     "dns": ["9.9.9.9", "1.1.1.1"], "sayim": 0, "liste": {"adres": "https://raw.githubusercontent.com/hagezi/dns-blocklists/main/wildcard/light-onlydomains.txt", "adet": 101108, "tarih": int(time.time()) - 90000, "durum": "Güncel", "mesgul": False, "yuzde": 0},
     "saatler": [[(i * 37) % 900 + 60, (i * 11) % 200] for i in range(24)], "cihazlar": [["192.168.1.21", 9120, 2100], ["192.168.1.34", 7312, 1500]],
     "sorgular": [["www.ornek.com", "192.168.1.21", 1, 0, 4], ["reklam.ornek.net", "192.168.1.34", 1, 1, 9], ["<img src=x onerror=alert(1)>", "192.168.1.34", 1, 1, 70], ["cok-uzun-bir-alt-alan-adi.olcum.sunucusu.ornek-reklam-agi.com", "192.168.1.21", 28, 1, 200]],
     "kurallar": [["iyi.com", 1], ["kotu.com", 0]]}


class H(BaseHTTPRequestHandler):
    def yaz(self, g, tur="application/json", kod=200):
        g = g.encode()
        self.send_response(kod); self.send_header("Content-Type", tur + "; charset=utf-8"); self.send_header("Content-Length", str(len(g))); self.end_headers(); self.wfile.write(g)

    def do_GET(self):
        y = {"/": "PANEL", "/k": "KURULUM", "/g": "GIRIS"}.get(self.path)
        if y: self.yaz(SAYFA[y], "text/html")
        elif self.path == "/durum": self.yaz(json.dumps(D))
        elif self.path == "/aglar": self.yaz('[["Ev",-40],["Komşu",-80],["Ev",-70]]')
        else: self.yaz("0", "text/plain")

    def do_POST(self):
        g = self.rfile.read(int(self.headers.get("Content-Length", 0))).decode()
        self.yaz("Kaydedildi", "text/plain")
        print(self.path, self.headers.get("X-Reklam"), g, flush=True)

    def log_message(self, *a): pass


ThreadingHTTPServer(("0.0.0.0", int(sys.argv[1]) if len(sys.argv) > 1 else 8000), H).serve_forever()
