# İşletim Sistemleri Projeleri

[![build](https://github.com/RdvnUmt/os-projects/actions/workflows/build.yml/badge.svg)](https://github.com/RdvnUmt/os-projects/actions/workflows/build.yml)

İşletim sistemleri dersi için C ile yazdığım üç Linux programı (2025).

| Proje | Ne yapıyor? | Kullanılan konular |
|---|---|---|
| [database-service](database-service) | Metin dosyasında paralel arama yapar, sonucu nota göre sıralar | `fork`, `pipe`, `mmap`, `dup2`, `execvp` |
| [process-scheduler](process-scheduler) | Öncelikli CPU zamanlayıcısını simüle eder | iş parçacıkları, mutex, G/Ç kuyruğu, yaşlandırma |
| [ferry-cross](ferry-cross) | Beş arabalık bir feribotu ve arabaları eşzamanlı çalıştırır | iş parçacıkları, semafor, mutex |

Her klasörde `make` ile derlenir. Linux ve gcc gerekir.

## database-service

```bash
./database_service input.txt output.txt 4 Computer-Science
```

Bağımsız değişkenler: girdi dosyası, çıktı dosyası, arama yapacak süreç sayısı, aranan kelime.

```
girdi (mmap) ─┬─ arayıcı 1 ─┐
              ├─ arayıcı 2 ─┼─ boru ── sort -k5 -n ── output.txt ── wc -l
              └─ arayıcı N ─┘
```

Dosya belleğe eşlenir ve satırlar süreçlere eşit bölünür. Her süreç kendi satırlarında büyük/küçük harfe bakmadan arar ve eşleşenleri ortak boruya yazar. `sort` sonucu beşinci sütuna (nota) göre dizer, `wc` satır sayısını ekrana yazar. `input.txt` içindeki isimler örnek veridir.

## process-scheduler

```bash
./process_scheduler processes.txt
```

Girdinin her satırı bir süreçtir: `PID, geliş zamanı, toplam CPU süresi, CPU dilimi, G/Ç süresi, öncelik`. Küçük sayı yüksek öncelik demektir.

- En yüksek öncelikli süreç seçilir. Eşitlikte kalan süresi kısa olan öne geçer.
- CPU dilimi biten süreç G/Ç için bekler. Bekleyenleri ayrı bir iş parçacığı takip eder.
- Hazır kuyruğunda her 100 ms bekleyen sürecin önceliği bir artar (yaşlandırma). Böylece düşük öncelikli süreçler aç kalmaz.

```
[Clock: 0] PID 1 arrived
[Clock: 0] PID 1 moved to READY queue
[Clock: 0] Scheduler dispatched PID 1 (Pr: 2, Rm: 100) for 25 ms burst
...
[Clock: 25] PID 1 blocked for I/O for 5 ms
[Clock: 25] Scheduler dispatched PID 2 (Pr: 1, Rm: 30) for 10 ms burst
```

## ferry-cross

```bash
./ferry_cross
```

Arabalar 0–1 saniyelik rastgele aralıklarla gelir, her biri ayrı bir iş parçacığıdır. Feribot beş araba binince kalkar, üç saniye sonra karşıya varır ve herkes inmeden yeni araba almaz. Binme, dolma, inme ve boşalma dört semaforla sıralanır. Program 60 saniye çalışır.

```
[Clock : 2.2798] Car 5 entered the ferry
[Clock : 2.2798] Ferry leaves the dock
[Clock : 5.2799] Ferry arrives to new dock
[Clock : 5.2800] Car 1 left the ferry
```
