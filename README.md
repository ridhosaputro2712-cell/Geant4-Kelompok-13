# Project 13 — Electromagnetic Shower in Lead

## Tujuan
Memvisualisasikan kaskade elektron-foton dalam timbal melalui bremsstrahlung dan pair production, serta menghitung distribusi deposisi energi, jumlah elektron/positron/foton sekunder dan posisi shower maximum.

## Model
- Geant4 11.4.x; Ubuntu 24.04 WSL2, Qt/OpenGL untuk visualisasi.
- Material G4_Pb (NIST); blok 20 × 20 × 20 cm, tanpa celah, 40 lapisan scoring setebal 5 mm sepanjang +z. Dunia vakum G4_Galactic, 60 × 60 × 60 cm. Kedalaman nol = permukaan masuk Pb.
- Satu elektron per event, energi kinetik 1 GeV, arah +z, mulai 1 mm sebelum permukaan masuk, tepat di pusat lateral.
- Physics list FTFP_BERT dengan G4EmStandardPhysics_option4, production range cut 0,1 mm. Mode serial untuk CSV yang konsisten.
- Seed tetap; 1000 event statistik dan 1 event visualisasi. Hasil statistik tidak dicampur dengan visualisasi. Uji cepat 3 event.

## Menjalankan di Ubuntu
Setelah Geant4 selesai compile, install dengan `cmake --install ~/Geant4/build` dan cek `source ~/Geant4/install/bin/geant4.sh; geant4-config --version`.
Ekstrak folder project ke direktori home Linux (bukan /mnt/c), lalu:

```bash
cd ~/Geant4/projects/Geant4_EMShower_Kelompok13
bash build.sh
bash run.sh smoke
bash run.sh batch
bash run.sh vis
```

`smoke` menguji program dan output dengan 3 event; tidak untuk kesimpulan statistik. `batch` menghasilkan statistik 1000 event; `vis` membuka GUI dengan satu shower. Untuk event baru di GUI: `/run/beamOn 1` (setiap run menghasilkan CSV bernomor berbeda). Warna cyan = e-, merah = e+, hijau = gamma. Geometri Pb ditampilkan sebagai wireframe agar jejak tidak tertutup. Untuk melihat lapisan, gunakan `/vis/geometry/set/visibility LeadLayer true` dan `/vis/viewer/rebuild` (lapisan akan menambah banyak garis).

Buka hasil di Windows Explorer dari Ubuntu: `explorer.exe .` (di folder project), lalu buka `results` dan folder batch terbaru. SVG dapat dibuka di browser. Jika GUI gagal akibat WSLg, batch tidak membutuhkan jendela dan tetap dapat dijalankan; pastikan WSLg tersedia dan variabel DISPLAY terisi. Jika driver OGLSQt tidak tersedia, periksa daftar driver dari log Geant4 dan ubah `/vis/open OGLSQt` sesuai driver Qt yang terpasang. Jangan mengubah gun jika menggunakan analisis bawaan (asumsi 1 GeV dan satu elektron).

## Output
Setiap eksekusi membuat direktori hasil baru dengan timestamp dan suffix unik.
- `events_run0.csv`: total deposit MeV dan jumlah sekunder per event.
- `layers_run0.csv`: deposit dan jumlah sekunder per event per lapisan, termasuk lapisan bernilai nol.
- `depth_profile.csv`: rata-rata dan standard error of the mean (SEM) tiap skor per lapisan.
- `shower_profile.svg`: dua grafik (deposisi energi vs kedalaman; tiga jenis sekunder vs kedalaman), error bar SEM dan penanda shower maximum.
- `summary.txt`: posisi maksimum, total deposit, jumlah sekunder total dan rata-rata per event, pembanding teori, validasi data.
- `simulation.log`: log Geant4.

## Metode dan interpretasi
Deposisi dihitung menggunakan GetTotalEnergyDeposit() pada setiap step di lapisan Pb (tidak menghitung energi kinetik partikel keluar sebagai deposit). Jumlah sekunder dihitung menggunakan GetSecondaryInCurrentStep() untuk produk baru dari setiap step dalam Pb, bukan jumlah step dan bukan jumlah partikel yang melintasi bidang. Secondary count bergantung pada production cuts; energi proses di bawah cut dapat dicatat sebagai deposit lokal. Posisi shower maximum diambil dari pusat bin dengan deposisi energi rata-rata tertinggi, dengan resolusi kedalaman 5 mm (setengah bin 2,5 mm; bukan confidence interval). Ketidakpastian statistik tiap bin dilaporkan sebagai SEM. Nilai pembanding teoritis untuk elektron: t_max ≈ X0[ln(E/Ec) - 0,5], dengan X0 = 0,5612 cm dan Ec = 7,43 MeV (PDG), sekitar 2,47 cm. Nilai simulasi harus diperoleh dari run, bukan diasumsikan sama dengan teori.

Referensi:
- Geant4 Basic Examples (B4): https://geant4.web.cern.ch/documentation/dev/bfad_html/ForApplicationDevelopers/Examples/BasicCodes.html
- Geant4 Tracks and steps: https://geant4.web.cern.ch/documentation/dev/faq_html/FAQ/tracksAndSteps.html
- Geant4 Installation Guide: https://geant4.web.cern.ch/documentation/dev/ig_html/InstallationGuide/
- PDG lead properties: https://pdg.lbl.gov/2025/AtomicNuclearProperties/HTML/lead_Pb.html

## Hasil kelompok 13
Data aktual dari satu batch 1000 event (29 November 2026) disertakan dalam `sample_results/`. Folder `results/` dihasilkan kembali saat menjalankan program dan tidak dilacak Git.

- Rata-rata deposisi energi Pb: 990,9641 ± 0,5310 MeV/primer (SEM).
- Maksimum deposisi rata-rata: 2,25 cm; 115,3149 ± 1,1793 MeV/primer per lapisan.
- Elektron sekunder: 1.686.190; positron: 61.563; foton: 1.220.587.

Data di atas berasal dari arsip hasil run yang diunggah oleh kelompok; bukan data sintetis. Analisis dapat diulang dengan `python3 analyze.py sample_results --expected 1000` (menulis ulang ringkasan dan grafik). Visualisasi Qt masih dapat didominasi foton.
