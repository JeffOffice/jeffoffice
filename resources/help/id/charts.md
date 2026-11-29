# Bagan
<!-- keywords: bagan, chart, grafik, bagan kolom, bagan batang, bagan garis, bagan lingkaran, bagan donat, donat, area, sebar, sisipkan bagan, data bagan, edit data, judul bagan, keterangan, legenda, label data, jenis bagan, format bagan, sumbu, judul sumbu, garis kisi, gaya bagan, garis tren, bilah kesalahan, warna bagan, tata letak cepat, format bagian bagan -->

**Bagan** mengubah angka menjadi gambar, seperti kolom, garis, atau irisan lingkaran. Topik ini menunjukkan cara memasang bagan pada halaman, cara mengetik angkanya, dan cara mengubah tampilannya.

## Memasang bagan pada halaman

1. Buka halaman tempat bagan akan diletakkan.
2. Klik **Sisipkan > Bagan**, lalu pilih jenisnya: kolom, kolom bertumpuk, kolom bertumpuk 100%, batang, batang bertumpuk, garis, garis dengan penanda, lingkaran, donat, area, area bertumpuk, sebar, radar, radar dengan penanda, radar terisi, high-low-close, open-high-low-close, volume-high-low-close, volume-open-high-low-close, gelembung, atau gelembung dengan efek 3-D.

Bagan **saham** menampilkan harga: sebuah garis untuk setiap kategori dari harga tertinggi hingga terendahnya, dengan titik kecil untuk harga penutupan, atau, jika ada harga pembukaan, sebuah batang di antara pembukaan dan penutupan (terang untuk kenaikan, gelap untuk penurunan). Bagan dibuat dari kolom Anda persis seperti urutannya, dari kiri ke kanan, dan tidak ada pemeriksaan apakah angkanya sesuai dengan posisinya, jadi susunlah dalam urutan ini: tinggi, rendah, dan penutupan; pembukaan, tinggi, rendah, dan penutupan; volume, tinggi, rendah, dan penutupan; atau volume, pembukaan, tinggi, rendah, dan penutupan. Jika kolom berada dalam urutan lain, bagan tetap digambar, tetapi tandanya berarti hal lain (titik penutupan berada pada kolom harga ketiga, dan kotak membentang dari kolom harga pertama hingga kolom harga terakhir). Pada bagan dengan volume, volume dibaca pada sumbu kiri dan harga dibaca pada sumbu kedua di sebelah kanan. Jika jumlah kolom tidak sesuai dengan jenisnya, JeffOffice memberi tahu berapa kolom yang dibutuhkan dan tidak membuat bagan.

