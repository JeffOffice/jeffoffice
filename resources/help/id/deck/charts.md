# Bagan

<!-- keywords: bagan, grafik, diagram, bagan kolom, bagan batang, bagan garis, bagan lingkaran, bagan donat, bagan area, sebaran, sisipkan bagan, bagan dari berkas, membawa bagan, data bagan, edit data, judul bagan, legenda, label data, jenis bagan, format bagan, sumbu, judul sumbu, garis kisi, gaya bagan, bagian bagan, tata letak, warna, tampilan, data bagan, tukar baris dan kolom, jenis bagan, format sumbu, bilah kesalahan, garis tren, filter bagan, elemen bagan -->

Sebuah **bagan** mengubah angka menjadi gambar, seperti kolom, garis, atau irisan lingkaran. Topik ini menjelaskan cara menempatkan bagan pada slaid, cara mengetik angkanya, dan cara mengubah tampilannya.

## Menempatkan bagan pada slaid

1. Buka slaid tempat bagan akan diletakkan.
2. Klik **Sisipkan > Bagan**, lalu pilih jenisnya: kolom, kolom bertumpuk, kolom bertumpuk 100%, batang, batang bertumpuk, garis, garis dengan penanda, lingkaran, donat, area, area bertumpuk, sebaran, radar, radar dengan penanda, radar terisi, high-low-close, open-high-low-close, volume-high-low-close, volume-open-high-low-close, gelembung, atau gelembung dengan efek 3-D.

Bagan **saham** menampilkan harga: sebuah garis untuk setiap kategori dari harga tertinggi ke harga terendah, dengan titik kecil untuk harga penutupan, atau, jika ada harga pembukaan, sebuah batang di antara pembukaan dan penutupan (terang untuk kenaikan, gelap untuk penurunan). Bagan dibuat dari kolom Anda persis seperti urutannya, dari kiri ke kanan, dan tidak ada pemeriksaan apakah angkanya sesuai dengan posisinya, jadi urutkan dengan benar: tinggi, rendah, dan penutupan; pembukaan, tinggi, rendah, dan penutupan; volume, tinggi, rendah, dan penutupan; atau volume, pembukaan, tinggi, rendah, dan penutupan. Jika kolomnya berada dalam urutan lain, bagan tetap digambar, tetapi tandanya memiliki arti yang berbeda (titik penutupan berada pada kolom harga ketiga, dan kotak membentang dari kolom harga pertama ke kolom harga terakhir). Dengan volume, volume dibaca sebagai kolom pada sumbu kiri dan harga dibaca pada sumbu kedua di sebelah kanan. Jika jumlah kolom tidak sesuai dengan jenisnya, JeffOffice menyebutkan berapa kolom yang dibutuhkan dan tidak membuat bagan.

Bagan **gelembung** menampilkan tiga angka untuk setiap titik: seberapa jauh ke samping (x), seberapa tinggi (y), dan seberapa besar gelembungnya (ukuran). Di JeffCrunch, pilih sel dengan nilai x pada kolom pertama, lalu untuk setiap seri, sebuah kolom nilai y dan sebuah kolom ukuran, sehingga kolom setelah kolom pertama datang berpasangan, dan kolom terakhir yang tersisa menjadi seri dengan gelembung yang semuanya berukuran sama (cara yang sama, diputar ke samping, juga berfungsi untuk baris). Jika hanya ada dua kolom, setiap gelembung berukuran sama. Satu kolom atau satu baris akan ditolak dengan pesan, dan tidak ada bagan yang dibuat. Di Tulis, Deck, dan Pub, **Edit Data** mendaftarkan angka x lebih dulu, lalu, berdampingan, angka y setiap seri dan ukurannya. Gelembung terbesar kira-kira seperempat tinggi area plot bagan, dan setiap gelembung lain digambar sehingga luasnya, bukan lebarnya, sebanding dengan ukurannya. Gelembung berukuran 0, tanpa ukuran, atau berukuran bukan angka tidak digambar, begitu juga gelembung negatif kecuali Anda menampilkan gelembung negatif; gelembung negatif yang ditampilkan berwarna putih dengan garis tepi hitam tipis dan sebesar ukurannya tanpa tanda minus. Sumbu dibuat cukup lebar agar tidak ada gelembung yang terpotong, kecuali Anda menetapkannya sendiri; dalam hal itu gelembung dipotong pada tepi area plot. Efek **3-D** memberi bayangan pada setiap gelembung seperti bola; gelembung tetap berupa lingkaran datar. Untuk mengubah cara gelembung digambar, klik tombol **Elemen Bagan** (+) lalu pilih **Gelembung**: **Skala Ukuran Gelembung** mengatur seberapa besar gelembung terbesar, dari 0 hingga 300 persen (100 adalah ukuran biasa, dan gelembung membesar lebih lambat daripada angkanya), **Tampilkan Gelembung Negatif** menggambar gelembung dengan ukuran negatif, dan **Ukuran Adalah Luas** atau **Ukuran Adalah Lebar** menentukan arti ukurannya. **Tukar Baris dan Kolom** tidak tersedia untuk bagan gelembung, karena angka x, angka y, dan ukurannya bukan jenis angka yang sama. Mengubah bagan menjadi bagan gelembung menempatkan titiknya menurut nomor kategorinya (atau 1, 2, 3 untuk kata) dan memberinya satu ukuran; mengubahnya kembali mempertahankan ukurannya. Bagan gelembung digambar dari sebagian gelembungnya jika jumlahnya lebih banyak daripada yang dapat ditampilkan sebuah gambar, dan yang terbesar selalu dipertahankan.

