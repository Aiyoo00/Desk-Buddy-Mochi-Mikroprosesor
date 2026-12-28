# Desk Buddy Mochi — STM32F411CEU6 (Mikroprosesor dan Antarmuka)

**Desk Buddy Mochi** adalah sistem tertanam pendamping meja interaktif berbasis mikrokontroler **STM32F411CEU6 (ARM Cortex-M4F Black Pill)** yang dirancang untuk **Tugas Besar Mata Kuliah Mikroprosesor dan Antarmuka** (Program Studi S1 Teknik Komputer, Fakultas Teknik Elektro, Universitas Telkom).

Proyek ini mendemonstrasikan integrasi serentak tujuh subsistem periferal STM32F411 bebas konflik — **`I2C1`**, **`I2S2` + `DMA1_Stream3`**, **`TIM1` Quadrature Encoder**, **`TIM2` Input Capture**, **`TIM3` PWM**, **`USB OTG FS CDC`**, serta **`RTC` Internal + Flash *Sector 7*** — di atas arsitektur *superloop* *non-blocking* dan sistem interupsi NVIC dengan beban CPU ISR `< 1,01%`.

---

## Prototipe Perangkat Keras

| Rakitan Perangkat Keras | Tampilan Aktif OLED SSD1306 |
| :---: | :---: |
| ![Rakitan Hardware Desk Buddy Mochi](Photo/Deskbud2.jpeg) | ![Desk Buddy Mochi Aktif](Photo/Deskbud1.jpeg) |

---

## 1. Arsitektur Mikrokontroler & Pohon *Clock* (RCC)

Mikrokontroler `STM32F411CEU6` (`512 KB` Flash, `128 KB` SRAM, `FPU` presisi tunggal) dikonfigurasi pada **`SYSCLK = 96 MHz`** (bukan 100 MHz) agar keluaran `PLLQ` menghasilkan *clock* **`USB OTG FS = 48,00 MHz`** secara eksak tanpa galat:

- **Main PLL (`HSE = 25 MHz`):** `PLLM = 25` (`1 MHz`) → `PLLN = 192` (`VCO = 192 MHz`) → `PLLP = /2` (**`SYSCLK = HCLK = APB2 = 96 MHz`**), `PLLQ = /4` (**`USB = 48,00 MHz`**).
- **Bus APB1:** `PPRE1 = /2` → **`PCLK1 = 48 MHz`** (`I2C1`), sedangkan **`APB1 Timers = 2 × PCLK1 = 96 MHz`** (`TIM2`, `TIM3`).
- **Flash Wait States:** `FLASH_ACR.LATENCY = 3` (`PWR_REGULATOR_VOLTAGE_SCALE1` @ 3,3 V).
- **PLLI2S Audio:** `PLLI2SM = 25`, `PLLI2SN = 192`, `PLLI2SR = /4` → **`I2S2CLK = 48,00 MHz`** (`I2SDIV = 23`, `ODD = 1` → `f_s = 15.957,45 Hz`, galat `-0,26%`).
- **RTC Internal (`LSI ~32 kHz`):** `AsynchPrediv = 127`, `SynchPrediv = 249` (`128 × 250 = 32.000 Hz → 1 Hz`), *Backup Register* `RTC_BKP_DR0 = 0x32F2`.

![Diagram Pohon Clock STM32F411CEU6](Docs/clock_tree_stm32f411.png)

---

## 2. Diagram Blok & Skematik Pengkabelan

![Diagram Blok Arsitektur Sistem](Docs/blok_arsitektur_sistem.png)

![Diagram Skematik Pengkabelan Lengkap Desk Buddy Mochi](Docs/skematik_desk_buddy_mochi.png)

### Pemetaan Pin Lengkap STM32F411CEU6 (17 Pin Aktif, Bebas Konflik)

