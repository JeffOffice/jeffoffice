# Keamanan: apa yang boleh dijangkau sebuah berkas
<!-- keywords: pusat kepercayaan, keamanan, makro, berkas tertaut, tautan, gambar tertaut, media tertaut, internet, diunduh, hanya baca, dilindungi, tautan eksternal, program, aman -->

Sebuah berkas dapat menunjuk ke hal-hal lain: berkas, halaman web, film, bahkan program. Halaman **Keamanan** adalah tempat Anda menentukan apa yang dilakukan JeffCrunch terhadap hal itu. Klik **Berkas > Opsi**, lalu tab **Keamanan**. Klik **OK** untuk menyimpan perubahan, atau **Batal** untuk membuangnya.

Pilihan ini berlaku untuk semua aplikasi JeffOffice: ubah salah satunya di satu aplikasi dan perubahannya berlaku di semua aplikasi. Baris untuk sesuatu yang tidak dimiliki aplikasi akan menampilkan **Tidak berlaku** dan berwarna abu-abu.

## Makro

Makro adalah program kecil yang disimpan di dalam berkas. JeffCrunch menyimpannya di dalam berkas, sehingga makro tetap ada saat Anda menyimpan, dan JeffCrunch **tidak pernah menjalankannya**. Tidak ada pengaturan yang menjalankannya.

## Berkas tertaut dan tautan buku kerja

Bagian ini membahas berkas lain yang dibaca sebuah buku kerja, misalnya buku kerja tempat ia mengambil angka, yang disebut **tautan**, berkas yang dibaca kueri-kuerinya, dan berkas tempat tabel pivotnya dibuat. Pilihannya menentukan apa yang dilakukan JeffCrunch saat membuka buku kerja yang membaca beberapa berkas tersebut, dan saat Anda menggunakan **Segarkan** atau **Segarkan Semua** pada kueri dan tabel pivotnya.

- **Tanyakan dulu** adalah pilihan yang umum. Sebelum JeffCrunch membaca salah satu berkas tersebut, ia menampilkan jalur lengkap berkas itu dan bertanya. Klik **Baca Berkas** hanya jika Anda mempercayai asal buku kerja tersebut. **Jangan Baca**, tombol standarnya, tidak membaca apa pun dan membiarkan buku kerja seperti semula. Pilihan ini bertanya setiap kali Anda membuka buku kerja, dan kemudian sekali untuk setiap berkas. Setelah Anda mengklik **Baca Berkas** untuk sebuah berkas, JeffCrunch tidak lagi bertanya tentang berkas yang sama itu di jendela tersebut, sampai Anda menutup jendela.
- **Perbarui semuanya** membaca berkas tanpa bertanya hanya jika Anda sudah menyetujui buku kerja yang sama membaca berkas yang sama. Untuk setiap berkas lain, termasuk berkas apa pun yang disebut dalam buku kerja yang baru dikirim seseorang kepada Anda, ia tetap bertanya terlebih dahulu dengan cara yang sama.
- **Jangan pernah perbarui** tidak membaca apa pun saat buku kerja dibuka, dan tidak menampilkan pertanyaan apa pun. Angka yang disimpan berkas tetap seperti semula. Saat Anda mengklik **Segarkan** sendiri, itu adalah permintaan, sehingga JeffCrunch menampilkan pertanyaan saat itu. Setelah Anda mengklik **Baca Berkas**, JeffCrunch tidak lagi bertanya tentang berkas yang sama itu di jendela tersebut.

## Apa yang diingat

Saat Anda mengklik **Baca Berkas** atau **Baca Berkas-Berkas**, JeffCrunch mengingat pasangan tersebut: buku kerja ini, dan berkas itu, masing-masing dengan jalur lengkapnya. Hanya pasangan itu yang diingat. Jika buku kerja dipindahkan atau diganti namanya, diedit untuk membaca berkas lain, atau berkas diganti dengan pintasan ke berkas lain, JeffCrunch bertanya lagi. Buku kerja yang belum pernah Anda simpan tidak memiliki jalur, sehingga tidak ada yang diingat tentangnya setelah Anda menutupnya. JeffCrunch membaca tepat berkas yang ditampilkan di kotak: jika berkas itu ditukar dengan pintasan atau lokasi lain selagi kotak terbuka, ia tidak membaca apa pun dan memberi tahu Anda bahwa berkas tersebut berubah.

