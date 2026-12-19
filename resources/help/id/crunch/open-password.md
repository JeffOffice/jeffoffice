# Membuka buku kerja yang dilindungi kata sandi
<!-- keywords: kata sandi, sandi, dilindungi, dienkripsi, enkripsi, buka, terkunci, kata sandi salah, batal, xlsx, xls, ods, proteksi berkas, kata sandi bawaan, pribadi -->

Beberapa buku kerja dilindungi kata sandi saat disimpan: tanpa kata sandi tersebut, tidak ada program yang dapat membaca isi berkas. Ini berbeda dengan **Lindungi Lembar** dan **Lindungi Buku Kerja** (lihat [Melindungi lembar atau buku kerja](protect)), yang hanya mencegah perubahan. Buku kerja yang dilindungi kata sandi tidak dapat dibuka sama sekali sebelum kata sandinya diketik. Halaman ini menjelaskan cara membuka dan cara membuat buku kerja seperti itu.

## Membuka buku kerja

Buka berkas seperti Anda membuka berkas lain: tekan **{key:Open}**, pilih berkasnya, atau seret ke jendela. JeffCrunch melihat bahwa berkas itu dilindungi dan meminta kata sandi sebelum membaca apa pun:

1. Ketik kata sandi di kotak yang bertuliskan **Berkas ini dilindungi kata sandi.** Huruf akan tampil sebagai titik.
2. Klik **Buka**.

Jika kata sandinya tidak benar, JeffCrunch memberi tahu Anda dan meminta lagi, berapa kali pun Anda mau. Klik **Batal** untuk berhenti: tidak ada yang dibuka, dan buku kerja yang sudah terbuka tetap seperti semula. Kata sandi harus persis sama: huruf kapital, spasi, dan aksen ikut dihitung.

JeffCrunch tidak menyimpan kata sandi di mana pun. Kata sandi hanya disimpan di memori selama buku kerja terbuka, agar **Simpan** dapat melindungi berkas itu kembali, dan dihapus saat Anda menutup buku kerja. Saat Anda membuka berkas itu lagi, JeffCrunch akan meminta kata sandinya kembali.

## Berkas yang dapat dibuka

- **Buku kerja .xlsx dan .xlsm** yang dilindungi dengan salah satu dari dua cara yang digunakan program asli sejak 2007: cara yang lebih baru (kuncinya 128, 192, atau 256 bit, dan JeffCrunch juga memeriksa bahwa tidak ada yang mengubah berkas setelah dilindungi) dan cara yang lebih lama (AES dengan kunci 128, 192, atau 256 bit).
- **Buku kerja .xls** yang dilindungi dengan salah satu dari tiga cara pada format itu: pengacakan sederhana pada berkas paling lama, jenis 40-bit, dan jenis yang lebih kuat yang memakai layanan kunci milik komputer.
- **Lembar kerja .ods** yang dilindungi kata sandi, dengan ketiga cara yang ditulis program lain: yang terbaru (versi terkini mengunci seluruh berkas dengan kunci 256-bit, dan membuat kunci dari kata sandi dengan metode yang sengaja dibuat lambat dan memakai banyak memori, sehingga membuka berkas seperti itu memerlukan waktu sedikit lebih lama), jenis 256-bit dari versi sebelumnya, dan jenis yang paling lama.

Berkas .xls yang lebih lama memiliki batasan pada kata sandinya. Pengacakan sederhana pada berkas paling lama hanya memakai 15 karakter pertama sebuah kata sandi dan hanya dapat memuat huruf, angka, dan tanda dari kumpulan karakter Eropa Barat (Latin-1): kata sandi dengan huruf lain (misalnya Yunani atau Tionghoa) tidak akan pernah diterima sebagai benar di sana. Jenis 40-bit menerima huruf apa pun, tetapi hanya 16 karakter pertama. JeffCrunch menulis salinan .xls dengan kata sandi dalam jenis yang lebih kuat (yang memakai layanan kunci milik komputer, dengan kunci 128-bit), karena dua jenis lainnya lebih lemah. Jenis ini memakai 255 karakter pertama kata sandi, yang dapat berupa huruf apa pun.

Beberapa berkas dikunci dengan kata sandi yang diketahui semua orang, agar dapat dibuka siapa pun tetapi tidak diubah secara tidak sengaja. JeffCrunch membuka berkas seperti itu tanpa bertanya.

## Saat berkas tidak dapat dibuka

- **"Kata sandi tidak benar."** Kata sandi yang Anda ketik bukan kata sandi yang dipakai untuk melindungi berkas. Coba lagi dengan cermat memperhatikan huruf kapital dan spasi; JeffCrunch tidak dapat memulihkan kata sandi yang hilang.
- **"Berkas ini dilindungi dengan cara yang tidak dapat dibuka program ini."** Berkas dikunci oleh sesuatu selain kata sandi (misalnya kunci yang tersimpan dalam sertifikat), atau dalam bentuk yang tidak dibaca JeffCrunch.
- **"Perlindungan kata sandi berkas ini meminta lebih banyak memori atau waktu daripada yang diizinkan program ini, sehingga berkas tidak dibuka."** Berkas dari versi terbaru program yang membuatnya menetapkan berapa banyak memori dan waktu yang dipakai untuk memeriksa kata sandi. JeffCrunch menerima hingga sepuluh kali lipat dari yang ditetapkan program pembuatnya (640 MiB memori), agar berkas yang dibuat untuk menyita komputer Anda tidak dapat berhasil. Berkas yang dibuat program itu sendiri berada jauh di bawah batas tersebut.
- **"Berkas rusak, atau diubah setelah dilindungi."** Kata sandinya benar, tetapi isi berkas tidak sama dengan yang dikunci: berkas terpotong, rusak, atau diubah program lain. Salin ulang dari aslinya.

## Menyimpan dengan kata sandi

Klik **Berkas**, lalu **Lindungi dengan Kata Sandi** (atau **Tinjau > Lindungi dengan Kata Sandi**), ketik kata sandi dua kali, dan klik **Lindungi**. Buku kerja akan ditulis dalam keadaan terlindungi saat Anda menyimpannya berikutnya: siapa pun yang membuka berkas harus mengetik kata sandinya. Untuk mengganti kata sandi, pilih perintah yang sama dan ketik kata sandi baru; untuk menghapusnya, klik **Hapus Kata Sandi**, lalu simpan.

Buku kerja yang Anda buka dengan kata sandi tetap menyimpannya selama terbuka, sehingga **Simpan** menulis berkas dalam keadaan terlindungi lagi dengan kata sandi yang sama. JeffCrunch hanya menyimpan kata sandi di memori hingga Anda menutup buku kerja, lalu menghapusnya. Berkas yang Anda buka dengan kata sandi tidak akan menjadi tidak terlindungi secara tidak sengaja: salinan yang disimpan sebagai berkas .xls dilindungi dengan kata sandi yang sama dalam cara .xls yang lebih kuat, dan salinan yang disimpan sebagai .ods atau .ots dilindungi dengan cara yang dijelaskan standar OpenDocument, sehingga program lain yang mengikuti standar tersebut dapat membuka salinan itu dengan kata sandi. Salinan teks biasa tidak dapat dilindungi, sehingga JeffCrunch akan memberi tahu Anda terlebih dahulu bahwa salinan itu tidak akan terlindungi, dan Anda dapat membatalkannya.

Gunakan kata sandi yang panjang, dan simpan di tempat yang aman: tidak ada seorang pun, termasuk kami, yang dapat membuka berkas tanpa kata sandi tersebut.