Bagan **gelembung** menampilkan tiga angka untuk setiap titik: seberapa jauh ke samping titik itu (x), seberapa tinggi (y), dan seberapa besar gelembungnya (ukuran). Di JeffCrunch, pilih sel dengan nilai x di kolom pertama, lalu untuk setiap seri, sebuah kolom nilai y dan sebuah kolom ukuran, sehingga kolom setelah kolom pertama datang berpasangan, dan kolom terakhir yang tersisa menjadi seri yang semua gelembungnya berukuran sama (cara yang sama, dimiringkan, juga berlaku untuk baris). Dengan hanya dua kolom, setiap gelembung berukuran sama. Satu kolom atau satu baris saja ditolak dengan pesan, dan bagan tidak dibuat. Di Write, Deck, dan Pub, **Edit Data** mendaftarkan angka x terlebih dahulu, lalu secara berdampingan, angka y setiap seri beserta ukurannya. Gelembung terbesar kira-kira seperempat tinggi area plot bagan, dan setiap gelembung lainnya digambar sehingga luasnya, bukan lebarnya, sebanding dengan ukurannya. Gelembung berukuran 0, tanpa ukuran, atau berukuran bukan angka tidak digambar, begitu juga gelembung negatif kecuali Anda menampilkan gelembung negatif; gelembung negatif yang ditampilkan berwarna putih dengan garis tepi hitam tipis dan sebesar ukurannya tanpa tanda minus. Sumbu dibuat cukup lebar agar tidak ada gelembung yang terpotong, kecuali Anda mengatur sumbunya sendiri; jika begitu, gelembung dipotong di tepi area plot. Efek **3-D** memberi bayangan pada setiap gelembung seperti bola; gelembung tetap berupa lingkaran datar. Untuk mengubah cara gelembung digambar, klik tombol **Elemen Bagan** (+) lalu pilih **Gelembung**: **Skala Ukuran Gelembung** mengatur seberapa besar gelembung terbesar, dari 0 sampai 300 persen (100 adalah ukuran biasa, dan gelembung membesar lebih lambat daripada angkanya), **Tampilkan Gelembung Negatif** menggambar gelembung dengan ukuran negatif, dan **Ukuran Adalah Luas** atau **Ukuran Adalah Lebar** menentukan arti ukuran tersebut. **Tukar Baris dan Kolom** tidak ditawarkan untuk bagan gelembung, karena angka x, angka y, dan ukurannya bukan jenis angka yang sama. Mengubah bagan menjadi bagan gelembung menempatkan titiknya menurut nomor kategorinya (atau 1, 2, 3 untuk kata-kata) dan memberinya satu ukuran yang sama, dan mengubahnya kembali mempertahankan ukurannya. Bagan gelembung digambar dari sebagian gelembungnya jika ada lebih banyak daripada yang dapat ditampilkan gambar, dan yang terbesar selalu dipertahankan.

Bagan **bertumpuk** menumpuk seri di atas satu sama lain. Bagan **bertumpuk 100%** membuat setiap tumpukan memiliki tinggi yang sama, sehingga Anda melihat bagiannya. Bagan **sebar** menempatkan setiap titik sesuai dengan kedua angkanya.

Bagan muncul dengan angka contoh, di tengah halaman, dan tab **Format Bagan** terbuka. Bagan adalah objek seperti gambar atau bentuk: seret untuk memindahkannya, seret pegangan untuk mengubah ukurannya (bagan digambar ulang agar sesuai, sehingga tulisannya tetap berbentuk benar), dan putar dengan **Putar** pada grup **Atur**.

## Mengetik angka Anda sendiri

Pilih bagan lalu klik **Format Bagan > Edit Data**. Sebuah tabel terbuka.

- Kolom pertama berisi kata-kata di bawah titik (**kategori**), misalnya nama bulan.
- Baris pertama berisi nama setiap **seri**, yaitu satu kumpulan angka, misalnya satu produk.
- Sel lainnya berisi angkanya.

Klik **Tambah Baris** atau **Tambah Kolom** untuk menambah, atau **Hapus Baris Terakhir** atau **Hapus Kolom Terakhir** untuk mengurangi. Klik **OK**. Jika sebuah sel bukan angka, bagan tidak diubah, dan bilah status memberi tahu baris yang bermasalah. Sebuah bagan dapat memiliki hingga 200 kategori dan 24 seri.

Untuk bagan sebar, kolom pertama berisi angka yang menempatkan titik dari kiri ke kanan.

## Mengubah tampilannya

Perintah-perintah ini berada pada tab **Format Bagan**. Setiap perintah adalah satu langkah yang dapat diurungkan, dan bagan mempertahankan warnanya serta tampilan lainnya.

- **Ubah Jenis Bagan** mengubah bagan menjadi jenis lain dengan angka yang sama. Mengubah ke jenis saham memerlukan seri bagan dalam urutan yang diminta jenis itu; jika tidak, JeffOffice memberi tahu urutannya dan membiarkan bagan apa adanya.
- **Judul Bagan** menampilkan atau menyembunyikan judul. **Edit Judul Bagan** mengubah kata-katanya.
- **Keterangan** adalah kunci yang menunjukkan warna mana untuk seri mana. Letakkan di kanan, atas, kiri, atau bawah, atau hilangkan.
- **Sumbu** menampilkan atau menyembunyikan garis kata-kata di bawah bagan (**kategori**) dan garis angka di sampingnya (**nilai**), serta mengatur judul untuk masing-masing. Bagan lingkaran tidak memiliki sumbu.
- **Garis Kisi** menggambar garis tipis melintang pada bagan untuk membantu mata Anda mengikuti angka. Garis **utama** berada pada angka utama di sisi, dan garis **kecil** berada di antaranya.
- **Gaya Bagan** memilih salah satu dari delapan gaya keseluruhan.
- **Label Data** menuliskan setiap angka pada kolom, titik, atau irisannya.

