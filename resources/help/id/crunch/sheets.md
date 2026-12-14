# Mengerjakan lembar

<!-- keywords: lembar, sheet, tab, tab lembar, tambah, sisipkan, lembar baru, hapus, hapus lembar, ganti nama, nama, pindahkan, salin, duplikat, urutkan ulang, seret, sembunyikan, tampilkan, perlihatkan, warna tab, warna, pilih beberapa lembar, Shift+F11, #REF!, referensi 3-D, Pindahkan atau Salin -->

Buku kerja terdiri dari **lembar**, dan **tab** di bagian bawah jendela adalah nama-namanya. Klik tab untuk menampilkan lembar tersebut. Setiap perubahan di bawah ini adalah satu langkah yang dapat Anda urungkan dan disimpan dalam buku kerja.

## Menambahkan lembar

- Klik tombol **+** di sebelah kanan tab terakhir untuk menambahkan lembar di akhir.
- Tekan **Shift+F11**, atau gunakan **Beranda > Sisipkan > Sisipkan Lembar**, untuk menambahkan lembar di depan lembar yang sedang Anda lihat.

Lembar baru kosong, memiliki nama berikutnya yang belum dipakai (Sheet4, Sheet5, dan seterusnya), dan langsung terbuka. Sebuah buku kerja dapat memiliki hingga 1.000 lembar; jika sudah mencapai batas itu, JeffCrunch memberi tahu dan tidak menambahkan lembar, karena berkas dengan lebih banyak lembar bukan berkas yang dapat dibukanya.

## Mengganti nama lembar

**Klik dua kali** tab, ketik nama baru, lalu tekan **Enter** (**Esc** membatalkannya). Anda juga dapat menggunakan **Beranda > Format > Ganti Nama Lembar**.

Nama lembar dapat terdiri dari hingga 31 karakter. Nama tidak boleh kosong, tidak boleh memuat **: \ / ? * [ ]**, tidak boleh diawali atau diakhiri tanda kutip tunggal, dan tidak boleh sama dengan nama lembar lain (huruf kapital tidak dianggap berbeda). Nama "History" disimpan untuk program. Jika nama ditolak, JeffCrunch menjelaskan alasannya dan lembar tetap memakai namanya semula.

Setiap rumus yang menyebut lembar tersebut mengikuti nama barunya. Contoh: **=Budget!B2** menjadi **='Q1 Budget'!B2** saat Anda mengganti nama Budget menjadi Q1 Budget. Nama yang mengacu ke lembar, aturan pemformatan bersyarat dan validasi, serta bagan juga ikut berubah.

## Menghapus lembar

Klik kanan tab dan pilih **Hapus Lembar**, atau gunakan **Beranda > Hapus > Hapus Lembar**. Jika lembar berisi sesuatu, JeffCrunch akan menanyakan terlebih dahulu. Rumus di lembar lain yang membaca lembar yang dihapus akan menampilkan **#REF!**, yang berarti data yang dibacanya sudah tidak ada. **Urungkan** mengembalikan lembar beserta rumus tersebut.

Sebuah buku kerja selalu menyimpan setidaknya satu lembar yang ditampilkan.

## Memindahkan atau menyalin lembar

- **Seret** tab ke tempat baru untuk memindahkan lembar.
- Atau gunakan **Beranda > Format > Pindahkan atau Salin Lembar**. Pilih lembar yang akan berada di depan lembar yang dipilih (atau **(setelah lembar terakhir)**), lalu centang **Salin, dan biarkan lembar asli di tempatnya** untuk menyalin lembar, bukan memindahkannya. Salinan diberi nama seperti **Budget (2)** dan langsung terbuka.

Rumus tetap membaca lembar yang dibacanya, di mana pun lembar itu berada. Salinan memiliki sel, rumus, format, dan ukuran yang sama dengan lembar asalnya. Referensi tanpa nama lembar (seperti **A1**) membaca sel milik salinan itu sendiri; referensi yang menyebut nama lembar (seperti **Sheet1!A1**) tetap menunjuk lembar tersebut, bahkan jika itu lembar asal salinan.

Salinan juga memiliki proteksi, filter, tautan, pengaturan halaman dan pemisah halaman, kelompok baris dan kolom, serta tampilan bilah data milik lembar asal. Tautan mengikuti baris yang Anda sisipkan atau hapus: di lembar asal sebelum salinan dibuat, dan di salinan setelahnya. Salinan tidak memiliki gambar, bagan, catatan, tabel pivot, sparkline, atau nama yang hanya milik lembar asal, karena JeffCrunch belum dapat menyalinnya; program akan memberi tahu Anda jika ini terjadi. Lembar yang memiliki tabel disalin beserta salinan tabelnya (masing-masing dengan nama, id, dan bagian sendiri, dan rumus di salinan merujuk ke tabelnya sendiri). Menghapus lembar juga menghapus tabelnya; rumus di lembar lain yang merujuk ke tabel itu akan menampilkan #REF!, dan **Urungkan** mengembalikannya.

