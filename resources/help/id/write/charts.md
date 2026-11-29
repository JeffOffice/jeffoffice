# Bagan

<!-- keywords: bagan, chart, grafik, bagan kolom, bagan batang, bagan garis, bagan lingkaran, bagan donat, area, sebaran, sisipkan bagan, data bagan, edit data, judul bagan, keterangan, label data, jenis bagan, format bagan, sumbu, judul sumbu, garis kisi, gaya bagan, bagian bagan, tata letak, warna, tampilan, tukar baris dan kolom, jenis bagan, format sumbu, bilah kesalahan, garis tren, filter bagan, elemen bagan -->

Sebuah **bagan** mengubah angka menjadi gambar, seperti kolom, garis, atau irisan lingkaran. Topik ini menjelaskan cara memasukkan bagan ke dalam dokumen, cara mengetik angkanya, dan cara mengubah tampilannya.

## Memasukkan bagan

1. Letakkan kursor di tempat bagan akan ditampilkan.
2. Klik **Sisipkan > Bagan**, lalu pilih jenisnya: kolom, kolom bertumpuk, kolom bertumpuk 100%, batang, batang bertumpuk, garis, garis dengan penanda, lingkaran, donat, area, area bertumpuk, sebar, radar, radar dengan penanda, radar terisi, high-low-close, open-high-low-close, volume-high-low-close, volume-open-high-low-close, gelembung, atau gelembung dengan efek 3-D.

Bagan **saham** menampilkan harga: sebuah garis untuk setiap kategori dari harga tertinggi hingga terendah, dengan titik kecil untuk harga penutupan, atau, jika ada harga pembukaan, sebuah batang di antara pembukaan dan penutupan (terang untuk kenaikan, gelap untuk penurunan). Bagan dibuat dari kolom Anda persis seperti urutannya, dari kiri ke kanan, dan tidak ada pemeriksaan apakah angkanya sesuai dengan posisinya, jadi urutkan angka sebagai berikut: tinggi, rendah, dan penutupan; pembukaan, tinggi, rendah, dan penutupan; volume, tinggi, rendah, dan penutupan; atau volume, pembukaan, tinggi, rendah, dan penutupan. Jika kolom berada dalam urutan lain, bagan tetap digambar, tetapi tandanya memiliki arti yang berbeda (titik penutupan berada pada kolom harga ketiga, dan kotak membentang dari kolom harga pertama ke kolom harga terakhir). Dengan volume, volume dibaca sebagai kolom pada sumbu kiri dan harga dibaca pada sumbu kedua di sebelah kanan. Jika jumlah kolom tidak sesuai dengan jenisnya, JeffOffice memberi tahu berapa banyak yang dibutuhkan dan tidak membuat bagan.

Bagan **gelembung** menampilkan tiga angka untuk setiap titik: seberapa jauh ke samping titik itu (x), seberapa tinggi (y), dan seberapa besar gelembungnya (ukuran). Di JeffCrunch, pilih sel dengan nilai x di kolom pertama, lalu untuk setiap seri, sebuah kolom nilai y dan sebuah kolom ukuran, sehingga kolom setelah kolom pertama datang berpasangan. Kolom terakhir yang tersisa menjadi seri dengan gelembung berukuran sama. (Hal yang sama berlaku jika datanya dalam baris.) Dengan hanya dua kolom, setiap gelembung berukuran sama. Satu kolom atau satu baris saja akan ditolak dengan pesan, dan bagan tidak dibuat. Di Write, Deck, dan Pub, **Edit Data** mencantumkan angka x terlebih dahulu, lalu berdampingan, angka y setiap seri beserta ukurannya. Gelembung terbesar kira-kira seperempat tinggi area plot bagan, dan gelembung lainnya digambar sehingga luasnya, bukan lebarnya, sebanding dengan ukurannya. Gelembung berukuran 0, tanpa ukuran, atau berukuran bukan angka tidak digambar, begitu pula gelembung negatif kecuali Anda menampilkan gelembung negatif. Gelembung negatif yang ditampilkan berwarna putih dengan garis tepi hitam tipis dan berukuran sama dengan nilainya tanpa tanda minus. Sumbu dibuat cukup lebar agar tidak ada gelembung yang terpotong, kecuali jika Anda menetapkannya sendiri; dalam hal itu gelembung dipotong di tepi area plot. Efek **3-D** memberi bayangan pada setiap gelembung seperti bola; gelembung tetap berupa lingkaran datar. Untuk mengubah tampilan gelembung, klik tombol **Elemen Bagan** (+) lalu pilih **Gelembung**: **Skala Ukuran Gelembung** menentukan seberapa besar gelembung terbesar, dari 0 hingga 300 persen (100 adalah ukuran biasa, dan gelembung membesar lebih lambat daripada angkanya); **Tampilkan Gelembung Negatif** menggambar gelembung dengan ukuran negatif; dan **Ukuran Adalah Luas** atau **Ukuran Adalah Lebar** menentukan arti ukuran. **Tukar Baris dan Kolom** tidak tersedia untuk bagan gelembung, karena angka x, angka y, dan ukurannya bukan jenis angka yang sama. Mengubah bagan menjadi bagan gelembung akan menempatkan titiknya berdasarkan angka kategorinya (atau 1, 2, 3 jika berupa kata) dan memberinya satu ukuran yang sama; mengubahnya kembali mempertahankan ukurannya. Bagan gelembung digambar dari sebagian gelembungnya jika jumlahnya terlalu banyak untuk ditampilkan dalam sebuah gambar, dan yang terbesar selalu dipertahankan.