## Menambahkan garis tren, bilah kesalahan, dan warna

Pilih bagan. Tiga tombol kecil berada di sampingnya, dan perintah yang sama terdapat pada tab **Format Bagan**.

- **Bagian Bagan** (tombol plus) menambah atau menghapus bagian bagan: judul, label, tabel angka, dan lainnya. Entrinya **Garis Tren** menggambar garis melalui titik-titik yang menunjukkan arah tujuannya (linear, eksponensial, dan jenis lainnya), dan dapat menuliskan persamaan garisnya pada bagan. Entrinya **Bilah Kesalahan** menggambar batang kecil pada setiap titik untuk menunjukkan seberapa jauh angka sebenarnya mungkin dari angka yang ditampilkan: jumlah tetap, persentase, atau sebaran angka.
- **Tata Letak** memilih salah satu dari beberapa penempatan siap pakai untuk judul, keterangan, dan label.
- **Warna** mengubah warna yang digunakan untuk menggambar seri. **Tampilan** (tombol kuas) memilih tampilan keseluruhan.
- **Filter Bagan** (tombol corong) menyembunyikan seri tanpa menghapus angkanya.
- **Format Bagan** membuka jendela untuk tampilan satu bagian: seluruh bagan, area plot, atau satu seri. **Format Sumbu Horizontal** dan **Format Sumbu Vertikal** mengatur rentang, langkah, dan format angka sebuah sumbu.
- **Pilihan Saat Ini** mendaftarkan bagian-bagian bagan: area bagan, area plot, dan setiap seri. Pilih salah satu, lalu **Format Pilihan** membuka jendela format pada bagian itu. **Atur Agar Sesuai Gaya** menghapus pengaturan pada bagian yang dipilih dan mengembalikan apa yang diberikan gaya bagan kepadanya. Untuk area bagan, itu berarti isiannya, garisnya, dan warna teks yang diberikan sebuah tampilan (teks terang pada tampilan gelap kembali ke warna teks tema). Untuk area plot, itu berarti isian dan garisnya. Untuk seri, itu berarti warnanya (yang diberikan pilihan Warna atau gaya bagan), garis tepinya, penandanya sebagaimana jenis bagan memilikinya, dan warna titik-titiknya; garis halus tetap ada jika jenis bagannya memang halus. Perintah ini tidak mengubah judul, keterangan, label, sumbu, garis kisi, atau data, dan tidak melakukan apa pun pada bagian yang sudah sesuai. Perintah ini adalah satu langkah Urungkan.
- **Data Bagan** dan **Tukar Baris dan Kolom** mengubah angka mana yang menjadi seri dan mana yang menjadi kategori.

Setiap perintah ini adalah satu langkah yang dapat diurungkan.

## Menyimpan, mencetak, dan PDF

- Berkas **.jpub** menyimpan bagan sebagai bagan, sehingga Anda dapat membukanya nanti dan mengubah angkanya.
- Berkas **.pub** tidak dapat menyimpan bagan yang dibuka program lain sebagai bagan. JeffPub menyimpan bagan sebagai gambarnya, dan memberi tahu berapa bagan yang disimpan dengan cara itu. Simpan salinan **.jpub** jika Anda ingin mengubah angkanya nanti.
- **PDF** dan pencetakan menggambar bagan sebagai garis, bentuk, dan teks sungguhan, bukan sebagai gambar, sehingga tetap tajam pada ukuran berapa pun.