Untuk mengirim lembar ke **buku kerja lain**, pilih buku kerja tujuan di kotak **Ke buku kerja** pada kotak yang sama: salah satu buku kerja yang terbuka, atau **(buku kerja baru)**, yang dibuat dengan lembar tersebut sebagai satu-satunya lembar. Jika kotak itu dicentang, lembar disalin; jika tidak dicentang, lembar dipindahkan, yaitu disalin lalu dikeluarkan dari buku kerja asal. Setiap buku kerja mendapat satu langkah Urungkan: **Urungkan** di buku kerja lain akan menghapus lembar dari sana, dan **Urungkan** di buku kerja pertama akan mengembalikannya ke sana. Rumus di lembar lain pada buku kerja pertama yang membaca lembar yang Anda pindahkan akan menampilkan kesalahan sampai Anda mengurungkan, dan kotak itu memberi tahu hal tersebut sebelum ada yang dilakukan. Pemindahan tidak akan mengeluarkan lembar sebelum seluruhnya sudah berada di buku kerja lain. Hal yang tidak dapat dimuat buku kerja lain didaftarkan di kotak sebagai hilang, dan **Batal** membiarkan semuanya seperti semula. Sebuah buku kerja harus tetap memiliki setidaknya satu lembar yang ditampilkan, dan buku kerja yang terbuka hanya untuk dibaca, atau sedang ditahan, tidak dapat diubah; JeffCrunch akan memberi tahu Anda dan tidak melakukan apa-apa.

Lembar disertai sel, format, ukuran, sel yang digabung, pemformatan bersyarat, aturan untuk apa yang boleh diketik, catatan, tautan ke halaman web, pengaturan cetak, warna tab, filter, pemformatan di dalam teks sel, sparkline, sel yang dikecualikan dari Pemeriksaan Kesalahan, skenario, dan nama yang hanya milik lembar tersebut. Format, font, dan warna ditambahkan ke buku kerja lain (warna dari tema buku kerja pertama tetap dipertahankan sebagai warna yang tampil saat kedua tema berbeda). Cara lembar ditampilkan (baris dan kolom yang dibekukan, zoom, garis kisi, dan cara membacanya) serta tinggi baris dan lebar kolom standarnya ikut dibawa. Rumus yang membaca lembar yang disalin itu sendiri tetap berada di salinan, begitu pula rumus yang membaca lembar lain yang ikut dikirim; salinan dengan nama yang sudah terpakai diberi nama seperti **Budget (2)**.

Yang tidak dapat ikut dipindahkan didaftarkan di kotak sebelum ada yang dilakukan, satu baris untuk setiap hal: di bawah "Akan hilang" untuk pemindahan dan "Tidak akan disalin" untuk penyalinan. Yaitu gambar, bagan, bentuk, gambar di header dan footer, tabel pivot, sparkline yang membaca lembar lain, proteksi, catatan yang berupa percakapan komentar, dan catatan setelah 20.000 catatan pertama pada sebuah lembar; aturan, nama, atau tautan yang membaca lembar lain, nama, atau tabel dari buku kerja pertama; filter berdasarkan warna; dan bagian apa pun yang tidak dapat dimuat buku kerja lain. Lembar yang memiliki tabel, atau rumus di atas blok lembar seperti **Sheet1:Sheet3**, belum disalin ke buku kerja lain, dan JeffCrunch akan memberi tahu Anda.

Rumus yang membaca lembar lain dari buku kerja pertama menjadi tautan ke berkasnya, sehingga buku kerja pertama harus pernah disimpan sebagai berkas .xlsx setidaknya sekali. Salinan menampilkan nilai yang saat ini ada di buku kerja pertama. Nilai itu berubah saat tautan diperbarui (**Perbarui Nilai** di **Data > Edit Tautan**). Jika buku kerja pertama memiliki perubahan yang belum disimpan, tautan akan membaca berkas tersimpannya sekali setelah diperbarui, jadi simpan buku kerja tersebut agar nilai ini tetap sama. Sel yang menggunakan nama, tabel, larik, atau tumpahan, atau yang membaca buku kerja ketiga, disalin sebagai nilai yang ditampilkannya, dan kotak akan menyebutkan jumlahnya. Kedua buku kerja harus menghitung tanggal dari tahun yang sama (1900 atau 1904).

## Menyembunyikan dan menampilkan lembar

Klik kanan tab dan pilih **Sembunyikan Lembar** (atau gunakan **Beranda > Format > Sembunyikan Lembar**). Lembar tidak ditampilkan, tetapi tetap ada di buku kerja dan rumus tetap membacanya. Untuk menampilkannya kembali, klik kanan tab mana pun dan pilih **Tampilkan Lembar**, lalu klik namanya dalam daftar. Daftar kosong jika tidak ada lembar yang disembunyikan.

## Memberi warna tab

Klik kanan tab dan pilih **Warna Tab**, lalu pilih warna, atau pilih **Tanpa Warna**. Warna tampil sebagai garis di bawah nama. Warna yang Anda pilih dari palet tema disimpan sebagai warna biasa sesuai tampilannya saat ini.

## Beberapa lembar sekaligus

**Ctrl+klik** tab untuk memilih lebih dari satu, atau klik satu tab lalu **Shift+klik** tab lain untuk memilih semua tab di antaranya. Tab yang dipilih diberi warna latar. **Hapus**, **Sembunyikan**, **Warna Tab**, dan **Pindahkan atau Salin** kemudian bekerja pada semuanya sebagai satu langkah. Klik tab yang tidak dipilih untuk memilih tab itu saja.

Apa pun yang Anda ketik atau format saat beberapa lembar dipilih hanya mengubah lembar yang sedang Anda lihat.

## Yang tidak dapat dilakukan

- Buku kerja yang memiliki rumus di atas blok lembar, seperti **=SUM(Sheet1:Sheet3!A1)**, belum dapat ditambahi, dihapus, diganti namanya, atau dipindahkan lembarnya, karena itu akan mengubah lembar mana yang dicakup rumus tersebut.
- Setelah Anda menyimpan, **Urungkan** tidak dapat kembali melewati lembar yang Anda tambahkan, salin, hapus, ganti namanya, atau pindahkan sebelum penyimpanan. Berkas tersimpan menyimpannya seperti apa adanya. Menyembunyikan, menampilkan, dan warna tab masih dapat diurungkan.