| Pin STM32 | Terhubung ke | Fungsi Sinyal | Periferal / AF & Konfigurasi Register |
| :--- | :--- | :--- | :--- |
| **`PA0`** | HC-SR04 `TRIG` | Pulsa pemicu ultrasonik `~12 µs` | GPIO Output *Push-Pull* (`MODER=01`) |
| **`PA1`** *(FT)* | HC-SR04 `ECHO` | Tangkapan lebar pulsa pantulan | `TIM2_CH2` (`AF1`), Input Capture, `PSC=99` (`960 kHz`) |
| **`PA6`** | Passive Buzzer `(+)` | Keluaran gelombang PWM audio | `TIM3_CH1` (`AF2`), PWM Mode 1, `PSC=99` (`960 kHz`) |
| **`PA8`** *(FT)* | KY-040 `CLK` | Kanal A *Quadrature Encoder* | `TIM1_CH1` (`AF1`), `SMS=0b011` (`TI12`), Pull-Up |
| **`PA9`** *(FT)* | KY-040 `DT` | Kanal B *Quadrature Encoder* | `TIM1_CH2` (`AF1`), `IC1F=IC2F=15`, Pull-Up |
| **`PA10`** *(FT)* | KY-040 `SW` | Tombol tekan kenop (aktif LOW) | GPIO Input, Pull-Up (polling `SysTick` 1 ms, *debounce* 15 ms) |
| **`PA11` / `PA12`** | USB-C `D-` / `D+` | Virtual COM Port (`COM6`) | `USB_OTG_FS` (`AF10`), `48,00 MHz` |
| **`PA13` / `PA14`** | ST-Link `SWDIO`/`SWCLK` | Pemrograman & *debugging* | SYS `SWD` (`AF0`) |
| **`PB5`** *(FT)* | TTP223 `I/O` | Sensor sentuh kapasitif (aktif HIGH) | GPIO Input, Pull-Down (`SysTick` 1 ms: *tap* & *hold* ≥ 700 ms) |
| **`PB6` / `PB7`** *(FT)* | OLED `SCL` / `SDA` | Layar `SSD1306` 128×64 (`0x3C`) | `I2C1` (`AF4`), Open-Drain, *Fast Mode* 400 kHz (`CCR=40`, `TRISE=15`) |
| **`PB12`** *(FT)* | INMP441 `WS` | *Word Select* kanal kiri/kanan | `I2S2_WS` (`AF5`), Master RX |
| **`PB13`** *(FT)* | INMP441 `SCK` | *Serial Clock* bit audio | `I2S2_CK` (`AF5`), Master RX |
| **`PB15`** *(FT)* | INMP441 `SD` | Data audio 24-bit (MSB dulu) | `I2S2_SD` (`AF5`) + `DMA1_Stream3_Ch0` Circular |
| **`PH0` / `PH1`** | Kristal 25 MHz *on-board* | Sumber *clock* eksternal `HSE` | RCC `HSE` → Main PLL & PLLI2S |

> **Peringatan Tegangan:** Modul `INMP441` wajib dicatu **`3,3 V`** (batas absolut 3,63 V, tidak toleran 5 V) dengan pin **`L/R` diikat ke `GND`** (kanal kiri). Hanya `HC-SR04` yang dicatu `5 V` (`VBUS`).

---

## 3. Perancangan Antarmuka Periferal, Timing & Interupsi (RM0383)

![Diagram Pewaktuan I2S/DMA, I2C1, dan TIM2 Input Capture](Docs/timing_i2s_i2c_tim2.png)

