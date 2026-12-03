# Bagan
<!-- keywords: bagan, grafik, chart, diagram, bagan kolom, bagan batang, bagan garis, bagan lingkaran, donat, area, sebar, sisipkan bagan, data bagan, edit data, judul bagan, keterangan, label data, jenis bagan, format bagan, sumbu, judul sumbu, garis kisi, gaya bagan, bagian bagan, tata letak, warna, tampilan, tukar baris dan kolom, jenis bagan, format sumbu, bilah kesalahan, garis tren, filter bagan, elemen bagan -->

Sebuah **bagan** mengubah angka menjadi gambar, seperti kolom, garis, atau irisan lingkaran. Topik ini menjelaskan cara memasukkan bagan ke dalam dokumen, cara mengetik angkanya, dan cara mengubah tampilannya.

## Menyisipkan bagan

1. Letakkan kursor di tempat bagan akan dimasukkan.
2. Klik **Sisipkan > Bagan**, lalu pilih jenisnya: kolom, kolom bertumpuk, kolom 100% bertumpuk, batang, batang bertumpuk, garis, garis dengan penanda, lingkaran, donat, area, area bertumpuk, sebar, radar, radar dengan penanda, radar terisi, tinggi-rendah-tutup, buka-tinggi-rendah-tutup, volume-tinggi-rendah-tutup, volume-buka-tinggi-rendah-tutup, gelembung, atau gelembung dengan efek 3-D.

Sebuah bagan **saham** menampilkan harga: sebuah garis untuk setiap kategori dari harga tertinggi hingga terendah, dengan titik kecil untuk harga penutupan, atau, jika ada harga pembukaan, sebuah batang di antara pembukaan dan penutupan (terang untuk kenaikan, gelap untuk penurunan). Bagan dibuat dari kolom Anda persis seperti urutannya, dari kiri ke kanan, dan tidak ada pemeriksaan apakah angkanya sesuai dengan tempatnya. Karena itu, susunlah angkanya dalam urutan ini: tinggi, rendah, dan tutup; buka, tinggi, rendah, dan tutup; volume, tinggi, rendah, dan tutup; atau volume, buka, tinggi, rendah, dan tutup. Jika kolomnya berurutan lain, bagan tetap digambar, tetapi tandanya memiliki arti berbeda (titik penutupan berada pada kolom harga ketiga, dan kotak membentang dari kolom harga pertama ke kolom harga terakhir). Dengan volume, volume dibaca pada sumbu kiri, sedangkan harga dibaca pada sumbu kedua di sebelah kanan. Jika jumlah kolom tidak sesuai dengan jenisnya, JeffOffice memberi tahu berapa kolom yang dibutuhkan dan tidak membuat bagan.

Sebuah bagan **gelembung** menampilkan tiga angka untuk setiap titik: seberapa jauh ke samping (x), seberapa tinggi (y), dan seberapa besar gelembungnya (ukuran). Di JeffCrunch, pilih sel-sel berisi nilai x di kolom pertama, lalu untuk setiap seri, sebuah kolom nilai y dan sebuah kolom ukuran, sehingga kolom setelah kolom pertama datang berpasangan. Kolom terakhir yang tersisa menjadi seri yang gelembungnya semuanya berukuran sama. (Cara yang sama, jika diputar ke samping, juga berlaku untuk baris.) Dengan hanya dua kolom, setiap gelembung berukuran sama. Satu kolom atau satu baris saja ditolak dengan pesan, dan tidak ada bagan yang dibuat. Di Write, Deck, dan Pub, **Edit Data** mencantumkan angka x terlebih dahulu, lalu berdampingan, angka y setiap seri dan ukurannya.

Gelembung terbesar kira-kira seperempat tinggi area plot bagan, dan gelembung lainnya digambar sehingga luasnya, bukan lebarnya, sebanding dengan ukurannya. Gelembung berukuran 0, tanpa ukuran, atau berukuran bukan angka tidak digambar, begitu pula gelembung negatif kecuali Anda menampilkan gelembung negatif. Gelembung negatif yang ditampilkan berwarna putih dengan garis tepi hitam tipis, dan ukurannya sama dengan nilainya tanpa tanda minus. Sumbu dibuat cukup lebar agar tidak ada gelembung yang terpotong, kecuali Anda menentukan sumbunya sendiri; dalam hal itu, gelembung dipotong di tepi area plot. Efek **3-D** memberi setiap gelembung bayangan seperti bola, tetapi gelembung tetap berupa lingkaran datar.