Bagan **bertumpuk** menumpuk seri satu di atas yang lain. Bagan **bertumpuk 100%** membuat setiap tumpukan memiliki tinggi yang sama, sehingga Anda melihat proporsinya. Bagan **sebaran** menempatkan setiap titik di tempat dua angkanya menunjukkan.

Bagan muncul dengan angka contoh, di tengah slaid, dan tab **Format Bagan** terbuka. Bagan adalah objek seperti gambar atau bentuk: seret untuk memindahkannya, seret pegangan untuk mengubah ukurannya (bagan digambar ulang agar sesuai, sehingga tulisannya tetap berbentuk benar), dan putar dengan **Putar** di grup **Gambar** pada tab **Beranda**.

## Membawa bagan dari berkas

Klik **Sisipkan > Bagan > Dari Berkas**, lalu pilih presentasi (.pptx), dokumen (.docx), atau buku kerja (.xlsx). Jika berkas itu berisi satu bagan, bagan tersebut langsung dimasukkan. Jika berisi lebih dari satu, sebuah daftar menunjukkan lokasi setiap bagan (slaid, lembar, atau paragraf yang mendahuluinya); pilih satu dan klik **OK**. Paling banyak 200 bagan pertama didaftarkan, dan daftar akan memberi tahu jika ada lebih banyak.

- Bagan dimasukkan di tengah slaid sebagai satu langkah yang dapat diurungkan.
- Bagan dari presentasi atau dokumen dibawa bersama buku kerjanya. Jika kisi dapat menampung angkanya, **Edit Data** mengubah selnya, sama seperti untuk bagan mana pun yang memiliki buku kerja.
- Bagan dari buku kerja dibawa bersama angka yang ditampilkannya, bukan sel buku kerjanya, dan bilah status memberi tahu Anda hal itu. Jika kisi dapat menampung angka tersebut, **Edit Data** mengubahnya di sini, dan tidak pernah mengubah buku kerja.
- Bagan adalah salinan. Tidak ada tautan ke berkas yang disimpan, dan perubahan berikutnya pada berkas tidak sampai ke bagan. Buku kerja yang diberi nama berkas atau alamat web oleh bagan tidak pernah dibuka: bagan tetap menyimpan angka yang ditampilkannya, dan bilah status menyatakan bahwa buku kerjanya tidak dapat disimpan.
- Beberapa bagan dimasukkan hanya untuk dibaca: bagan ditampilkan apa adanya, angkanya tidak dapat diubah di sini, dan bilah status menjelaskan alasannya (misalnya, bagan memiliki bagian yang dipertahankan apa adanya, atau membaca sel yang tidak dapat diikuti kisi). Perintah untuk angkanya dibuat redup, dan tipnya menjelaskan hal yang sama.
- Bagan dengan jenis yang belum dapat digambar tetap didaftarkan, tetapi memilihnya tidak memasukkan apa pun, dan sebuah pesan menyatakan hal itu.

## Mengetik angka Anda sendiri

Pilih bagan lalu klik **Format Bagan > Edit Data**. Sebuah tabel terbuka.

