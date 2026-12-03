# Bagan
<!-- keywords: bagan, grafik, diagram, bagan kolom, bagan batang, bagan garis, bagan lingkaran, bagan donat, bagan area, bagan sebar, sisipkan bagan, bagan dari berkas, ambil bagan, data bagan, edit data, judul bagan, legenda, label data, jenis bagan, format bagan, sumbu, judul sumbu, garis kisi, gaya bagan, garis tren, bilah kesalahan, warna bagan, tata letak cepat, format bagian bagan -->

**Bagan** mengubah angka menjadi gambar, seperti kolom, garis, atau potongan lingkaran. Topik ini menjelaskan cara menaruh bagan di halaman, cara mengetik angkanya, dan cara mengubah tampilannya.

## Menaruh bagan di halaman

1. Buka halaman tempat bagan akan diletakkan.
2. Klik **Sisipkan > Bagan**, lalu pilih jenisnya: kolom, kolom bertumpuk, kolom bertumpuk 100%, batang, batang bertumpuk, garis, garis dengan penanda, lingkaran, donat, area, area bertumpuk, sebar, radar, radar dengan penanda, radar terisi, high-low-close, open-high-low-close, volume-high-low-close, volume-open-high-low-close, gelembung, atau gelembung dengan efek 3-D.

Bagan **saham** menampilkan harga: sebuah garis untuk setiap kategori dari harga tertinggi hingga terendahnya, dengan titik kecil untuk penutupan, atau, jika ada pembukaan, sebuah batang di antara pembukaan dan penutupan (terang untuk kenaikan, gelap untuk penurunan). Bagan dibuat dari kolom Anda persis seperti urutannya, dari kiri ke kanan, dan tidak ada pemeriksaan apakah angkanya sesuai dengan posisinya, jadi urutkan angkanya sebagai berikut: tinggi, rendah, dan penutupan; pembukaan, tinggi, rendah, dan penutupan; volume, tinggi, rendah, dan penutupan; atau volume, pembukaan, tinggi, rendah, dan penutupan. Jika kolom berada dalam urutan lain, bagan tetap digambar, tetapi tanda-tandanya memiliki arti lain (titik penutupan berada pada kolom harga ketiga, dan kotaknya membentang dari kolom harga pertama hingga kolom harga terakhir). Dengan volume, volume dibaca dari kolom pada sumbu kiri dan harga dibaca dari sumbu kedua di sisi kanan. Jika jumlah kolom tidak sesuai dengan jenisnya, JeffOffice memberi tahu berapa banyak kolom yang dibutuhkan dan tidak membuat bagan.

Bagan **gelembung** menampilkan tiga angka untuk setiap titik: seberapa jauh ke samping (x), seberapa tinggi (y), dan seberapa besar gelembungnya (ukuran). Di JeffCrunch, pilih sel berisi nilai x pada kolom pertama, lalu untuk setiap seri, pilih satu kolom nilai y dan satu kolom ukuran, sehingga kolom setelah kolom pertama datang berpasangan. Kolom terakhir yang tersisa menjadi seri dengan gelembung berukuran sama. (Cara yang sama berlaku untuk baris.) Dengan hanya dua kolom, setiap gelembung berukuran sama. Satu kolom atau satu baris saja ditolak dengan pesan, dan tidak ada bagan yang dibuat. Di Write, Deck, dan Pub, **Edit Data** mendaftar nilai x terlebih dahulu, lalu, berdampingan, nilai y setiap seri dan ukurannya. Gelembung terbesar kira-kira seperempat tinggi area plot bagan, dan setiap gelembung lain digambar sehingga luasnya, bukan lebarnya, sebanding dengan ukurannya. Gelembung berukuran 0, tanpa ukuran, atau berukuran bukan angka tidak digambar. Gelembung berukuran negatif juga tidak digambar, kecuali Anda menampilkan gelembung negatif. Gelembung negatif yang ditampilkan berwarna putih dengan garis tepi hitam tipis, dan besarnya sama dengan ukurannya tanpa tanda minus. Sumbu dibuat cukup lebar agar tidak ada gelembung yang terpotong, kecuali jika Anda mengaturnya sendiri; jika diatur, gelembung dipotong di tepi area plot. Efek **3-D** memberi bayangan pada setiap gelembung seperti bola; gelembungnya tetap berupa lingkaran datar. Untuk mengubah cara gelembung digambar, klik tombol **Elemen Bagan** (+) dan pilih **Gelembung**: **Skala Ukuran Gelembung** menentukan besar gelembung terbesar, dari 0 hingga 300 persen (100 adalah ukuran biasa, dan gelembung membesar lebih lambat daripada angkanya); **Tampilkan Gelembung Negatif** menggambar gelembung berukuran negatif; dan **Ukuran Adalah Luas** atau **Ukuran Adalah Lebar** menentukan arti ukuran. **Tukar Baris dan Kolom** tidak tersedia untuk bagan gelembung, karena angka x, angka y, dan ukurannya bukan jenis angka yang sama. Mengubah bagan menjadi bagan gelembung menempatkan titiknya menurut nomor kategorinya (atau 1, 2, 3 jika kategorinya berupa kata) dan memberi semua titik satu ukuran; jika diubah kembali, ukurannya tetap tersimpan. Bagan gelembung yang terlalu banyak untuk ditampilkan digambar dari sebagian gelembungnya, dan gelembung yang paling besar selalu dipertahankan.

