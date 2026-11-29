# Bagan

<!-- keywords: bagan, grafik, diagram, bagan kolom, bagan batang, bagan garis, bagan lingkaran, bagan donat, area, sebaran, sisipkan bagan, data bagan, edit data, judul bagan, keterangan, label data, jenis bagan, format bagan, sumbu, judul sumbu, garis kisi, gaya bagan, bagian bagan, tata letak, warna, tampilan, tukar baris dan kolom, jenis bagan, format sumbu, bilah kesalahan, garis tren, filter bagan, elemen bagan -->

**Bagan** mengubah angka menjadi gambar, seperti kolom, garis, atau irisan lingkaran. Topik ini menjelaskan cara memasukkan bagan ke slaid, cara mengetik angkanya, dan cara mengubah tampilannya.

## Memasukkan bagan ke slaid

1. Buka slaid tempat bagan akan dimasukkan.
2. Klik **Sisipkan > Bagan**, lalu pilih jenisnya: kolom, kolom bertumpuk, kolom bertumpuk 100%, batang, batang bertumpuk, garis, garis dengan penanda, lingkaran, donat, area, area bertumpuk, sebar, radar, radar dengan penanda, radar terisi, high-low-close, open-high-low-close, volume-high-low-close, volume-open-high-low-close, gelembung, atau gelembung dengan efek 3-D.

Bagan **saham** menampilkan harga: sebuah garis untuk setiap kategori dari harga tertinggi hingga terendah, dengan titik kecil untuk harga penutup, atau, jika ada harga pembukaan, sebuah batang antara harga pembukaan dan penutupan (terang untuk kenaikan, gelap untuk penurunan). Bagan dibuat dari kolom Anda persis seperti urutannya, dari kiri ke kanan, dan tidak ada pemeriksaan apakah angkanya sesuai dengan posisinya, jadi susunlah dalam urutan ini: tertinggi, terendah, dan penutupan; pembukaan, tertinggi, terendah, dan penutupan; volume, tertinggi, terendah, dan penutupan; atau volume, pembukaan, tertinggi, terendah, dan penutupan. Jika kolom berada dalam urutan lain, bagan tetap digambar, tetapi tandanya memiliki arti yang berbeda (titik untuk penutupan berada pada kolom harga ketiga, dan kotak membentang dari kolom harga pertama hingga kolom harga terakhir). Dengan volume, volume dibaca sebagai kolom pada sumbu kiri dan harga dibaca pada sumbu kedua di sebelah kanan. Jika jumlah kolom tidak sesuai dengan jenisnya, JeffOffice memberi tahu berapa banyak kolom yang dibutuhkan dan tidak membuat bagan.

Bagan **gelembung** menampilkan tiga angka untuk setiap titik: seberapa jauh ke samping titik itu (x), seberapa tinggi (y), dan seberapa besar gelembungnya (ukuran). Di JeffCrunch, pilih sel berisi nilai x di kolom pertama, lalu untuk setiap seri, sebuah kolom nilai y dan sebuah kolom ukuran, sehingga kolom setelah kolom pertama datang berpasangan. Kolom terakhir yang tersisa menjadi seri dengan gelembung yang semuanya berukuran sama (cara yang sama, jika diputar ke samping, juga berlaku untuk baris). Dengan hanya dua kolom, setiap gelembung berukuran sama. Satu kolom atau satu baris saja ditolak dengan pesan, dan bagan tidak dibuat. Di Write, Deck, dan Pub, **Edit Data** mencantumkan angka x terlebih dahulu, lalu secara berdampingan, angka y setiap seri dan ukurannya. Gelembung terbesar kira-kira seperempat tinggi area plot bagan, dan setiap gelembung lainnya digambar sehingga luasnya, bukan lebarnya, sebanding dengan ukurannya. Gelembung berukuran 0, tanpa ukuran, atau berukuran bukan angka tidak digambar, begitu pula gelembung negatif kecuali Anda menampilkan gelembung negatif; gelembung negatif yang ditampilkan berwarna putih dengan garis tepi hitam tipis dan sebesar ukurannya tanpa tanda minus. Sumbu dibuat cukup lebar agar tidak ada gelembung yang terpotong, kecuali Anda menetapkannya sendiri; dalam hal itu gelembung dipotong di tepi plot. Efek **3-D** memberi bayangan pada setiap gelembung seperti bola; gelembung tetap berupa lingkaran datar. Untuk mengubah cara gelembung digambar, klik tombol **Elemen Bagan** (+) lalu pilih **Gelembung**: **Skala Ukuran Gelembung** menentukan seberapa besar gelembung terbesar, dari 0 hingga 300 persen (100 adalah ukuran biasa, dan gelembung membesar lebih lambat daripada angkanya), **Tampilkan Gelembung Negatif** menggambar gelembung berukuran negatif, dan **Ukuran Adalah Luas** atau **Ukuran Adalah Lebar** menentukan arti ukuran. **Tukar Baris dan Kolom** tidak tersedia untuk bagan gelembung, karena angka x, angka y, dan ukurannya bukan jenis angka yang sama. Mengubah bagan menjadi bagan gelembung menempatkan titiknya berdasarkan angka kategorinya (atau 1, 2, 3 jika berupa kata) dan memberi mereka satu ukuran; mengubahnya kembali mempertahankan ukurannya. Bagan gelembung digambar dari sebagian gelembungnya jika jumlahnya lebih banyak daripada yang dapat ditampilkan gambar, dan yang terbesar selalu dipertahankan.