- Kolom pertama berisi kata-kata di bawah titik (**kategori**), seperti nama bulan.
- Baris pertama berisi nama setiap **seri**, yaitu satu kumpulan angka, seperti satu produk.
- Sel lainnya berisi angka.

Klik **Tambah Baris** atau **Tambah Kolom** untuk menambah, atau **Hapus Baris Terakhir** atau **Hapus Kolom Terakhir** untuk mengurangi. Klik **OK**. Jika sebuah sel bukan angka, bagan tidak diubah, dan bilah status memberi tahu baris mana yang bermasalah. Sebuah bagan dapat memiliki hingga 200 kategori dan 24 seri.

Untuk bagan sebaran, kolom pertama berisi angka yang menempatkan titik dari kiri ke kanan.

## Bagan yang disimpan program lain

Beberapa bagan yang disimpan program lain menyimpan angkanya di dalam sebuah **buku kerja** kecil (berkas lembar kerja) yang tersimpan di dalam berkas Anda. Pilih bagan seperti itu lalu klik **Format Bagan > Edit Data**. Tabel menampilkan sel buku kerja tersebut yang dibaca bagan. Ubah sebuah angka, nama di bawah titik, atau nama seri, lalu klik **OK**. Perubahan masuk ke buku kerja dan bagan sekaligus, sebagai satu langkah yang dapat diurungkan, sehingga program lain juga menampilkan angka baru.

Anda tidak dapat menambah atau menghapus baris atau kolom bagan seperti ini, dan **Data Bagan** serta **Tukar Baris dan Kolom** dibuat redup, karena bagan terikat pada sel-sel tersebut. Hal yang sama berlaku jika bagan membaca sel di berkas lain, pada blok yang bukan satu kolom atau satu baris, atau pada sel yang berisi rumus, tanggal, atau kata-kata di tempat yang seharusnya berisi angka. Perintahnya dibuat redup, dan tipnya menjelaskan alasannya.

## Mengubah tampilannya

Perintah-perintah ini ada pada tab **Format Bagan**. Setiap perintah adalah satu langkah yang dapat diurungkan, dan bagan tetap mempertahankan warnanya serta tampilan lainnya.

- **Ubah Jenis Bagan** mengubah bagan menjadi jenis lain dengan angka yang sama. Mengubah ke jenis saham membutuhkan seri bagan dalam urutan yang diminta jenis tersebut; jika tidak, program akan memberi tahu urutannya dan membiarkan bagan apa adanya.
- **Judul Bagan** menampilkan atau menyembunyikan judul. **Edit Judul Bagan** mengubah katanya.
- **Legenda** adalah kunci yang menjelaskan warna mana untuk seri mana. Letakkan di kanan, atas, kiri, atau bawah, atau hilangkan.
- **Sumbu** menampilkan atau menyembunyikan garis kata-kata di bawah bagan (**kategori**) dan garis angka di sampingnya (**nilai**), dan memberi judul untuk masing-masing. Bagan lingkaran tidak memiliki sumbu.
- **Garis Kisi** menggambar garis tipis melintang pada bagan agar mata Anda lebih mudah mengikuti angkanya. Garis **utama** berada pada angka utama di samping, dan garis **kecil** berada di antaranya.
- **Gaya Bagan** memilih salah satu dari delapan gaya keseluruhan.
- **Label Data** menuliskan setiap angka pada kolom, titik, atau irisannya.

## Tab Bagan

Pilih bagan dan tab **Bagan** terbuka di samping tab **Format Bagan**. Semua yang ada di dalamnya mengubah bagan dalam satu langkah yang dapat diurungkan.

