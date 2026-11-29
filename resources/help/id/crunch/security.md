# Keamanan: apa yang boleh dijangkau sebuah berkas

<!-- keywords: pusat kepercayaan, keamanan, makro, berkas tertaut, tautan, gambar tertaut, media tertaut, internet, diunduh, hanya-baca, dilindungi, tautan eksternal, program, aman -->

Sebuah berkas dapat menunjuk ke hal lain: berkas, halaman web, film, bahkan program. Halaman **Keamanan** adalah tempat Anda memutuskan apa yang dilakukan JeffCrunch terhadap hal tersebut. Klik **Berkas > Opsi**, lalu tab **Keamanan**. Klik **OK** untuk menyimpan perubahan, atau **Batal** untuk membuangnya.

Pilihan ini berlaku untuk semua aplikasi JeffOffice: jika Anda mengubah satu pilihan di satu aplikasi, pilihan itu ikut berubah di semua aplikasi. Baris untuk sesuatu yang tidak dimiliki sebuah aplikasi bertuliskan **Tidak berlaku** dan berwarna abu-abu.

## Makro

Makro adalah program kecil yang disimpan di dalam sebuah berkas. JeffCrunch menyimpannya di dalam berkas, sehingga makro tetap ada saat Anda menyimpan, dan JeffCrunch **tidak pernah menjalankannya**. Tidak ada pengaturan yang menjalankannya.

## Berkas tertaut dan tautan buku kerja

Ini menyangkut berkas lain yang dibaca sebuah buku kerja, seperti buku kerja tempat ia mengambil angka, yang disebut **tautan**, berkas yang dibaca kuerinya, serta berkas tempat tabel pivotnya dibuat. Pilihannya adalah apa yang dilakukan JeffCrunch saat membuka buku kerja yang membaca berkas-berkas tersebut, dan saat Anda menggunakan **Segarkan** atau **Segarkan Semua** pada kueri dan tabel pivotnya.

- **Tanyakan dulu** adalah pilihan yang umum. Sebelum JeffCrunch membaca salah satu berkas tersebut, ia menampilkan jalur lengkap berkas itu dan bertanya. Klik **Baca Berkas** hanya jika Anda mempercayai asal buku kerja tersebut. **Jangan Baca**, tombol standar, tidak membaca apa pun dan membiarkan buku kerja seperti semula. Pilihan ini bertanya setiap kali Anda membuka buku kerja, lalu sekali untuk setiap berkas. Setelah Anda klik **Baca Berkas** untuk sebuah berkas, JeffCrunch tidak akan menanyakan berkas yang sama itu lagi dalam jendela tersebut, hingga Anda menutup jendelanya.
- **Perbarui semua** membaca berkas tanpa bertanya hanya jika Anda sudah pernah menyetujui buku kerja yang sama membaca berkas yang sama itu. Untuk setiap berkas lain, termasuk berkas yang disebut dalam buku kerja yang baru dikirim seseorang kepada Anda, JeffCrunch tetap bertanya terlebih dahulu dengan cara yang sama.
- **Jangan pernah perbarui** tidak membaca apa pun saat buku kerja dibuka, dan tidak menampilkan pertanyaan. Angka yang disimpan berkas tetap seperti semula. Saat Anda klik **Segarkan** sendiri, itu adalah permintaan, sehingga JeffCrunch menampilkan pertanyaan pada saat itu. Setelah Anda klik **Baca Berkas**, JeffCrunch tidak akan menanyakan berkas yang sama itu lagi dalam jendela tersebut.

## Yang diingat

Saat Anda klik **Baca Berkas** atau **Baca Berkas-Berkas**, JeffCrunch mengingat pasangan tersebut: buku kerja ini, dan berkas itu, masing-masing dengan jalur lengkapnya. Hanya pasangannya yang diingat. Jika buku kerja dipindahkan atau diganti namanya, diubah agar membaca berkas lain, atau berkas diganti dengan pintasan ke berkas lain, JeffCrunch bertanya lagi. Buku kerja yang belum pernah Anda simpan tidak memiliki jalur, sehingga tidak ada yang diingat tentangnya setelah Anda menutupnya. JeffCrunch membaca tepat berkas yang ditampilkan di kotak: jika berkas itu diganti dengan pintasan atau lokasi lain selagi kotak terbuka, JeffCrunch tidak membaca apa pun dan memberi tahu Anda bahwa berkas telah berubah.

Pasangan-pasangan ini hanya disimpan di pengaturan Anda sendiri di komputer ini, tidak pernah di dalam buku kerja, sehingga buku kerja tidak dapat menambahkannya, dan orang yang menerima buku kerja dari Anda tidak mendapatkannya. Pengaturan menyimpan bentuk jalur yang diacak, bukan jalurnya. Hingga 2.000 pasangan disimpan; jika lebih banyak, pasangan yang paling lama tidak digunakan akan dilupakan lebih dulu.

**Opsi > Keamanan** menampilkan berapa banyak pasangan yang diingat (**Persetujuan yang diingat**). Klik **Lupakan Semua** untuk melupakan semuanya sekaligus. Tidak ada buku kerja yang diubah, dan setiap buku kerja akan bertanya lagi pada kesempatan berikutnya.

Buku kerja yang menyatakan "jangan pernah" pada **Permintaan saat Mulai** miliknya sendiri (**Data > Edit Tautan**) selalu dibiarkan. Buku kerja di komputer lain tidak pernah dibaca saat berkas dibuka, apa pun pilihan Anda. Anda tetap dapat menggunakan **Perbarui Nilai** di **Edit Tautan** kapan saja.

## Film dan suara tertaut

Bagian ini tidak berlaku di JeffCrunch: program ini tidak memiliki film atau suara tertaut untuk diputar. Baris ini berwarna abu-abu.

## Berkas dari internet atau komputer lain

Berkas yang Anda unduh, atau yang berada di komputer lain dalam jaringan Anda, mungkin tidak aman. Pilihan ini menentukan cara JeffCrunch membukanya.

- **Buka sebagai hanya-baca dulu** adalah pilihan yang umum. Berkas dibuka agar Anda dapat membacanya, tetapi tidak dapat diubah. Sebuah bilah di bawah berkas menyatakan hal itu. Klik **Aktifkan Pengeditan** pada bilah tersebut untuk mengubah berkas itu saja (hingga Anda menutup program). Saat Anda menyimpannya di tempat yang sama setelah itu, tanda unduhan dihapus dari berkas. Atau gunakan **Simpan Sebagai** untuk membuat salinan, atau ubah pengaturan ini ke pilihan berikutnya.
- **Buka secara normal** membuka setiap berkas dengan cara yang sama.

Berkas yang Anda buka dengan **Buka Salinan**, **Buka dan Perbaiki**, atau **Buka Hanya-Baca** dari layar **Berkas** akan dibuka dengan cara tersebut, apa pun yang ditetapkan pilihan ini.

## Tautan yang memulai program

Tautan yang akan memulai program atau skrip (berkas yang berakhiran .exe, .bat, .sh, dan sebagainya) **selalu ditolak**. JeffCrunch memberi tahu Anda, dan tidak ada yang dijalankan. Tautan ke berkas di komputer lain tidak pernah diikuti tanpa bertanya terlebih dahulu kepada Anda. Tidak ada pengaturan yang mengubah hal ini.

## Terkait

- [Ubah pengaturan JeffCrunch](options)
- [Catatan dan tautan](notes-links)