Bagan **bertumpuk** menumpuk seri satu di atas yang lain. Bagan **bertumpuk 100%** membuat setiap tumpukan memiliki tinggi yang sama, sehingga Anda melihat proporsinya. Bagan **sebar** menempatkan setiap titik sesuai dengan dua angkanya.

Bagan muncul dengan angka contoh, di tengah slaid, dan tab **Format Bagan** terbuka. Bagan adalah objek seperti gambar atau bentuk: seret untuk memindahkannya, seret pegangan untuk mengubah ukurannya (bagan digambar ulang agar pas, sehingga tulisannya tetap berbentuk benar), dan putar dengan **Putar** di grup **Gambar** pada tab **Beranda**.

## Mengetik angka Anda sendiri

Pilih bagan lalu klik **Format Bagan > Edit Data**. Sebuah tabel terbuka.

- Kolom pertama berisi kata-kata di bawah titik (**kategori**), misalnya nama bulan.
- Baris pertama berisi nama setiap **seri**, yaitu satu kelompok angka, misalnya satu produk.
- Sel lainnya berisi angkanya.

Klik **Tambah Baris** atau **Tambah Kolom** untuk menambah, atau **Hapus Baris Terakhir** atau **Hapus Kolom Terakhir** untuk mengurangi. Klik **OK**. Jika sebuah sel bukan angka, bagan tidak diubah, dan bilah status memberi tahu baris mana yang bermasalah. Sebuah bagan dapat memiliki hingga 200 kategori dan 24 seri.

Untuk bagan sebar, kolom pertama berisi angka yang menempatkan titik dari kiri ke kanan.

## Bagan yang disimpan program lain

Beberapa bagan yang disimpan program lain menyimpan angkanya di dalam sebuah **buku kerja** kecil (berkas lembar kerja) yang tersimpan di dalam berkas Anda. Pilih bagan seperti itu lalu klik **Format Bagan > Edit Data**. Tabel menampilkan sel-sel buku kerja yang dibaca bagan. Ubah sebuah angka, nama di bawah titik, atau nama seri, lalu klik **OK**. Perubahan masuk ke buku kerja dan bagan sekaligus, sebagai satu langkah yang dapat diurungkan, sehingga program lain juga menampilkan angka baru.

Anda tidak dapat menambah atau menghapus baris atau kolom pada bagan seperti ini, dan **Data Bagan** serta **Tukar Baris dan Kolom** tampak redup, karena bagan terikat pada sel-sel tersebut. Hal yang sama berlaku jika bagan membaca sel dalam berkas lain, dalam blok yang bukan satu kolom atau satu baris, atau dalam sel yang berisi rumus, tanggal, atau kata di tempat yang seharusnya angka. Perintahnya tampak redup, dan tip-nya menjelaskan alasannya.

## Mengubah tampilannya

Perintah-perintah ini ada di tab **Format Bagan**. Setiap perintah adalah satu langkah yang dapat diurungkan, dan bagan mempertahankan warnanya serta tampilan lainnya.

- **Ubah Jenis Bagan** mengubah bagan menjadi jenis lain dengan angka yang sama. Mengubah ke jenis saham membutuhkan seri bagan dalam urutan yang diminta jenis tersebut; jika tidak, program memberi tahu urutannya dan membiarkan bagan apa adanya.
- **Judul Bagan** menampilkan atau menyembunyikan judul. **Edit Judul Bagan** mengubah tulisannya.
- **Keterangan** adalah kunci yang menjelaskan warna mana untuk seri mana. Letakkan di kanan, atas, kiri, atau bawah, atau hilangkan.
- **Sumbu** menampilkan atau menyembunyikan garis kata di bawah bagan (**kategori**) dan garis angka di sampingnya (**nilai**), serta menetapkan judul untuk masing-masing. Bagan lingkaran tidak memiliki sumbu.
- **Garis Kisi** menggambar garis tipis melintang pada bagan untuk membantu mata mengikuti angka. Garis **utama** berada pada angka utama di samping, dan garis **kecil** berada di antaranya.
- **Gaya Bagan** memilih salah satu dari delapan gaya keseluruhan.
- **Label Data** menuliskan setiap angka pada kolom, titik, atau irisannya.

## Tab Bagan

Pilih bagan dan tab **Bagan** terbuka di samping tab **Format Bagan**. Semua yang ada di sini mengubah bagan dalam satu langkah yang dapat Anda urungkan.