Bagan **bertumpuk** menumpuk seri satu di atas yang lain. Bagan **bertumpuk 100%** membuat setiap tumpukan memiliki tinggi yang sama, sehingga Anda melihat proporsinya. Bagan **sebar** menempatkan setiap titik sesuai dengan dua angkanya.

Bagan muncul dengan angka contoh, sejajar dengan teks, seperti huruf besar di awal paragraf. Tab **Format Bagan** akan terbuka.

## Mengetik angka Anda sendiri

Pilih bagan lalu klik **Format Bagan > Edit Data**. Sebuah tabel akan terbuka.

- Kolom pertama berisi kata-kata di bawah titik (**kategori**), misalnya nama bulan.
- Baris pertama berisi nama setiap **seri**, yaitu satu kelompok angka, misalnya satu produk.
- Sel lainnya berisi angka.

Klik **Tambah Baris** atau **Tambah Kolom** untuk menambah, atau **Hapus Baris Terakhir** atau **Hapus Kolom Terakhir** untuk mengurangi. Klik **OK**. Jika sebuah sel bukan angka, bagan tidak akan berubah, dan bilah status akan memberi tahu baris mana yang bermasalah. Sebuah bagan dapat memiliki hingga 200 kategori dan 24 seri.

Untuk bagan sebar, kolom pertama berisi angka yang menempatkan titik dari kiri ke kanan.

## Bagan yang disimpan program lain

Beberapa bagan yang disimpan program lain menyimpan angkanya dalam sebuah **buku kerja** kecil (berkas lembar kerja) di dalam berkas Anda. Pilih bagan seperti itu lalu klik **Format Bagan > Edit Data**. Tabel memperlihatkan sel-sel buku kerja tersebut yang dibaca bagan. Ubah sebuah angka, nama di bawah titik, atau nama seri, lalu klik **OK**. Perubahan masuk ke buku kerja dan bagan sekaligus, sebagai satu langkah yang dapat diurungkan, sehingga program lain juga menampilkan angka baru.

Anda tidak dapat menambah atau menghapus baris atau kolom pada bagan seperti ini, dan **Data Bagan** serta **Tukar Baris dan Kolom** tampak redup, karena bagan terikat pada sel-sel tersebut. Hal yang sama berlaku jika bagan membaca sel di berkas lain, pada blok yang bukan satu kolom atau satu baris, atau pada sel yang berisi rumus, tanggal, atau kata di tempat yang seharusnya angka. Perintahnya tampak redup, dan tipnya menjelaskan alasannya.

## Mengubah tampilan

Perintah-perintah ini berada di tab **Format Bagan**. Setiap perintah merupakan satu langkah yang dapat diurungkan, dan bagan tetap mempertahankan warnanya serta bagian tampilan lainnya.

- **Ubah Jenis Bagan** mengubah bagan menjadi jenis lain dengan angka yang sama. Jika diubah ke jenis saham, seri bagan harus berada dalam urutan yang diminta jenis tersebut; jika tidak, program akan memberi tahu urutannya dan membiarkan bagan apa adanya.
- **Judul Bagan** menampilkan atau menyembunyikan judul. **Edit Judul Bagan** mengubah kata-katanya.
- **Keterangan** adalah kunci yang menunjukkan warna mana untuk seri mana. Letakkan di kanan, atas, kiri, atau bawah, atau hilangkan.
- **Sumbu** menampilkan atau menyembunyikan garis kata di bawah bagan (**kategori**) dan garis angka di sampingnya (**nilai**), serta menetapkan judul untuk masing-masing. Bagan lingkaran tidak memiliki sumbu.
- **Garis Kisi** menggambar garis tipis melintang pada bagan untuk membantu mata Anda mengikuti angka. Garis **utama** berada pada angka utama di sisi, dan garis **kecil** berada di antaranya.
- **Gaya Bagan** memilih salah satu dari delapan gaya keseluruhan.
- **Label Data** menuliskan setiap angka pada kolom, titik, atau irisannya.
- **Tata Letak Teks**, **Teks Alternatif**, serta **Tinggi** dan **Lebar** bekerja seperti pada gambar. Lihat [Menambah dan mengubah gambar](pictures).

## Tab Bagan

Pilih sebuah bagan dan tab **Bagan** akan terbuka di samping tab **Format Bagan**. Semua yang ada di dalamnya mengubah bagan dalam satu langkah yang dapat Anda urungkan.