- **Bagian Bagan** menambah, menghapus, atau menempatkan bagian dari bagan: **Sumbu**, **Judul Sumbu**, **Judul Bagan**, **Label Data** (apa yang ditampilkan, di mana letaknya, dan tanda di antaranya), **Garis Kisi**, **Legenda**, **Bilah Kesalahan** (bilah pendek yang menunjukkan seberapa jauh sebuah angka mungkin meleset), **Garis** (garis jatuh, garis tinggi-rendah, dan batang naik-turun), **Tabel Data** (kisi angka di bawah bagan, dengan kolom untuk setiap kategori; daftarnya menyalakan dan mematikan tabel, serta mengatur garis di antara baris, garis di antara kolom, garis tepi, dan kunci legenda yang menampilkan warna setiap seri di samping namanya; tersedia untuk bagan kolom, garis, dan area), dan **Garis Tren** (garis yang menunjukkan arah angka menuju, dengan persamaannya jika Anda menginginkannya).
- **Tata Letak** mengatur beberapa bagian sekaligus, seperti judul, legenda, label, dan garis kisi.
- **Warna** memberi seri sekumpulan warna baru. **Tampilan** memberi seluruh bagan sebuah tampilan, seperti polos, bersih, gelap, atau lembut.
- **Tukar Baris dan Kolom** membalik angkanya: seri menjadi kata-kata di bawah titik, dan kata-kata itu menjadi seri.
- **Data Bagan** mendaftarkan seri. Centang yang akan digambar, ubah namanya, dan pindahkan ke atas atau ke bawah.
- **Edit Data** membuka tabel angka.
- **Jenis Bagan** menampilkan gambar setiap jenis. Pilih satu jenis untuk seluruh bagan, atau pilih jenis untuk setiap seri, seperti kolom dengan garis di atasnya.
- **Format Bagian Bagan** mengatur isian dan garis dari halaman bagan, dari area plot (kotak tempat tanda-tanda berdiri), atau dari satu seri. Untuk garis, juga diatur apakah garisnya halus dan tanda apa yang berdiri di setiap titik.
- **Pilihan Saat Ini** mendaftarkan bagian bagan: area bagan, area plot, dan setiap seri. Pilih satu, dan **Format Pilihan** membuka jendela format pada bagian tersebut. **Atur Ulang agar Sesuai Gaya** menghapus apa yang diatur pada bagian yang dipilih dan mengembalikan apa yang diberikan gaya bagan kepadanya. Untuk area bagan, itu berarti isiannya, garisnya, dan warna teks yang ditetapkan tampilan (teks terang pada tampilan gelap kembali ke warna teks tema). Untuk area plot, itu berarti isian dan garisnya. Untuk seri, itu berarti warnanya (yang diberikan pilihan Warna atau gaya bagan), garis tepinya, tanda-tandanya sebagaimana jenis bagan memilikinya, dan warna setiap titiknya; garis halus tetap halus jika jenis bagannya halus. Perintah ini tidak mengubah judul, legenda, label, sumbu, garis kisi, atau data, dan tidak melakukan apa pun pada bagian yang sudah sesuai. Ini adalah satu langkah Urungkan.
- **Format Sumbu Horizontal** dan **Format Sumbu Vertikal** mengatur angka terendah dan tertinggi, ukuran setiap langkah, urutannya, tempat sumbu lain memotong, tampilan angka, dan tanda skala.

## Tombol di samping bagan

Tiga tombol kecil berada di sebelah kanan bagan yang dipilih.

- **Elemen Bagan** (tanda plus) membuka menu yang sama dengan **Bagian Bagan**.
- **Warna dan Gaya Bagan** (kuas) mendaftarkan set warna dan tampilan.
- **Filter Bagan** (corong) mendaftarkan seri. Hapus centang pada seri untuk membiarkannya keluar dari gambar. Berkas tetap menyimpannya, sehingga seri itu kembali saat Anda mencentangnya lagi. Bagan selalu menampilkan setidaknya satu seri.

## Bagan dalam presentasi lain

Bagan dalam berkas **.pptx** terbuka sebagai bagan yang dapat Anda ubah, jika angkanya tersimpan di dalam bagan. Jika bagan membaca angkanya dari lembar kerja yang disimpan bersamanya, Anda dapat mengubah semuanya kecuali angkanya. Bagan dengan bagian yang tidak diubah JeffDeck, seperti efek khusus, dipertahankan apa adanya.

## Menyimpan, mencetak, dan PDF

- Berkas **.pptx** menyimpan bagan sebagai bagan, sehingga bagan itu terbuka sebagai bagan di sini dan di program lain.
- Berkas **.odp** tidak memiliki tempat untuk bagan yang dapat dibuka sebagai bagan di sini. JeffDeck menyimpan bagan sebagai gambar, dan pesan setelah penyimpanan memberi tahu Anda hal itu.
- **PDF** dan pencetakan menggambar bagan sebagai garis, bentuk, dan teks asli, bukan sebagai gambar, sehingga tetap tajam pada ukuran berapa pun.