Bagan **bertumpuk** menumpuk seri di atas satu sama lain. Bagan **bertumpuk 100%** membuat setiap tumpukan memiliki tinggi yang sama, sehingga Anda melihat bagian-bagiannya. Bagan **sebar** menempatkan setiap titik sesuai dengan dua angkanya.

Bagan muncul dengan angka contoh, di tengah halaman, dan tab **Format Bagan** terbuka. Bagan adalah objek seperti gambar atau bentuk: seret untuk memindahkannya, seret pegangan untuk mengubah ukurannya (bagan digambar ulang agar sesuai, sehingga tulisannya tetap berbentuk benar), dan putar dengan **Putar** pada grup **Atur**.

## Mengambil bagan dari berkas

Klik **Sisipkan > Bagan > Dari Berkas**, lalu pilih presentasi (.pptx), dokumen (.docx), atau buku kerja (.xlsx). Jika berkas itu berisi satu bagan, bagan tersebut langsung dimasukkan. Jika berisi lebih dari satu, sebuah daftar menunjukkan lokasi setiap bagan (slaid, lembar, atau paragraf tempatnya berada); pilih satu dan klik **OK**. Paling banyak 200 bagan pertama didaftar, dan daftar akan memberi tahu jika ada lebih banyak.

- Bagan dimasukkan di tengah halaman sebagai satu langkah Urungkan.
- Bagan dari presentasi atau dokumen dibawa bersama buku kerjanya. Jika kisi dapat menampung angkanya, **Edit Data** mengubah sel-selnya, sama seperti untuk bagan lain yang memiliki buku kerja.
- Bagan dari buku kerja dibawa bersama angka yang ditampilkannya, bukan sel-sel buku kerjanya, dan bilah status memberi tahu Anda hal ini. Jika kisi dapat menampung angka tersebut, **Edit Data** mengubahnya di sini, dan tidak pernah mengubah buku kerja.
- Bagan adalah salinan. Tidak ada tautan ke berkas yang disimpan, dan perubahan pada berkas sumber tidak akan memengaruhinya. Buku kerja yang dirujuk bagan melalui nama berkas atau alamat web tidak pernah dibuka: bagan tetap menyimpan angka yang ditampilkannya, dan bilah status menyatakan bahwa buku kerjanya tidak dapat disimpan.
- Beberapa bagan hanya dapat dibaca: bagan ditampilkan apa adanya, angkanya tidak dapat diubah di sini, dan bilah status menjelaskan alasannya (misalnya, bagan memiliki bagian yang dipertahankan apa adanya, atau membaca sel yang tidak dapat diikuti kisi). Perintah untuk angkanya dibuat redup, dan tipnya menjelaskan hal yang sama.
- Bagan dengan jenis yang belum dapat digambar tetap didaftar, tetapi memilihnya tidak memasukkan apa pun, dan sebuah pesan menyatakannya.

## Mengetik angka sendiri

Pilih bagan, lalu klik **Format Bagan > Edit Data**. Sebuah tabel terbuka.

- Kolom pertama berisi kata-kata di bawah titik (**kategori**), seperti nama bulan.
- Baris pertama berisi nama setiap **seri**, yaitu satu kumpulan angka, seperti satu produk.
- Sel lainnya berisi angkanya.

Klik **Tambah Baris** atau **Tambah Kolom** untuk menambah, atau **Hapus Baris Terakhir** atau **Hapus Kolom Terakhir** untuk mengurangi. Klik **OK**. Jika sebuah sel bukan angka, bagan tidak diubah, dan bilah status memberi tahu baris mana yang bermasalah. Sebuah bagan dapat memiliki hingga 200 kategori dan 24 seri.

Untuk bagan sebar, kolom pertama berisi angka yang menempatkan titik dari kiri ke kanan.

Bagan yang Anda buat di sini juga menyimpan buku kerja kecil (berkas spreadsheet) di dalam berkas Anda, dengan kata-kata dan angka yang sama, sehingga program lain dapat membuka data bagan. Kata-kata dalam bagan disimpan paling banyak 256 karakter, dan pemisah baris atau karakter kontrol lainnya diubah menjadi spasi. Seri tanpa nama diberi nama **Series1**, **Series2**, dan seterusnya. Jika dokumen sudah menyimpan buku kerja sebanyak yang diizinkan, bilah status menyatakan bahwa bagan tidak dapat menyimpan buku kerjanya, dan bagan menyimpan angkanya di dalam dirinya sendiri.