Untuk mengubah cara gelembung digambar, klik tombol **Elemen Bagan** (+) lalu pilih **Gelembung**: **Skala Ukuran Gelembung** menentukan seberapa besar gelembung terbesar, dari 0 hingga 300 persen (100 adalah ukuran biasa, dan gelembung membesar lebih lambat daripada angkanya). **Tampilkan Gelembung Negatif** menggambar gelembung berukuran negatif. **Ukuran Adalah Luas** atau **Ukuran Adalah Lebar** menentukan arti ukurannya. **Tukar Baris dan Kolom** tidak ditawarkan untuk bagan gelembung, karena angka x, angka y, dan ukurannya bukan jenis angka yang sama. Jika sebuah bagan diubah menjadi bagan gelembung, titiknya ditempatkan menurut nomor kategorinya (atau 1, 2, 3 untuk kata-kata), dan semuanya diberi satu ukuran yang sama. Jika diubah kembali, ukurannya tetap tersimpan. Bagan gelembung digambar dari sebagian gelembungnya jika jumlahnya lebih banyak daripada yang dapat ditampilkan gambar, dan yang terbesar selalu dipertahankan.

Bagan **bertumpuk** menumpuk seri satu di atas yang lain. Bagan **100% bertumpuk** membuat setiap tumpukan memiliki tinggi yang sama, sehingga Anda melihat bagian-bagiannya. Bagan **sebar** menempatkan setiap titik sesuai dengan dua angkanya.

Bagan muncul dengan angka contoh, sejajar dengan teks, seperti huruf besar di awal paragraf. Tab **Format Bagan** terbuka.

## Mengambil bagan dari berkas

Letakkan kursor di tempat bagan akan dimasukkan, lalu klik **Sisipkan > Bagan > Dari Berkas**, dan pilih presentasi (.pptx), dokumen (.docx), atau buku kerja (.xlsx). Jika berkas itu berisi satu bagan, bagan tersebut langsung dimasukkan. Jika berisi lebih dari satu, sebuah daftar menunjukkan letak setiap bagan (slaid, lembar, atau paragraf tempat bagan itu berada). Pilih satu bagan, lalu klik **OK**. Paling banyak 200 bagan pertama dicantumkan, dan daftar akan memberi tahu jika ada lebih banyak.

- Bagan dimasukkan sejajar dengan teks, sebagai satu langkah Urungkan.
- Bagan dari presentasi atau dokumen dibawa bersama buku kerjanya. Jika kisi dapat menampung angkanya, **Edit Data** mengubah sel-selnya, sama seperti untuk setiap bagan yang memiliki buku kerja.
- Bagan dari buku kerja dibawa bersama angka yang ditampilkannya, bukan sel-sel buku kerjanya, dan bilah status memberi tahu Anda hal itu. Jika kisi dapat menampung angka tersebut, **Edit Data** mengubahnya di sini, dan tidak pernah mengubah buku kerjanya.
- Bagan adalah salinan. Tidak ada tautan ke berkas yang disimpan, dan perubahan berikutnya pada berkas tidak akan memengaruhinya. Buku kerja yang dinamai bagan dengan nama berkas atau alamat web tidak pernah dibuka: bagan tetap menyimpan angka yang ditampilkannya.
- Sebuah dokumen menyimpan paling banyak 300 buku kerja bagan, dengan total 64 MB untuk seluruh bagiannya. Bagan melebihi batas itu dibawa bersama angka yang ditampilkannya, dan bilah status memberi tahu Anda.
- Beberapa bagan hanya dapat dibaca: bagan ditampilkan apa adanya, angkanya tidak dapat diubah di sini, dan bilah status menjelaskan alasannya. Perintah untuk angkanya dinonaktifkan, dan tipnya menjelaskan hal yang sama.
- Bagan dengan jenis yang belum dapat digambar tercantum, tetapi jika dipilih, tidak ada yang dimasukkan dan sebuah pesan akan memberi tahu Anda.

## Mengetik angka sendiri

Pilih bagan, lalu klik **Format Bagan > Edit Data**. Sebuah tabel terbuka.

- Kolom pertama berisi kata-kata di bawah titik (**kategori**), misalnya nama bulan.
- Baris pertama berisi nama setiap **seri**, yaitu satu kumpulan angka, misalnya untuk satu produk.
- Sel-sel lainnya berisi angkanya.

Klik **Tambah Baris** atau **Tambah Kolom** untuk menambah, atau **Hapus Baris Terakhir** atau **Hapus Kolom Terakhir** untuk mengurangi. Klik **OK**. Jika sebuah sel bukan angka, bagan tidak diubah, dan bilah status memberi tahu Anda baris mana yang bermasalah. Sebuah bagan dapat memiliki hingga 200 kategori dan 24 seri.

