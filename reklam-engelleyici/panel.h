// Cihazın gösterdiği sayfalar: ilk kurulum, giriş ve panel. Dışarıdan hiçbir dosya yüklenmez.
#pragma once
#include <Arduino.h>

const char KURULUM[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="tr"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Reklam engelleyici</title><style>
:root{--z:#f5f7fa;--k:#fff;--y:#16202e;--s:#5b6878;--c:#dde3ea;--a:#0b5ed7;--i:#12805c;--h:#c0362c}
@media(prefers-color-scheme:dark){:root{--z:#10161e;--k:#1a222d;--y:#e8edf3;--s:#9aa7b6;--c:#2c3846;--a:#6ba6ff;--i:#4cc79a;--h:#ff8a80}}
*{box-sizing:border-box}body{margin:0;background:var(--z);color:var(--y);font:16px/1.5 system-ui,sans-serif}
main{max-width:920px;margin:auto;padding:16px}h1{font-size:22px;margin:8px 0 16px}h2{font-size:17px;margin:0 0 12px}
section{background:var(--k);border:1px solid var(--c);border-radius:12px;padding:16px;margin:0 0 16px}
p{margin:0 0 12px}.s{color:var(--s);font-size:14px}label{display:block;font-weight:600;margin:12px 0 4px}
input,select{width:100%;padding:11px;border:1px solid var(--c);border-radius:8px;background:var(--z);color:var(--y);font:inherit}
input[type=radio]{width:auto;margin-right:8px}.sec label{font-weight:400;padding:10px;border:1px solid var(--c);border-radius:8px;margin:8px 0}
button{padding:10px 16px;border:1px solid var(--a);border-radius:8px;background:var(--a);color:var(--k);font:inherit;font-weight:600;cursor:pointer}
button.b{background:none;color:var(--a)}button.k{padding:4px 10px;font-size:14px}button:disabled{opacity:.5}:focus-visible{outline:3px solid var(--a);outline-offset:2px}
.sira{display:flex;gap:8px;flex-wrap:wrap;align-items:center}.sira>input,.sira>select{flex:1;min-width:180px;width:auto}
.o{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:16px}.o b{display:block;font-size:26px;font-variant-numeric:tabular-nums}
table{width:100%;border-collapse:collapse}td,th{padding:8px 6px;border-top:1px solid var(--c);text-align:left;font-size:14px}td:first-child{word-break:break-all}th{color:var(--s)}
.e{color:var(--h)}.g{color:var(--i)}#bilgi{position:fixed;left:16px;right:16px;bottom:16px;max-width:460px;margin:auto;padding:12px 16px;border-radius:10px;background:var(--y);color:var(--z)}
#bilgi:empty{display:none}.cb{display:flex;align-items:flex-end;gap:3px;height:90px}.cb i{flex:1;background:var(--c);border-radius:3px 3px 0 0;display:flex;align-items:flex-end;min-height:2px}.cb i u{width:100%;background:var(--h);border-radius:3px 3px 0 0}
</style></head><body><main><h1>Reklam engelleyici kurulumu</h1><form id="f"><section id="uy" hidden><p class="e">Wi-Fi ağına bağlanılamadı. Şifreyi kontrol edip yeniden deneyin.</p></section>
<section><h2>1. Wi-Fi</h2><label for="ag">Ev ağınız</label><select id="ag" name="ag" required><option value="">Ağlar aranıyor...</option></select><p class="s">Yalnızca 2,4 GHz ağlar görünür.</p>
<label for="sf">Wi-Fi şifresi</label><input id="sf" name="sifre" type="password" maxlength="64" autocomplete="off"></section>
<section><h2>2. Panel parolası</h2><label for="pr">Yeni bir parola belirleyin</label><input id="pr" name="parola" type="password" minlength="8" maxlength="64" required autocomplete="new-password"><p class="s">En az 8 karakter. Ayar sayfasına bununla girersiniz.</p></section>
<section class="sec"><h2>3. Kullanım sayımına katılır mısınız?</h2><p>Bu projeyi sürdürebilmemiz için kaç kişinin kullandığını bilmemiz gerekiyor.</p>
<p class="s"><b>İzin verirseniz ne gider?</b> Günde bir kez yalnızca rastgele bir numara, yazılım sürümü ve kart türü.<br><b>Ne gitmez?</b> Girdiğiniz siteler, Wi-Fi bilgileriniz ve cihazlarınız asla gönderilmez. İnternet bağlantısı gereği sunucu IP adresinizi görür ama sayım kaydına yazmaz. Kararınızı istediğiniz zaman değiştirebilirsiniz.</p><label><input type="radio" name="sayim" value="1" required>Evet, sayılmasına izin veriyorum</label><label><input type="radio" name="sayim" value="0">Hayır, istemiyorum</label><p class="s">Hayır derseniz cihaz aynı şekilde çalışır.</p></section>
<button id="d">Kur</button></form><p id="bilgi" role="status"></p></main><script>
const $=i=>document.getElementById(i);let v=[];
fetch('/hata').then(r=>r.text()).then(t=>$('uy').hidden=t!='1');
async function ara(){try{const l=await(await fetch('/aglar')).json();if(l.length){v=[...new Map(l.sort((a,b)=>a[1]-b[1])).keys()].reverse();const s=$('ag').value;$('ag').replaceChildren(new Option('Seçin',''),...v.map(a=>new Option(a,a)));$('ag').value=v.includes(s)?s:'';return}}catch(e){}setTimeout(ara,2500)}ara();
$('f').onsubmit=async e=>{e.preventDefault();$('d').disabled=true;try{const r=await fetch('/kur',{method:'POST',body:new URLSearchParams(new FormData($('f')))});const t=await r.text();if(!r.ok)throw t;
document.querySelector('main').innerHTML='<h1>Kaydedildi</h1><section><p>Cihaz şimdi evinizin ağına bağlanıyor.</p><ol><li>Telefonunuzu yeniden ev ağınıza bağlayın.</li><li>Bir dakika sonra <b>http://reklam.local</b> adresini açın.</li><li>Açılmazsa modemin cihaz listesinde <b>reklam-engelleyici</b> adını bulup IP adresini yazın.</li></ol><p class="s">"Reklam-Engelleyici" ağı yeniden görünürse Wi-Fi şifresi yanlış girilmiştir, baştan deneyin.</p></section>'}catch(t){$('bilgi').textContent=typeof t=='string'?t:'Bağlantı koptu, yeniden deneyin';$('d').disabled=false}}
</script></body></html>)HTML";

const char GIRIS[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="tr"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Reklam engelleyici</title><style>
:root{--z:#f5f7fa;--k:#fff;--y:#16202e;--s:#5b6878;--c:#dde3ea;--a:#0b5ed7;--i:#12805c;--h:#c0362c}
@media(prefers-color-scheme:dark){:root{--z:#10161e;--k:#1a222d;--y:#e8edf3;--s:#9aa7b6;--c:#2c3846;--a:#6ba6ff;--i:#4cc79a;--h:#ff8a80}}
*{box-sizing:border-box}body{margin:0;background:var(--z);color:var(--y);font:16px/1.5 system-ui,sans-serif}
main{max-width:920px;margin:auto;padding:16px}h1{font-size:22px;margin:8px 0 16px}h2{font-size:17px;margin:0 0 12px}
section{background:var(--k);border:1px solid var(--c);border-radius:12px;padding:16px;margin:0 0 16px}
p{margin:0 0 12px}.s{color:var(--s);font-size:14px}label{display:block;font-weight:600;margin:12px 0 4px}
input,select{width:100%;padding:11px;border:1px solid var(--c);border-radius:8px;background:var(--z);color:var(--y);font:inherit}
input[type=radio]{width:auto;margin-right:8px}.sec label{font-weight:400;padding:10px;border:1px solid var(--c);border-radius:8px;margin:8px 0}
button{padding:10px 16px;border:1px solid var(--a);border-radius:8px;background:var(--a);color:var(--k);font:inherit;font-weight:600;cursor:pointer}
button.b{background:none;color:var(--a)}button.k{padding:4px 10px;font-size:14px}button:disabled{opacity:.5}:focus-visible{outline:3px solid var(--a);outline-offset:2px}
.sira{display:flex;gap:8px;flex-wrap:wrap;align-items:center}.sira>input,.sira>select{flex:1;min-width:180px;width:auto}
.o{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:16px}.o b{display:block;font-size:26px;font-variant-numeric:tabular-nums}
table{width:100%;border-collapse:collapse}td,th{padding:8px 6px;border-top:1px solid var(--c);text-align:left;font-size:14px}td:first-child{word-break:break-all}th{color:var(--s)}
.e{color:var(--h)}.g{color:var(--i)}#bilgi{position:fixed;left:16px;right:16px;bottom:16px;max-width:460px;margin:auto;padding:12px 16px;border-radius:10px;background:var(--y);color:var(--z)}
#bilgi:empty{display:none}.cb{display:flex;align-items:flex-end;gap:3px;height:90px}.cb i{flex:1;background:var(--c);border-radius:3px 3px 0 0;display:flex;align-items:flex-end;min-height:2px}.cb i u{width:100%;background:var(--h);border-radius:3px 3px 0 0}
</style></head><body><main><h1>Reklam engelleyici</h1><section><form id="f"><label for="p">Panel parolası</label><input id="p" type="password" required autocomplete="current-password" autofocus><p></p><button>Gir</button></form><p class="s" style="margin-top:12px">Unuttuysanız karttaki BOOT düğmesini 5 saniye basılı tutun, kurulum baştan başlar.</p></section><p id="bilgi" role="status"></p></main><script>
document.getElementById('f').onsubmit=async e=>{e.preventDefault();const r=await fetch('/giris',{method:'POST',headers:{'X-Reklam':'1'},body:new URLSearchParams({parola:document.getElementById('p').value})});if(r.ok)location.reload();else document.getElementById('bilgi').textContent=await r.text()}
</script></body></html>)HTML";

const char PANEL[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="tr"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Reklam engelleyici</title><style>
:root{--z:#f5f7fa;--k:#fff;--y:#16202e;--s:#5b6878;--c:#dde3ea;--a:#0b5ed7;--i:#12805c;--h:#c0362c}
@media(prefers-color-scheme:dark){:root{--z:#10161e;--k:#1a222d;--y:#e8edf3;--s:#9aa7b6;--c:#2c3846;--a:#6ba6ff;--i:#4cc79a;--h:#ff8a80}}
*{box-sizing:border-box}body{margin:0;background:var(--z);color:var(--y);font:16px/1.5 system-ui,sans-serif}
main{max-width:920px;margin:auto;padding:16px}h1{font-size:22px;margin:8px 0 16px}h2{font-size:17px;margin:0 0 12px}
section{background:var(--k);border:1px solid var(--c);border-radius:12px;padding:16px;margin:0 0 16px}
p{margin:0 0 12px}.s{color:var(--s);font-size:14px}label{display:block;font-weight:600;margin:12px 0 4px}
input,select{width:100%;padding:11px;border:1px solid var(--c);border-radius:8px;background:var(--z);color:var(--y);font:inherit}
input[type=radio]{width:auto;margin-right:8px}.sec label{font-weight:400;padding:10px;border:1px solid var(--c);border-radius:8px;margin:8px 0}
button{padding:10px 16px;border:1px solid var(--a);border-radius:8px;background:var(--a);color:var(--k);font:inherit;font-weight:600;cursor:pointer}
button.b{background:none;color:var(--a)}button.k{padding:4px 10px;font-size:14px}button:disabled{opacity:.5}:focus-visible{outline:3px solid var(--a);outline-offset:2px}
.sira{display:flex;gap:8px;flex-wrap:wrap;align-items:center}.sira>input,.sira>select{flex:1;min-width:180px;width:auto}
.o{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:16px}.o b{display:block;font-size:26px;font-variant-numeric:tabular-nums}
table{width:100%;border-collapse:collapse}td,th{padding:8px 6px;border-top:1px solid var(--c);text-align:left;font-size:14px}td:first-child{word-break:break-all}th{color:var(--s)}
.e{color:var(--h)}.g{color:var(--i)}#bilgi{position:fixed;left:16px;right:16px;bottom:16px;max-width:460px;margin:auto;padding:12px 16px;border-radius:10px;background:var(--y);color:var(--z)}
#bilgi:empty{display:none}.cb{display:flex;align-items:flex-end;gap:3px;height:90px}.cb i{flex:1;background:var(--c);border-radius:3px 3px 0 0;display:flex;align-items:flex-end;min-height:2px}.cb i u{width:100%;background:var(--h);border-radius:3px 3px 0 0}
</style></head><body><main><h1>Reklam engelleyici</h1>
<section><div class="sira" style="margin-bottom:16px"><b id="hal" style="flex:1" role="status">Yükleniyor</b><button class="b" data-dur="5">5 dakika duraklat</button><button class="b" data-dur="30">30 dakika</button><button id="ac" data-dur="0" hidden>Engellemeyi aç</button></div>
<div class="o"><div><b id="t">0</b><span class="s">Sorgu</span></div><div><b id="en">0</b><span class="s">Engellenen</span></div><div><b id="yz">%0</b><span class="s">Engelleme oranı</span></div><div><b id="ob">0</b><span class="s">Bellekten cevap</span></div></div>
<p class="s" style="margin:16px 0 6px">Son 24 saat, kırmızı: engellenen</p><div class="cb" id="cb" role="img" aria-label="Saatlik sorgu ve engelleme grafiği"></div></section>
<section><h2>Son sorgular</h2><p class="s">Bir site bozulduysa engellenen adresini burada bulup <b>İzin ver</b>'e basın.</p><label class="s" style="font-weight:400"><input type="checkbox" id="yal" style="width:auto"> Yalnızca engellenenleri göster</label><table><thead><tr><th>Adres</th><th>Cihaz</th><th></th></tr></thead><tbody id="sg"></tbody></table></section>
<section><h2>Kendi kurallarım</h2><div class="sira"><input id="ka" placeholder="ornek.com" aria-label="Site adı" autocapitalize="off"><button data-kural="engelle">Engelle</button><button class="b" data-kural="izin">İzin ver</button></div><table><tbody id="kr"></tbody></table></section>
<section><h2>Cihazlar</h2><table><thead><tr><th>IP adresi</th><th>Sorgu</th><th>Engellenen</th></tr></thead><tbody id="ch"></tbody></table></section>
<section><h2>Engel listesi</h2><p id="ld"></p><label for="ls">Liste</label><select id="ls"><option value="https://raw.githubusercontent.com/hagezi/dns-blocklists/main/wildcard/light-onlydomains.txt">HaGeZi Light, dengeli (önerilen)</option><option value="https://small.oisd.nl/domainswild2">OISD Small, en sakin</option><option value="https://raw.githubusercontent.com/StevenBlack/hosts/master/hosts">StevenBlack hosts</option><option value="">Başka adres</option></select><input id="la" placeholder="https://..." aria-label="Liste adresi" style="margin-top:8px" hidden><p class="s" style="margin-top:8px">Liste haftada bir kendiliğinden yenilenir. En çok 184 bin adres sığar.</p><button id="lb">Kaydet ve güncelle</button></section>
<section><h2>Ayarlar</h2><label for="dn">DNS sağlayıcısı</label><select id="dn"><option value="9.9.9.9,1.1.1.1">Quad9, yedek Cloudflare</option><option value="1.1.1.1,1.0.0.1">Cloudflare</option><option value="8.8.8.8,8.8.4.4">Google</option><option value="1.1.1.3,1.0.0.3">Cloudflare Aile (yetişkin içeriği de engeller)</option></select>
<label>IP adresi</label><p class="s" id="ip"></p><button class="b" id="sb"></button>
<label for="p1">Panel parolasını değiştir</label><div class="sira"><input id="p1" type="password" placeholder="Eski parola" autocomplete="current-password"><input id="p2" type="password" placeholder="Yeni parola" aria-label="Yeni parola" autocomplete="new-password"><button class="b" id="pb">Değiştir</button></div>
<label for="yd">Yazılım güncelle (.bin)</label><div class="sira"><input id="yd" type="file" accept=".bin"><button class="b" id="yb">Yükle</button></div><p class="s" id="cz" style="margin-top:12px"></p><button class="b" id="yn">Yeniden başlat</button></section>
<section><h2>Kullanım sayımı</h2><p>Bu projeyi sürdürebilmemiz için kaç kişinin kullandığını bilmemiz gerekiyor.</p>
<p class="s"><b>İzin verirseniz ne gider?</b> Günde bir kez yalnızca rastgele bir numara, yazılım sürümü ve kart türü.<br><b>Ne gitmez?</b> Girdiğiniz siteler, Wi-Fi bilgileriniz ve cihazlarınız asla gönderilmez. İnternet bağlantısı gereği sunucu IP adresinizi görür ama sayım kaydına yazmaz. Kararınızı istediğiniz zaman değiştirebilirsiniz.</p><p id="sy"></p><button class="b" id="syb"></button></section><p id="bilgi" role="status"></p></main><script>
const $=i=>document.getElementById(i),bin=n=>n.toLocaleString('tr'),el=(t,x,c)=>{const e=document.createElement(t);if(x!=null)e.textContent=x;if(c)e.className=c;return e};let D,zm,ilk=1;
const de=t=>{$('bilgi').textContent=t;clearTimeout(zm);zm=setTimeout(()=>$('bilgi').textContent='',4000)};
async function is(ne,deger='',ek={}){const r=await fetch('/islem',{method:'POST',headers:{'X-Reklam':'1'},body:new URLSearchParams({ne,deger,...ek})}).catch(()=>0);if(!r)return de('Cihaza ulaşılamadı');if(r.status==401)return location.reload();de(await r.text());oku();return r.ok}
const dg=(y,f,c='b k')=>{const b=el('button',y,c);b.onclick=f;return b};
const once=s=>s<60?s+' sn':s<3600?(s/60|0)+' dk':s<172800?(s/3600|0)+' saat':(s/86400|0)+' gün';
function ciz(){const d=D;$('t').textContent=bin(d.toplam);$('en').textContent=bin(d.engel);$('yz').textContent='%'+(d.toplam?Math.round(d.engel*100/d.toplam):0);$('ob').textContent=bin(d.bellektan);
const h=$('hal');h.textContent=d.duraklama?'Duraklatıldı, '+once(d.duraklama)+' sonra açılır':d.liste.adet?'Engelleme açık':'İlk liste indiriliyor, henüz engelleme yok';h.className=d.duraklama||!d.liste.adet?'e':'g';$('ac').hidden=!d.duraklama;
const m=Math.max(1,...d.saatler.map(s=>s[0]));$('cb').replaceChildren(...d.saatler.map((s,i)=>{const e=el('i'),u=el('u');e.style.height=s[0]*100/m+'%';u.style.height=s[0]?s[1]*100/s[0]+'%':0;e.title=(23-i)+' saat önce: '+s[0]+' sorgu, '+s[1]+' engel';e.append(u);return e}));
$('sg').replaceChildren(...d.sorgular.filter(q=>!$('yal').checked||q[3]==1).map(q=>{const r=el('tr'),a=el('td'),b=el('td',q[1]),c=el('td');a.append(el('div',q[0],q[3]==1?'e':''),el('span',(q[3]==1?'Engellendi':'Geçti')+', '+once(q[4])+' önce','s'));c.append(q[3]==1?dg('İzin ver',()=>is('izin',q[0])):dg('Engelle',()=>is('engelle',q[0])));r.append(a,b,c);return r}));
$('kr').replaceChildren(...d.kurallar.map(k=>{const r=el('tr'),c=el('td');c.append(dg('Sil',()=>is('kaldir',k[0])));r.append(el('td',k[0]),el('td',k[1]?'İzinli':'Engelli',k[1]?'g':'e'),c);return r}));
$('ch').replaceChildren(...d.cihazlar.sort((a,b)=>b[1]-a[1]).map(c=>{const r=el('tr');r.append(el('td',c[0]),el('td',bin(c[1])),el('td',bin(c[2])));return r}));
$('ld').textContent=bin(d.liste.adet)+' adres. '+(d.liste.mesgul?'Güncelleniyor, %'+d.liste.yuzde:d.liste.durum)+(d.liste.tarih?'. Son güncelleme '+new Date(d.liste.tarih*1000).toLocaleString('tr'):'');$('lb').disabled=d.liste.mesgul;
$('ip').textContent=d.ip+(d.sabit?' (sabit)':' (modem veriyor, değişebilir)')+'. Modeminizde DNS olarak bu adresi yazın.';$('sb').textContent=d.sabit?'Sabitlemeyi kaldır':'Bu IP adresini sabitle';
$('sy').textContent=d.sayim==1?'Şu anda: katılıyorsunuz, teşekkürler.':'Şu anda: katılmıyorsunuz.';$('syb').textContent=d.sayim==1?'Sayımdan çık':'Sayıma katıl';
$('cz').textContent='Sürüm '+d.surum+', '+once(d.sure)+' çalışıyor, Wi-Fi '+d.sinyal+' dBm, boş bellek '+(d.bos/1024|0)+' KB';
if(ilk){ilk=0;const s=$('ls');s.value=d.liste.adres;if(s.selectedIndex<0||!s.value){s.value='';$('la').hidden=false;$('la').value=d.liste.adres}const n=d.dns.join(',');if(![...$('dn').options].some(o=>o.value==n))$('dn').add(new Option(n,n));$('dn').value=n}}
async function oku(){try{const r=await fetch('/durum');if(r.status==401)return location.reload();D=await r.json();ciz()}catch(e){$('hal').textContent='Cihaza ulaşılamıyor';$('hal').className='e'}}
oku();setInterval(()=>document.hidden||oku(),4000);
document.querySelectorAll('[data-dur]').forEach(b=>b.onclick=()=>is('duraklat',b.dataset.dur));document.querySelectorAll('[data-kural]').forEach(b=>b.onclick=async()=>{if(await is(b.dataset.kural,$('ka').value.trim().replace(/^https?:\/\//,'').split('/')[0]))$('ka').value=''});
$('yal').onchange=ciz;$('ls').onchange=()=>$('la').hidden=!!$('ls').value;$('lb').onclick=()=>is('liste',$('ls').value||$('la').value.trim());$('dn').onchange=()=>is('dns',$('dn').value);$('sb').onclick=()=>is('sabit',D.sabit?0:1);$('syb').onclick=()=>is('sayim',D.sayim==1?0:1);$('yn').onclick=()=>is('yenidenBaslat');
$('pb').onclick=()=>is('parola',$('p2').value,{eski:$('p1').value});
$('yb').onclick=async()=>{const f=$('yd').files[0];if(!f)return de('Önce dosya seçin');de('Yükleniyor, fişi çekmeyin');const v=new FormData();v.append('f',f);const r=await fetch('/yazilim',{method:'POST',headers:{'X-Reklam':'1'},body:v}).catch(()=>0);de(r?await r.text():'Bağlantı koptu')};
</script></body></html>)HTML";