Pasangan-pasangan itu hanya disimpan di pengaturan Anda sendiri di komputer ini, tidak pernah di dalam buku kerja, sehingga buku kerja tidak dapat menambahkan pasangan, dan siapa pun yang menerima buku kerja dari Anda tidak mendapatkannya. Pengaturan menyimpan bentuk jalur yang diacak, bukan jalur aslinya. Hingga 2.000 pasangan disimpan; jika lebih banyak, pasangan yang paling lama tidak digunakan akan dilupakan lebih dulu.

**Opsi > Keamanan** menampilkan berapa banyak pasangan yang diingat (**Persetujuan yang diingat**). Klik **Lupakan Semua** untuk melupakan semuanya sekaligus. Tidak ada buku kerja yang diubah, dan setiap buku kerja akan bertanya lagi saat berikutnya dibuka.

Buku kerja yang di **Permintaan saat Mulai** (**Data > Edit Tautan**) sendiri menyatakan "jangan pernah" akan selalu dibiarkan. Buku kerja di komputer lain tidak pernah dibaca saat berkas dibuka, apa pun pilihan Anda. Anda tetap dapat menggunakan **Perbarui Nilai** di **Edit Tautan** sendiri kapan saja. Buku kerja yang dibuka dari salinan yang disimpan JeffCrunch setelah terjadi kegagalan diperlakukan dengan cara yang sama: tidak bertanya tentang berkas apa pun dan tidak membaca apa pun saat dibuka.

## Media tertaut

Bagian ini tidak berlaku di JeffCrunch: ia tidak memiliki media tertaut yang dapat diputar. Baris ini berwarna abu-abu.

## Berkas dari internet atau komputer lain

Berkas yang Anda unduh, atau yang berada di komputer lain dalam jaringan Anda, mungkin tidak aman. Pilihan ini menentukan cara JeffCrunch membukanya.

- **Buka sebagai hanya-baca dulu** adalah pilihan yang umum. Berkas dibuka agar Anda dapat membacanya, tetapi tidak dapat diubah. Sebuah bilah di bawah berkas menyatakan hal itu. Klik **Aktifkan Pengeditan** pada bilah tersebut untuk mengubah berkas itu saja (sampai Anda menutup program). Ketika Anda menyimpannya di tempat yang sama setelahnya, tanda unduhan dihapus dari berkas. Atau gunakan **Simpan Sebagai** untuk membuat salinan, atau ubah pengaturan ini ke pilihan berikutnya. Berkas teks biasa (berkas **.csv**, **.tsv**, atau **.txt** yang berisi teks) adalah pengecualian: ia terbuka siap diubah, karena tidak ada yang di dalamnya dapat menjangkau ke luar berkas. Selnya tetap berupa teks kecuali Anda mencentang **Baca rumus** saat membukanya; dengan opsi itu dicentang, sebuah rumus dapat membuat tautan yang hanya terbuka saat Anda mengkliknya, sehingga berkas terbuka hanya untuk dibaca. Buku kerja yang hanya memiliki nama seperti itu, dan berkas apa pun yang tidak dibaca sebagai teks, tetap dibuka hanya untuk dibaca.
- **Buka normal** membuka setiap berkas dengan cara yang sama.

Berkas yang Anda buka dengan **Buka sebagai Salinan**, **Buka dan Perbaiki**, atau **Buka Hanya-Baca** dari layar **Berkas** akan dibuka dengan cara itu, apa pun pengaturan ini.

## Tautan yang memulai program

Tautan yang akan memulai program atau skrip (berkas berakhiran .exe, .bat, .sh, dan sebagainya) selalu **ditolak**. JeffCrunch memberi tahu Anda, dan tidak ada yang dijalankan. Tautan ke berkas di komputer lain tidak pernah diikuti tanpa bertanya terlebih dahulu kepada Anda. Tidak ada pengaturan yang mengubah hal ini.

## Terkait

- [Mengubah pengaturan JeffCrunch](options)
- [Catatan dan tautan](notes-links)