- **Bagian Bagan** menambah, menghapus, atau menempatkan bagian bagan: **Sumbu**, **Judul Sumbu**, **Judul Bagan**, **Label Data** (isinya, letaknya, dan tanda di antaranya), **Garis Kisi**, **Keterangan**, **Bilah Kesalahan** (bilah pendek yang menunjukkan seberapa jauh sebuah angka mungkin meleset), **Garis** (garis jatuh, garis tinggi-rendah, dan batang naik-turun), **Tabel Data** (kisi angka di bawah bagan, dengan kolom untuk setiap kategori; daftarnya menyalakan dan mematikan tabel, serta menetapkan garis antarbaris, garis antarkolom, garis tepi, dan kunci keterangan, yaitu warna setiap seri di samping namanya; tersedia untuk bagan kolom, garis, dan area), dan **Garis Tren** (garis yang menunjukkan ke mana arah angka, dengan persamaannya jika Anda menginginkannya).
- **Tata Letak** menetapkan beberapa bagian sekaligus, seperti judul, keterangan, label, dan garis kisi.
- **Warna** memberi seri sekumpulan warna baru. **Tampilan** memberi seluruh bagan tampilan, seperti polos, bersih, gelap, atau lembut.
- **Tukar Baris dan Kolom** membalik angkanya: seri menjadi kata di bawah titik, dan kata-kata itu menjadi seri.
- **Data Bagan** menampilkan daftar seri. Centang seri yang akan digambar, ubah namanya, dan pindahkan ke atas atau ke bawah.
- **Edit Data** membuka tabel angka.
- **Jenis Bagan** menampilkan gambar setiap jenis. Pilih satu jenis untuk seluruh bagan, atau pilih jenis untuk setiap seri, misalnya kolom dengan garis di atasnya.
- **Format Bagian Bagan** menetapkan isian dan garis tepi halaman bagan, area plot (kotak tempat tanda-tanda berdiri), atau satu seri. Untuk garis, ini juga menetapkan apakah garis dihaluskan dan tanda apa yang berdiri di setiap titik.
- **Pilihan Saat Ini** mencantumkan bagian-bagian bagan: area bagan, area plot, dan setiap seri. Pilih salah satu, lalu **Format Pilihan** membuka jendela format pada bagian tersebut. **Atur Ulang agar Sesuai Gaya** menghapus apa yang diatur pada bagian yang dipilih dan mengembalikan apa yang diberikan gaya bagan kepadanya. Untuk area bagan, itu adalah isiannya, garis tepinya, dan warna teks yang ditetapkan sebuah tampilan (teks terang pada tampilan gelap kembali ke warna teks tema). Untuk area plot, itu adalah isian dan garis tepinya. Untuk seri, itu adalah warnanya (yang diberikan pilihan Warna atau gaya bagan), garis tepinya, tandanya seperti yang dimiliki jenis bagan, dan warna titik-titiknya; garis halus tetap halus jika jenis bagannya halus. Perintah ini tidak mengubah judul, keterangan, label, sumbu, garis kisi, atau data, dan tidak melakukan apa pun pada bagian yang sudah sesuai. Ini adalah satu langkah Urungkan.
- **Format Sumbu Horizontal** dan **Format Sumbu Vertikal** menetapkan angka terendah dan tertinggi, ukuran setiap langkah, urutan, tempat sumbu lain berpotongan, tampilan angka, dan tanda skala.

## Tombol di samping bagan

Tiga tombol kecil berada di sebelah kanan bagan yang dipilih.

- **Elemen Bagan** (tanda plus) membuka menu yang sama dengan **Bagian Bagan**.
- **Warna dan Gaya Bagan** (kuas) mencantumkan kumpulan warna dan tampilan.
- **Filter Bagan** (corong) mencantumkan seri. Hilangkan centang pada sebuah seri agar tidak ditampilkan. Berkas tetap menyimpannya, sehingga seri itu kembali saat Anda mencentangnya lagi. Bagan selalu menampilkan setidaknya satu seri.

## Bagan dalam presentasi lain

Bagan dalam berkas **.pptx** terbuka sebagai bagan yang dapat Anda ubah, jika angkanya tersimpan di dalam bagan. Jika bagan membaca angkanya dari lembar kerja yang disimpan bersamanya, Anda dapat mengubah semuanya kecuali angkanya. Bagan dengan bagian yang tidak diubah JeffDeck, seperti efek khusus, disimpan apa adanya.

## Menyimpan, mencetak, dan PDF

- Berkas **.pptx** menyimpan bagan sebagai bagan, sehingga terbuka sebagai bagan di sini dan di program lain.
- Berkas **.odp** tidak memiliki tempat untuk bagan yang terbuka sebagai bagan di sini. JeffDeck menyimpan bagan sebagai gambar, dan pesan setelah penyimpanan memberi tahu hal ini.
- **PDF** dan pencetakan menggambar bagan sebagai garis, bentuk, dan teks asli, bukan sebagai gambar, sehingga tetap tajam pada ukuran apa pun.