Untuk bagan sebar, kolom pertama berisi angka yang menempatkan titik dari kiri ke kanan.

Bagan yang Anda buat di sini juga menyimpan sebuah buku kerja kecil (berkas lembar kerja) di dalam berkas Anda, dengan kata-kata dan angka yang sama, sehingga program lain dapat membuka data bagan tersebut. Kata-kata dalam bagan disimpan paling banyak 256 karakter, dan pemisah baris atau karakter kontrol lain menjadi spasi. Seri tanpa nama diberi nama **Seri1**, **Seri2**, dan seterusnya. Jika dokumen sudah menyimpan jumlah buku kerja maksimum, bilah status memberi tahu bahwa bagan tidak dapat menyimpan buku kerjanya, dan bagan menyimpan angkanya di dalam dirinya sendiri.

## Bagan yang disimpan program lain

Beberapa bagan yang disimpan program lain menyimpan angkanya dalam sebuah **buku kerja** (berkas lembar kerja) kecil yang tersimpan di dalam berkas Anda. Pilih bagan seperti itu, lalu klik **Format Bagan > Edit Data**. Tabel menampilkan sel-sel buku kerja tersebut yang dibaca bagan. Ubah sebuah angka, nama di bawah titik, atau nama seri, lalu klik **OK**. Perubahan masuk ke buku kerja dan bagan sekaligus, sebagai satu langkah Urungkan, sehingga program lain juga menampilkan angka baru.

Anda tidak dapat menambah atau menghapus baris atau kolom pada bagan seperti ini. **Data Bagan** dan **Tukar Baris dan Kolom** dinonaktifkan, karena bagan itu terikat pada sel-sel tersebut. Hal yang sama berlaku jika bagan membaca sel dalam berkas lain, dalam blok yang bukan satu kolom atau satu baris, atau pada sel yang berisi rumus, tanggal, atau kata-kata di tempat yang seharusnya angka. Perintahnya dinonaktifkan, dan tipnya menjelaskan alasannya.

## Mengubah tampilannya

Perintah-perintah ini ada di tab **Format Bagan**. Setiap perintah adalah satu langkah Urungkan, dan bagan tetap mempertahankan warnanya serta sisa tampilannya.

- **Ubah Jenis Bagan** mengubah bagan menjadi jenis lain dengan angka yang sama. Mengubah ke jenis saham membutuhkan urutan seri sesuai dengan yang diminta jenis tersebut. Jika tidak sesuai, bagan memberi tahu urutannya dan tetap dibiarkan apa adanya.
- **Judul Bagan** menampilkan atau menyembunyikan judul. **Edit Judul Bagan** mengubah katanya.
- **Keterangan** adalah kunci yang menunjukkan warna setiap seri. Letakkan di kanan, atas, kiri, atau bawah, atau hilangkan.
- **Sumbu** menampilkan atau menyembunyikan garis kata-kata di bawah bagan (**kategori**) dan garis angka di sampingnya (**nilai**), serta memberi judul pada masing-masing. Bagan lingkaran tidak memiliki sumbu.
- **Garis Kisi** menggambar garis tipis melintang pada bagan untuk membantu Anda mengikuti angkanya. Garis **utama** berada pada angka utama di sisi, dan garis **kecil** berada di antaranya.
- **Gaya Bagan** memilih salah satu dari delapan gaya keseluruhan.
- **Label Data** menuliskan setiap angka pada kolom, titik, atau irisannya.
- **Tata Letak Teks**, **Teks Alternatif**, serta **Tinggi** dan **Lebar** bekerja seperti pada gambar. Lihat [Menambahkan dan mengubah gambar](pictures).

## Tab Bagan

Pilih bagan, lalu tab **Bagan** terbuka di samping tab **Format Bagan**. Semua yang ada di sana mengubah bagan dalam satu langkah yang dapat Anda urungkan.