### Ringkasan Konfigurasi Register Kunci
1. **`I2C1` Fast Mode 400 kHz (`OLED SSD1306`):** `PCLK1 = 48 MHz`, `DUTY = 0` (`2:1`) → `I2C1->CR2.FREQ = 48 (0x30)`, `I2C1->CCR = 0x8028` (`CCR = 40`), `I2C1->TRISE = 15 (0x0F)`. Pembaruan 1.024 *byte* `GDDRAM` selesai dalam `≈ 24 ms`; modul `MochiMenu` memakai bendera `s_dirty` agar bus I2C hanya diakses saat tampilan berubah.
2. **`I2S2` + `DMA1_Stream3_Ch0` (`INMP441`):** Format Philips 24-bit dalam bingkai 32-bit stereo (`4 half-word/sampel`), mode *Circular Double-Buffering* (`DMA1_S3NDTR = 1024` *half-word*, IRQ *Half-Transfer* dan *Transfer-Complete* tiap **8,0 ms** = 128 sampel mono). Dilengkapi *pre-roll ring buffer* 4 blok (`32 ms`) + konfirmasi *onset* 2 blok (`> 1.350` & `> 675`), gerbang energi (`mean_sq ≥ 140²`), serta *watchdog* `mean_sq > 80.000.000` untuk pemulihan otomatis (`I2S2_RestartDMA()`) apabila terjadi pergeseran *half-word*.
3. **`TIM1` Quadrature Encoder (`KY-040`) & `SysTick` 1 ms (`PA10`, `PB5`):** `TIM1_SMCR.SMS = 0b011` (`TI12`, 4 hitungan/*detent*), filter masukan maksimum (`CKD = DIV4`, `IC1F = IC2F = 15`), serta *settling* 120 ms di `mochi_input.c`. Tombol `SW` (`PA10`) dan sensor sentuh `TTP223` (`PB5`) dicuplik tiap 1 ms di `SysTick_Handler` → `MochiInput_Tick1ms()` dengan *debounce* **15 ms** dan deteksi *hold* **≥ 700 ms**.
4. **`TIM2` Input Capture (`HC-SR04`):** `PSC = 99` (`960 kHz`, `1 tick = 1,0417 µs`, rentang maks. `68,27 ms`). Mengukur lebar pulsa `ECHO` secara perangkat keras via `TIM2->CCR2` dengan *toggle* polaritas tepi naik/turun (`dist_cm = diff / 55,68`), *polling* tiap 80 ms, dan tapis EMA untuk deteksi hadir (`< 75 cm`), lambaian (`< 22 cm`), jarak mata terlalu dekat (`< 13 cm`), dan tidur (`≥ 95 cm`).
5. **`TIM3` PWM (`Passive Buzzer`):** `PSC = 99` (`960 kHz`), `PWM Mode 1`, siklus tugas 50% (`ARR = (960.000 / f_nada) - 1`, `CCR1 = ARR / 2`) untuk 12 kategori efek suara (260–2.349 Hz) disertai *auto-mute* mikrofon otomatis.
6. **Flash Internal *Sector 7* (`0x08060000`, 128 KB) & `RTC` Internal:** Menyimpan hingga 10 jadwal pengingat berkategori (*Minum Air*, *Istirahat*, *Rapat*, *Belajar*). Selama *sector erase*, `I2S2` DMA dihentikan penuh (`HAL_I2S_DMAStop()`) lalu diinisialisasi ulang (`I2S2_RestartDMA()`) agar tidak terjadi pergeseran bingkai DMA.

### Manajemen Prioritas NVIC & Keamanan ISR

| Vektor Interupsi | Prioritas NVIC | Interval / Pemicu | Estimasi Durasi | Beban CPU (@ 96 MHz) |
| :--- | :---: | :--- | :--- | :---: |
| `DMA1_Stream3_IRQn` | `0` (Tertinggi) | Tiap `8,00 ms` (HT & TC) | `< 60 µs` | `< 0,75%` |
| `TIM2_IRQn` | `0` (Tertinggi) | Tepi naik & turun `ECHO` (tiap `80 ms`) | `< 3 µs` | `< 0,01%` |
| `OTG_FS_IRQn` | `0` (Tertinggi) | Event transaksi USB CDC | Singkat (salin ≤ 32 B) | `< 0,05%` |
| `SysTick_IRQn` | `15` (Terendah) | Tiap `1,00 ms` (`HAL_IncTick` + `MochiInput_Tick1ms`) | `< 2 µs` | `< 0,20%` |

![Flowchart ISR Sistem](Docs/flowchart_isr.png)

![State Machine Terpadu](Docs/state_machine_terpadu.png)

---

## 4. Fitur Interaksi Fisik & Suara

- **Kontrol Fisik Senyap (`KY-040` + `TTP223`):**
  - **Putar `KY-040` saat *idle*:** mengganti 8 ekspresi wajah Mochi selama 4 detik.
  - **Sentuh singkat `TTP223` (`PB5`):** mengelus Mochi (ekspresi `COZY` + SFX bahagia).
  - **Klik `KY-040` (`PA10`) atau tahan `TTP223` ≥ 700 ms:** membuka **Menu Mochi** di OLED (*Fokus 25 Menit*, *Atur Jam*, *Tambah Jadwal*, *Hapus Jadwal*, *Keluar*). Selama menu terbuka, mikrofon otomatis dibisukan agar klik mekanis tidak memicu audio.
- **Perintah Suara Luring (24 Kosakata Bahasa Indonesia):** berjalan 100% *offline* di atas buffer `I2S2` + `DMA1_Stream3` dengan memanfaatkan FPU Cortex-M4F (`mochi_ai.c`).
- **Sinkronisasi Jam Otomatis (Opsional via USB CDC):** jalankan `Python/sync_rtc.py` di PC untuk menyinkronkan `RTC` internal STM32 ke waktu global NTP (WIB) secara otomatis setiap kali papan menyala (`[MOCHI] REQ_TIME` ↔ `T HH MM SS`).

---

## 5. Struktur Direktori

```text
Desk-Buddy-Mochi-Mikroprosesor/
├── README.md
├── .gitignore
├── Docs/                              # Diagram skematik, clock tree, timing I2S/I2C/TIM2, flowchart, state machine
├── Photo/                             # Foto rakitan hardware (Deskbud2.jpeg) & prototipe aktif (Deskbud1.jpeg)
├── DeskBuddy_Mochi/                   # Proyek STM32CubeIDE (STM32F411CEU6)
│   ├── DeskBuddy_Mochi.ioc            # Konfigurasi STM32CubeMX (Clock 96 MHz, I2C1, I2S2, DMA1, TIM2/3, RTC, USB)
│   ├── STM32F411CEUX_FLASH.ld         # Linker script (Flash 512 KB, SRAM 128 KB, Stack 4 KB, Heap 4 KB)
│   ├── Core/
│   │   ├── Inc/                       # main.h, mochi_input.h, mochi_menu.h, mochi_oled.h, mochi_sound.h, mochi_ai.h, model_gnb.h
│   │   └── Src/
│   │       ├── main.c                 # Inisialisasi RCC/periferal, superloop non-blocking, VAD DMA, HC-SR04, Flash Sector 7
│   │       ├── mochi_input.c          # TIM1 Quadrature Encoder (PA8/PA9) & SysTick 1 ms debounce (PA10, PB5)
│   │       ├── mochi_menu.c           # State machine & renderer menu OLED (s_dirty)
│   │       ├── mochi_oled.c           # Driver SSD1306 I2C1 400 kHz & 11 ekspresi wajah
│   │       ├── mochi_sound.c          # Generator PWM TIM3_CH1 (12 kategori SFX + auto-mute mic)
│   │       ├── mochi_ai.c             # Pemrosesan audio & klasifikasi perintah suara luring di Cortex-M4F
│   │       ├── stm32f4xx_it.c         # Handler ISR (SysTick, DMA1_Stream3, TIM2, OTG_FS)
│   │       └── stm32f4xx_hal_msp.c    # Konfigurasi clock/GPIO/DMA/NVIC tingkat MSP
│   └── USB_DEVICE/App/usbd_cdc_if.c   # Antarmuka USB Virtual COM Port
└── Python/                            # Utilitas PC (sinkronisasi NTP, monitor log serial, perekaman dataset mandiri)
    ├── sync_rtc.py                    # Sinkronisasi otomatis RTC STM32 ke NTP & pemantau log COM6
    ├── record_dataset.py              # Utilitas perekaman audio via USB CDC (dataset pribadi tidak disertakan)
    ├── requirements.txt               # numpy, pyserial
    └── dataset/README.md              # Panduan merekam dataset sendiri
```

---

## 6. Panduan Build, Flash & Pengoperasian

1. **Buka Proyek di STM32CubeIDE:** pilih `File → Open Projects from File System...` lalu arahkan ke folder `DeskBuddy_Mochi/`.
2. **Refresh & Build:** tekan `F5` pada *Project Explorer* agar seluruh berkas termasuk `mochi_input.c` dan `mochi_menu.c` terindeks, lalu klik **Build (`Ctrl + B`)**.
3. **Flash ke STM32F411CEU6:** hubungkan ST-Link V2 (`SWDIO → PA13`, `SWCLK → PA14`, `GND`, `3,3 V`) lalu klik **Run (`F11`)**.
4. **Sinkronisasi Jam & Monitor Serial (Opsional):** hubungkan USB-C ke PC, lalu jalankan:
   ```powershell
   pip install -r Python/requirements.txt
   python Python/sync_rtc.py
   ```

> **Catatan Privasi Audio:** Folder `Python/dataset/` sengaja dikosongkan dari file `.wav` pribadi. Bobot perintah suara bawaan sudah tersedia di `DeskBuddy_Mochi/Core/Inc/model_gnb.h` agar firmware langsung dapat di-*build* dan di-*flash*, atau pengguna dapat merekam suara sendiri menggunakan `Python/record_dataset.py`.