## Mengubah tampilannya

Perintah-perintah ini ada pada tab **Format Bagan**. Setiap perintah adalah satu langkah Urungkan, dan bagan tetap mempertahankan warnanya serta tampilan lainnya.

- **Ubah Jenis Bagan** mengubah bagan menjadi jenis lain dengan angka yang sama. Mengubah ke jenis saham membutuhkan urutan seri sesuai dengan yang diminta jenis tersebut; jika tidak sesuai, program memberi tahu urutannya dan membiarkan bagan apa adanya.
- **Judul Bagan** menampilkan atau menyembunyikan judul. **Edit Judul Bagan** mengubah tulisannya.
- **Legenda** adalah kunci yang menjelaskan warna mana untuk seri mana. Letakkan di kanan, atas, kiri, atau bawah, atau hapus.
- **Sumbu** menampilkan atau menyembunyikan garis kata-kata di bawah bagan (**kategori**) dan garis angka di sampingnya (**nilai**), serta mengatur judul untuk masing-masing. Bagan lingkaran tidak memiliki sumbu.
- **Garis Kisi** menggambar garis tipis melintang pada bagan untuk membantu mata Anda mengikuti angka. Garis **utama** berada pada angka utama di samping, dan garis **kecil** berada di antaranya.
- **Gaya Bagan** memilih salah satu dari delapan gaya keseluruhan.
- **Label Data** menuliskan setiap angka pada kolom, titik, atau potongan lingkarannya.

## Menambah garis tren, bilah kesalahan, dan warna

Pilih bagan. Tiga tombol kecil berada di sampingnya, dan perintah yang sama ada pada tab **Format Bagan**.

- **Bagian Bagan** (tombol plus) menambahkan atau menghapus bagian dari bagan: judul, label, tabel angka, dan lainnya. Entri **Garis Tren** menggambar garis melalui titik-titik yang menunjukkan arah tujuannya (linear, eksponensial, dan jenis lainnya), dan dapat menuliskan persamaan garisnya pada bagan. Entri **Bilah Kesalahan** menggambar batang kecil di setiap titik untuk menunjukkan seberapa jauh angka sebenarnya mungkin dari angka yang ditampilkan: jumlah tetap, persentase, atau sebaran angka.
- **Tata Letak** memilih salah satu dari beberapa penempatan siap pakai untuk judul, legenda, dan label.
- **Warna** mengubah warna yang digunakan untuk menggambar seri. **Tampilan** (tombol kuas) memilih tampilan keseluruhan.
- **Filter Bagan** (tombol corong) menyembunyikan seri tanpa menghapus angkanya.
- **Format Bagan** membuka jendela untuk tampilan satu bagian: seluruh bagan, area plot, atau satu seri. **Format Sumbu Horizontal** dan **Format Sumbu Vertikal** mengatur rentang, langkah, dan format angka pada sumbu.
- **Pilihan Saat Ini** mendaftar bagian bagan: area bagan, area plot, dan setiap seri. Pilih salah satu, lalu **Format Pilihan** membuka jendela format untuk bagian tersebut. **Atur Ulang agar Sesuai Gaya** menghapus apa yang telah diatur pada bagian yang dipilih dan mengembalikan apa yang diberikan gaya bagan kepadanya. Untuk area bagan, itu berarti isiannya, garisnya, dan warna teks yang diberikan sebuah tampilan (teks terang pada tampilan gelap kembali ke warna teks tema). Untuk area plot, itu berarti isian dan garisnya. Untuk seri, itu berarti warnanya (yang diberikan pilihan Warna atau gaya bagan), garis tepinya, penandanya sebagaimana diberikan jenis bagan, dan warna titik-titiknya; garis halus tetap halus jika jenis bagannya memang halus. Perintah ini tidak mengubah judul, legenda, label, sumbu, garis kisi, atau data, dan tidak melakukan apa pun pada bagian yang sudah sesuai. Ini adalah satu langkah Urungkan.
- **Data Bagan** dan **Tukar Baris dan Kolom** mengubah angka mana yang menjadi seri dan mana yang menjadi kategori.

Setiap perintah di atas adalah satu langkah Urungkan.

## Menyimpan, mencetak, dan PDF

- Berkas **.jpub** menyimpan bagan sebagai bagan, sehingga Anda dapat membukanya nanti dan mengubah angkanya.
- Berkas **.pub** tidak dapat menyimpan bagan yang dibuka program lain sebagai bagan. JeffPub menyimpan bagan sebagai gambar dari bagan tersebut, dan memberi tahu Anda berapa bagan yang disimpan dengan cara itu. Simpan salinan **.jpub** jika Anda ingin mengubah angkanya nanti.
- **PDF** dan pencetakan menggambar bagan sebagai garis, bentuk, dan teks asli, bukan sebagai gambar, sehingga tetap tajam pada ukuran apa pun.
