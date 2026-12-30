# Lindungi dokumen dan kunci pelacakan
<!-- keywords: lindungi, proteksi, batasi pengeditan, hanya baca, kata sandi, password, kunci pelacakan, opsi lacak perubahan, nama pengguna, inisial, perubahan yang dilacak saja, komentar saja, hentikan proteksi, lindungi dokumen, isi formulir -->

Proteksi membatasi apa saja yang dapat dilakukan orang dalam dokumen. Alat-alat ini ada di tab **Tinjau**.

## Batasi pengeditan

1. Klik **Batasi Pengeditan** dalam grup **Lindungi**.
2. Pilih apa yang boleh dilakukan orang:
   - **Tanpa perubahan (hanya baca)**: teks tidak dapat diubah.
   - **Perubahan yang dilacak**: orang dapat mengedit, tetapi setiap suntingan dilacak, dan Lacak Perubahan tidak dapat dinonaktifkan.
   - **Komentar**: orang dapat menambahkan komentar, tetapi tidak dapat mengubah teks.
   - **Mengisi formulir**: teks hanya dapat dibaca, tetapi orang dapat mengisi bidang formulir yang ada di dalamnya.
3. Ketik kata sandi, dua kali. Anda boleh mengosongkan kata sandi. Dalam hal itu, siapa pun dapat menghentikan proteksi.
4. Klik **Mulai Menerapkan**.

Bilah judul kemudian menampilkan "Dilindungi". Untuk menghentikan, klik **Batasi Pengeditan** lagi, lalu **Hentikan Proteksi**. Ketik kata sandi jika ada.

### Biarkan sebagian bagian terbuka untuk semua orang

Dengan **Tanpa perubahan (hanya baca)** atau **Komentar** dipilih, Anda dapat membiarkan sebagian teks tetap terbuka. Pilih teks, klik **Batasi Pengeditan**, lalu klik **Biarkan Pilihan Terbuka**. Bagian tersebut diberi warna hijau sampai Anda mulai menerapkan. Setelah proteksi aktif, siapa pun dapat mengubah bagian itu, dan tidak ada yang lain. Untuk menutup bagian, letakkan kursor di dalamnya, klik **Batasi Pengeditan**, lalu klik **Tutup Bagian Ini**. Bagian harus berada di teks utama, tidak boleh membentang dari satu sel tabel ke sel lain, dan tidak boleh tumpang tindih dengan bagian lain.

Kata sandi membantu mencegah orang yang jujur mengubah dokumen secara tidak sengaja. Kata sandi bukan keamanan yang kuat. Jangan menggunakan proteksi untuk menyembunyikan informasi pribadi.

Kata sandi disimpan dalam berkas sebagai angka acak, disebut hash. Kata sandi itu sendiri tidak pernah disimpan. Jika Anda lupa, JeffWrite tidak dapat mengembalikannya.

## Isi formulir

Dokumen dapat memiliki bidang formulir: kotak untuk diketik, kotak centang, dan daftar untuk dipilih. JeffWrite mengisinya, tetapi tidak menambahkan bidang baru.

- **Ketik di bidang.** Klik bidang itu lalu ketik. Bidang dapat membatasi jumlah huruf, mengubah teks menjadi huruf kapital, atau hanya menerima angka dan tanggal. JeffWrite mengikuti aturan itu saat Anda mengetik, menempel, atau memasukkan teks dengan metode input. Teks tempelan yang dipotong agar muat tetap mempertahankan huruf-huruf pertamanya. Pemisah baris dalam teks tempelan menjadi spasi. Pemisah baris yang sudah ada di dalam bidang tetap dipertahankan, kecuali Anda memilihnya dan menimpanya dengan ketikan, dan pengetikan tidak pernah menambahkan pemisah baris. Angka atau tanggal diberi format yang telah ditetapkan saat Anda meninggalkan bidang: tekan Tab, tekan Enter, klik di tempat lain, pindah dengan tombol panah, simpan, atau cetak.
- **Centang kotak.** Klik kotaknya, atau pindah ke kotak itu lalu tekan Spasi.
- **Pilih dari daftar.** Klik daftarnya, atau pindah ke daftar itu lalu tekan Enter. Kemudian pilih entri. Menekan sebuah huruf akan memilih entri berikutnya yang diawali huruf tersebut.
- **Pindah antarbidang.** Saat dokumen dilindungi untuk mengisi formulir, tekan Tab atau Enter untuk pindah ke bidang berikutnya, dan Shift+Tab untuk kembali. Di dokumen mana pun, Enter di dalam bidang tidak memulai paragraf baru. Hanya bidang yang dapat diubah. Bagian dokumen yang dikecualikan dari proteksi oleh pembuat formulir juga dapat diubah; di sana Tab berfungsi sebagai tombol biasa, dan Ganti Semua hanya mengubah yang cocok di bagian tersebut, memberi tahu berapa banyak yang tidak diganti, dan menyatakan bahwa teks di header, footer, catatan, dan kotak teks dibiarkan apa adanya. Apa pun yang Anda ketik, tempel, seret, atau koreksi diperiksa berdasarkan tempat hasilnya akan muncul, bukan berdasarkan posisi kursor. Gambar, bentuk, dan tabel dapat ditambahkan dan diubah pada bagian yang dikecualikan dari proteksi, seperti dalam dokumen mana pun, dan tidak diubah di bagian lain.
- **Batalkan.** Tekan Urungkan. Huruf yang Anda ketik dalam satu bidang dihitung sebagai satu langkah. Urungkan membatalkan langkah-langkah yang dibuat sejak proteksi dimulai, yaitu isian Anda dan perubahan Anda pada bagian yang dikecualikan dari proteksi, dan tidak membatalkan apa pun dari sebelumnya.

Bidang yang dinonaktifkan dalam formulir, atau bidang yang dihitung sendiri oleh formulir, tidak dapat diisi. Di dokumen mana pun, tanda awal, akhir, dan tanda lain pada bidang tidak pernah dihapus sedikit demi sedikit: pilih seluruh bidang untuk menghapusnya. Bidang dalam dokumen yang hanya dapat dibaca, atau yang terbuka hanya untuk komentar, juga tidak dapat diisi. Dengan Lacak Perubahan aktif pada dokumen yang tidak dilindungi, apa yang Anda ketik dalam bidang teks menjadi perubahan yang dilacak, dan panjang teks terpanjang serta huruf kapital pada bidang tersebut tidak diberlakukan.

## Kunci pelacakan

Klik **Opsi Pelacakan**, lalu **Kunci Pelacakan**. Setiap perubahan mulai saat itu akan dilacak. Tidak seorang pun dapat menonaktifkan Lacak Perubahan, atau menerima dan menolak perubahan, tanpa kata sandi. Ini sama dengan melindungi dokumen untuk perubahan yang dilacak.

## Ubah nama Anda pada perubahan

Klik **Opsi Pelacakan**, lalu **Opsi Lacak Perubahan**. Ketik nama Anda dan inisial Anda. Keduanya akan tercantum pada perubahan dan komentar yang Anda buat setelah itu.
