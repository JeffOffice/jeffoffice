# Bekerja dengan Berkas .pub

<!-- keywords: pub, .pub, berkas pub, buka pub, simpan pub, konversi, kompatibilitas, impor, publikasi lama, program lain, jpub, format, font hilang, cadangan berkas asli, format berkas -->

Berkas .pub adalah publikasi yang dibuat oleh program desktop publishing lain. JeffPub dapat membuka berkas .pub yang dibuat sejak 1998. JeffPub juga dapat menyimpan hasil kerja Anda sebagai berkas .pub. Format asli JeffPub adalah .jpub.

## Membuka berkas .pub

1. Tekan Ctrl+O, atau klik **Berkas > Buka**.
2. Klik **Telusuri**, pilih berkas .pub, lalu klik **Buka**.

Anda juga dapat menyeret berkas ke halaman. Teks, gambar, bentuk, dan tabel ikut terbawa, beserta kotak teks tertaut. Kebanyakan halaman tampak mirip dengan aslinya, tetapi tidak semua detail sama persis. Beberapa kotak teks mungkin berakhir satu atau dua kata lebih awal atau lebih lambat daripada sebelumnya.

Berkas .pub dapat menyimpan font yang digunakan untuk teksnya. JeffPub membacanya saat membuka berkas dan menggunakannya untuk menggambar teks, sehingga font yang tidak ada di komputer Anda tetap tampil seperti yang dibuat penulisnya. Font tersebut hanya dipakai untuk publikasi itu selama publikasi terbuka. Font tidak pernah dipasang di komputer Anda, dan hilang saat Anda menutup publikasi. JeffPub menyimpan font yang tersemat dan menuliskannya kembali saat Anda menyimpan publikasi sebagai berkas .pub atau .jpub. Jika font ada di komputer Anda, JeffPub menggunakan salinan milik Anda sendiri. JeffPub tidak menggunakan font tersemat yang lisensi pembuatnya melarang penyematan, font yang rusak, atau font yang terlalu besar atau melebihi batas untuk satu berkas. Untuk font-font tersebut, dan untuk font yang tidak tersimpan di berkas maupun tidak ada di komputer Anda, JeffPub menggunakan font terbuka yang mirip. Jika JeffPub perlu memberi tahu Anda sesuatu setelah membuka berkas, catatan akan muncul di bilah status di bagian bawah jendela.

Jika berkas tidak dapat dibuka, JeffPub akan memberi tahu bahwa berkas mungkin rusak atau menggunakan fitur yang belum dapat dibaca. Hal yang sama berlaku untuk berkas yang berisi teks atau bentuk, tetapi tidak ada satu pun yang dapat ditempatkan JeffPub pada halaman: berkas itu tidak dibuka sebagai halaman kosong, sehingga Anda tidak dapat menimpanya secara tidak sengaja, dan berkas tersebut dibiarkan seperti semula.

## Memeriksa hasil

Membuka berkas adalah proses konversi, jadi periksa setiap halaman. Periksa pemisahan baris, font, dan gambar. Gunakan [Pemeriksa Desain](design-checker) untuk menemukan teks yang tidak muat.

## Menyimpan sebagai berkas .pub

- Klik **Berkas > Ekspor**, lalu **Simpan sebagai Berkas .pub**.
- Atau klik **Berkas > Simpan Sebagai**, lalu pilih **Berkas Publikasi .pub (*.pub)** pada **Simpan sebagai jenis**.

Saat JeffPub menyimpan berkas .pub, JeffPub dapat menuliskan halaman, kotak teks dan kotak teks tertaut, format teks, bentuk, garis, gambar, tabel, isian, bayangan, Seni Teks, gaya, buklet, kartu lipat, amplop, nomor halaman, dan tautan. Jika ada yang tidak memiliki bentuk .pub, JeffPub memberi tahu Anda berapa banyak objek yang dilewatkan. Objek-objek itu tetap ada di publikasi Anda dan dipertahankan saat Anda menyimpan sebagai berkas .jpub. Komentar juga tidak memiliki bentuk .pub: JeffPub memberi tahu bahwa komentar dilewatkan, dan komentar hanya disimpan dalam berkas .jpub. Topik Komentar dalam Bantuan ini memberikan penjelasan lebih lanjut.

## Melindungi berkas asli

Saat Anda membuka berkas .pub lalu menekan Ctrl+S, JeffPub menulis perubahan kembali ke berkas .pub yang sama. Untuk menjaga berkas asli tetap aman:

- Aktifkan **Selalu buat salinan cadangan** di **Berkas > Opsi**, pada tab **Simpan**. JeffPub kemudian menyimpan berkas lama dengan awalan "Cadangan dari" diikuti namanya.
- Atau mulailah dengan **Berkas > Simpan Sebagai** dan simpan sebagai berkas .jpub. Berkas .jpub menyimpan semuanya.

Simpan berkas asli Anda sampai Anda yakin berkas baru sudah benar.

## Terkait

- [Membuka dan menyimpan publikasi](open-save)
- [Simpan sebagai gambar, halaman web, atau e-book](export)
- [Mengubah pengaturan JeffPub](options)