- **Bagian Bagan** menambah, menghapus, atau menempatkan bagian dari bagan: **Sumbu**, **Judul Sumbu**, **Judul Bagan**, **Label Data** (isinya, letaknya, dan tanda di antaranya), **Garis Kisi**, **Keterangan**, **Bilah Kesalahan** (batang pendek yang menunjukkan seberapa jauh sebuah angka mungkin meleset), **Garis** (garis jatuh, garis tinggi-rendah, dan bilah naik-turun), **Tabel Data** (kisi angka di bawah bagan, dengan kolom untuk setiap kategori; daftarnya menyalakan dan mematikan tabel, serta mengatur garis antarbaris, garis antarkolom, garis tepi, dan kunci keterangan yang menunjukkan warna setiap seri di samping namanya; tersedia untuk bagan kolom, garis, dan area), dan **Garis Tren** (garis yang menunjukkan arah angka, dengan persamaannya jika Anda inginkan).
- **Tata Letak** mengatur beberapa bagian sekaligus, seperti judul, keterangan, label, dan garis kisi.
- **Warna** memberi seri kumpulan warna baru. **Tampilan** memberi seluruh bagan suatu tampilan, seperti polos, bersih, gelap, atau lembut.
- **Tukar Baris dan Kolom** membalik angkanya: seri menjadi kata-kata di bawah titik, dan kata-kata itu menjadi seri.
- **Data Bagan** mencantumkan seri. Centang seri yang akan digambar, ubah namanya, dan pindahkan ke atas atau ke bawah.
- **Edit Data** membuka tabel angka.
- **Jenis Bagan** menampilkan gambar setiap jenis. Pilih satu jenis untuk seluruh bagan, atau pilih jenis untuk setiap seri, misalnya kolom dengan garis di atasnya.
- **Format Bagian Bagan** mengatur isian dan garis dari halaman bagan, dari plot (kotak tempat tanda-tanda berdiri), atau dari satu seri. Untuk garis, juga diatur apakah garis itu halus dan tanda apa yang berdiri di setiap titik.
- **Pilihan Saat Ini** mencantumkan bagian-bagian bagan: area bagan, area plot, dan setiap seri. Pilih satu, lalu **Format Pilihan** membuka jendela format pada bagian itu. **Atur Ulang agar Sesuai Gaya** menghapus apa yang diatur pada bagian yang dipilih dan mengembalikan apa yang diberikan gaya bagan kepadanya. Untuk area bagan, yang dikembalikan adalah isian, garis, dan warna teks yang diatur sebuah tampilan (teks terang pada tampilan gelap kembali ke warna teks tema). Untuk area plot, yang dikembalikan adalah isian dan garisnya. Untuk sebuah seri, yang dikembalikan adalah warnanya (yang diberikan pilihan Warna atau gaya bagan), garis tepinya, penandanya sesuai jenis bagan, dan warna titik-titiknya. Garis halus tetap halus jika jenis bagannya memang halus. Perintah ini tidak mengubah judul, keterangan, label, sumbu, garis kisi, atau data, dan tidak mengubah bagian yang sudah sesuai. Ini adalah satu langkah Urungkan.
- **Format Sumbu Horizontal** dan **Format Sumbu Vertikal** mengatur angka terkecil dan terbesar, ukuran setiap langkah, urutan, tempat sumbu lain memotong, tampilan angka, dan tanda skala.

## Tombol di samping bagan

Tiga tombol kecil berada di sebelah kanan bagan yang dipilih.

- **Elemen Bagan** (tanda plus) membuka menu yang sama dengan **Bagian Bagan**.
- **Warna dan Gaya Bagan** (kuas) mencantumkan set warna dan tampilan.
- **Filter Bagan** (corong) mencantumkan seri. Hilangkan centang pada sebuah seri untuk tidak menampilkannya pada gambar. Berkas tetap menyimpannya, sehingga seri itu muncul lagi saat Anda centang kembali. Bagan selalu menampilkan paling sedikit satu seri.

## Menyimpan bagan dalam berkas OpenDocument

Jika Anda menyimpan dokumen sebagai berkas **teks OpenDocument** (`.odt`), setiap bagan disimpan sebagai objek tersendiri dan akan terbuka lagi sebagai bagan yang dapat diubah. Jenis, angka, judul, keterangan, label, warna, sumbu, garis kisi, hingga empat garis tren untuk setiap seri, dan bilah kesalahan tetap dipertahankan. Beberapa bagian tidak sesuai dengan format itu, seperti tabel data, garis jatuh, garis tinggi-rendah, bilah naik-turun, serta bilah kesalahan yang nilainya Anda ketik. JeffWrite mencantumkan apa saja yang dihilangkan ketika Anda menyimpan.

## Bagan dalam dokumen lain

JeffWrite menampilkan bagan yang dimiliki sebuah dokumen dan mempertahankannya seperti semula. JeffWrite dapat mengubah jenis, judul, keterangan, dan label bagan yang dapat ditulisnya secara utuh. Jika sebuah bagan memiliki bagian yang tidak diubah JeffWrite, seperti efek khusus, JeffWrite memberi tahu Anda dan membiarkan bagan itu apa adanya. Jika bagan membaca angkanya dari lembar kerja yang disimpan bersamanya, Anda dapat mengubah semuanya kecuali angkanya.