- **Bagian Bagan** menambah, menghapus, atau menempatkan bagian bagan: **Sumbu**, **Judul Sumbu**, **Judul Bagan**, **Label Data** (isinya, posisinya, dan tanda di antaranya), **Garis Kisi**, **Keterangan**, **Bilah Kesalahan** (bilah pendek yang menunjukkan seberapa jauh sebuah angka mungkin meleset), **Garis** (garis jatuh, garis tinggi-rendah, dan batang naik-turun), **Tabel Data** (kisi angka di bawah bagan, dengan satu kolom untuk setiap kategori; daftarnya menyalakan dan mematikan tabel, serta mengatur garis di antara baris, garis di antara kolom, garis tepi, dan kunci keterangan, yaitu warna setiap seri di samping namanya; tersedia untuk bagan kolom, garis, dan area), dan **Garis Tren** (garis yang menunjukkan ke mana angka menuju, dengan persamaannya jika Anda menginginkannya).
- **Tata Letak** menetapkan beberapa bagian sekaligus, seperti judul, keterangan, label, dan garis kisi.
- **Warna** memberi seri satu set warna baru. **Tampilan** memberi seluruh bagan suatu tampilan, seperti polos, bersih, gelap, atau lembut.
- **Tukar Baris dan Kolom** membalik angka: seri menjadi kata di bawah titik, dan kata-kata tersebut menjadi seri.
- **Data Bagan** mencantumkan seri. Centang seri yang akan digambar, ubah namanya, dan pindahkan ke atas atau bawah.
- **Edit Data** membuka tabel angka.
- **Jenis Bagan** menampilkan gambar setiap jenis. Pilih satu jenis untuk seluruh bagan, atau pilih jenis untuk setiap seri, misalnya kolom dengan garis di atasnya.
- **Format Bagian Bagan** menetapkan isian dan garis pada latar bagan, pada area plot (kotak tempat tanda-tanda berada), atau pada satu seri. Untuk garis, juga ditentukan apakah garisnya halus dan tanda apa yang berada di setiap titik.
- **Pilihan Saat Ini** mencantumkan bagian-bagian bagan: area bagan, area plot, dan setiap seri. Pilih satu, lalu **Format Pilihan** membuka jendela format untuk bagian tersebut. **Atur Ulang agar Sesuai Gaya** menghapus apa yang telah ditetapkan pada bagian yang dipilih dan mengembalikan apa yang diberikan gaya bagan. Untuk area bagan, itu berarti isian, garis, dan warna teks yang ditetapkan sebuah tampilan (teks terang pada tampilan gelap kembali ke warna teks tema). Untuk area plot, itu berarti isian dan garisnya. Untuk seri, itu berarti warnanya (yang diberikan pilihan Warna atau gaya bagan), garis tepinya, penandanya sebagaimana jenis bagan memilikinya, dan warna titik-titiknya; garis halus tetap halus jika jenis bagannya halus. Perintah ini tidak mengubah judul, keterangan, label, sumbu, garis kisi, atau data, dan tidak berpengaruh pada bagian yang sudah sesuai. Perintah ini merupakan satu langkah Urungkan.
- **Format Sumbu Horizontal** dan **Format Sumbu Vertikal** menetapkan angka terendah dan tertinggi, ukuran setiap langkah, urutan, tempat sumbu lain memotong, tampilan angka, dan tanda skala.

## Tombol di samping bagan

Tiga tombol kecil berada di sebelah kanan bagan yang dipilih.

- **Elemen Bagan** (tanda plus) membuka menu yang sama dengan **Bagian Bagan**.
- **Warna dan Gaya Bagan** (kuas) mencantumkan set warna dan tampilan.
- **Filter Bagan** (corong) mencantumkan seri. Hapus centang pada seri untuk membiarkannya keluar dari gambar. Berkas tetap menyimpannya, sehingga seri akan kembali ketika Anda mencentangnya lagi. Bagan selalu mempertahankan setidaknya satu seri yang terlihat.

## Menyimpan bagan dalam berkas OpenDocument

Jika Anda menyimpan dokumen sebagai berkas **teks OpenDocument** (`.odt`), setiap bagan disimpan sebagai objek tersendiri, dan saat dibuka kembali, bagan tersebut tetap dapat diubah. Jenis, angka, judul, keterangan, label, warna, sumbu, garis kisi, hingga empat garis tren untuk setiap seri, dan bilah kesalahan tetap dipertahankan. Beberapa bagian tidak cocok dengan format itu, seperti tabel data, garis jatuh, garis tinggi-rendah, batang naik-turun, dan bilah kesalahan yang jumlahnya Anda ketik sendiri. JeffWrite mencantumkan apa saja yang tidak disertakan ketika Anda menyimpan.

## Bagan dalam dokumen lain

JeffWrite menampilkan bagan yang dimuat dalam sebuah dokumen dan mempertahankannya seperti semula. JeffWrite dapat mengubah jenis, judul, keterangan, dan label bagan yang dapat ditulis secara utuh. Jika sebuah bagan memiliki bagian yang tidak diubah JeffWrite, seperti efek khusus, program akan memberi tahu dan membiarkan bagan tersebut. Jika sebuah bagan membaca angkanya dari lembar kerja yang disimpan bersamanya, Anda dapat mengubah semuanya kecuali angkanya.
