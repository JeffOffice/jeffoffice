# Bagan
<!-- keywords: bagan, grafik, diagram, bagan kolom, bagan batang, bagan garis, bagan lingkaran, bagan donat, bagan area, sebaran, sisipkan bagan, bagan dari berkas, bawa bagan, data bagan, edit data, judul bagan, keterangan, label data, jenis bagan, format bagan, sumbu, judul sumbu, garis kisi, gaya bagan, garis tren, bilah kesalahan, warna bagan, tata letak cepat, format bagian bagan -->

**Bagan** mengubah angka menjadi gambar, seperti kolom, garis, atau irisan lingkaran. Topik ini menjelaskan cara menempatkan bagan di halaman, cara mengetik angkanya, dan cara mengubah tampilannya.

## Menempatkan bagan di halaman

1. Buka halaman tempat bagan akan diletakkan.
2. Klik **Sisipkan > Bagan**, lalu pilih jenisnya: kolom, kolom bertumpuk, kolom 100% bertumpuk, batang, batang bertumpuk, garis, garis dengan penanda, lingkaran, donat, area, area bertumpuk, sebaran, radar, radar dengan penanda, radar terisi, high-low-close, open-high-low-close, volume-high-low-close, volume-open-high-low-close, gelembung, atau gelembung dengan efek 3-D.

Bagan **saham** menampilkan harga: sebuah garis untuk setiap kategori dari harga tertinggi hingga terendahnya, dengan titik kecil untuk penutupan, atau, jika ada pembukaan, sebuah batang di antara pembukaan dan penutupan (terang untuk kenaikan, gelap untuk penurunan). Bagan dibuat dari kolom Anda persis seperti urutannya, dari kiri ke kanan, dan tidak ada pemeriksaan apakah angkanya sesuai dengan posisinya. Karena itu, urutkan angkanya sebagai berikut: tinggi, rendah, dan penutupan; atau pembukaan, tinggi, rendah, dan penutupan; atau volume, tinggi, rendah, dan penutupan; atau volume, pembukaan, tinggi, rendah, dan penutupan. Jika kolom berada dalam urutan lain, bagan tetap digambar, tetapi tandanya memiliki arti lain (titik penutupan berada pada kolom harga ketiga, dan kotak membentang dari kolom harga pertama hingga kolom harga terakhir). Pada jenis dengan volume, volume dibaca dari kolom pada sumbu kiri, sedangkan harga dibaca dari sumbu kedua di sisi kanan. Jika jumlah kolom tidak sesuai dengan jenisnya, JeffOffice memberi tahu berapa banyak yang dibutuhkan dan tidak membuat bagan.

Bagan **gelembung** menampilkan tiga angka untuk setiap titik: seberapa jauh ke samping (x), seberapa tinggi (y), dan seberapa besar gelembungnya (ukuran). Di JeffCrunch, pilih sel dengan nilai x di kolom pertama, lalu untuk setiap seri, sebuah kolom nilai y dan sebuah kolom ukuran, sehingga kolom setelah kolom pertama datang berpasangan. Kolom terakhir yang tersisa menjadi seri dengan gelembung yang semuanya berukuran sama. (Susunan yang sama, jika diputar ke samping, juga berlaku untuk baris.) Jika hanya ada dua kolom, setiap gelembung berukuran sama. Satu kolom atau satu baris saja ditolak dengan pesan, dan tidak ada bagan yang dibuat. Di Tulis, Dek, dan Publikasi, **Edit Data** mendaftar nilai x lebih dulu, lalu secara berdampingan, nilai y setiap seri beserta ukurannya. Gelembung terbesar kira-kira seperempat tinggi area plot bagan, dan setiap gelembung lain digambar sehingga **luasnya**, bukan lebarnya, sebanding dengan ukurannya. Gelembung berukuran 0, tanpa ukuran, atau berukuran bukan angka tidak digambar, begitu pula gelembung negatif kecuali Anda menampilkan gelembung negatif. Gelembung negatif yang ditampilkan berwarna putih dengan garis tepi hitam tipis, dan besarnya sama dengan ukurannya tanpa tanda minus. Sumbu dibuat cukup lebar agar tidak ada gelembung yang terpotong, kecuali Anda menetapkannya sendiri; dalam hal itu, gelembung dipotong di tepi area plot. Efek **3-D** memberi bayangan pada setiap gelembung seperti bola; gelembung tetap berupa lingkaran datar. Untuk mengubah cara gelembung digambar, klik tombol **Elemen Bagan** (+) lalu pilih **Gelembung**: **Skala Ukuran Gelembung** menentukan seberapa besar gelembung terbesar, dari 0 sampai 300 persen (100 adalah ukuran biasa, dan gelembung membesar lebih lambat daripada angkanya); **Tampilkan Gelembung Negatif** menggambar gelembung dengan ukuran negatif; dan **Ukuran Adalah Luas** atau **Ukuran Adalah Lebar** menentukan arti ukuran. **Tukar Baris dan Kolom** tidak ditawarkan untuk bagan gelembung, karena nilai x, nilai y, dan ukurannya bukan jenis angka yang sama. Mengubah bagan menjadi bagan gelembung menempatkan titik-titiknya menurut nomor kategorinya (atau 1, 2, 3 jika berupa kata) dan memberinya satu ukuran yang sama; mengubahnya kembali mempertahankan ukurannya. Bagan gelembung digambar hanya sebagian gelembungnya jika jumlahnya terlalu banyak untuk ditampilkan dalam gambar, tetapi yang terbesar selalu dipertahankan.

Bagan **bertumpuk** menumpuk seri satu di atas yang lain. Bagan **100% bertumpuk** membuat setiap tumpukan memiliki tinggi yang sama, sehingga Anda melihat proporsinya. Bagan **sebaran** menempatkan setiap titik sesuai dengan kedua angkanya.

Bagan muncul dengan angka contoh, di tengah halaman, dan tab **Format Bagan** terbuka. Bagan adalah objek seperti gambar atau bentuk: seret untuk memindahkannya, seret pegangan untuk mengubah ukurannya (bagan digambar ulang agar sesuai, sehingga tulisannya tetap berbentuk benar), dan putar dengan **Putar** pada grup **Atur**.

## Membawa bagan dari berkas

Klik **Sisipkan > Bagan > Dari Berkas**, lalu pilih presentasi (.pptx), dokumen (.docx), atau buku kerja (.xlsx). Jika berkas itu berisi satu bagan, bagan tersebut langsung dimasukkan. Jika berisi lebih dari satu, daftar akan menunjukkan letak masing-masing (slaid, lembar, atau paragraf yang mendahuluinya); pilih satu dan klik **OK**. Paling banyak 200 bagan pertama didaftarkan, dan daftar akan memberi tahu jika ada lebih banyak.

- Bagan dimasukkan di tengah halaman sebagai satu langkah yang dapat diurungkan.
- Bagan dari presentasi atau dokumen dibawa bersama buku kerjanya. Jika kisi dapat menampung angkanya, **Edit Data** mengubah sel-selnya, sama seperti untuk bagan lain yang memiliki buku kerja.
- Bagan dari buku kerja dibawa bersama angka yang ditampilkannya, bukan sel-sel buku kerjanya, dan bilah status memberi tahu Anda hal ini. Jika kisi dapat menampung angka tersebut, **Edit Data** mengubahnya di sini, dan tidak pernah mengubah buku kerja.
- Bagan adalah salinan. Tidak ada tautan ke berkas yang disimpan, dan perubahan berikutnya pada berkas tidak akan memengaruhinya.
- Buku kerja yang dirujuk bagan melalui nama berkas atau alamat web tidak pernah dibuka: bagan tetap menyimpan angka yang ditampilkannya, dan bilah status menyatakan bahwa buku kerjanya tidak dapat disimpan.
- Beberapa bagan dimasukkan hanya-baca: bagan ditampilkan apa adanya, angkanya tidak dapat diubah di sini, dan bilah status menjelaskan alasannya (misalnya, bagan memiliki bagian yang dipertahankan apa adanya, atau membaca sel yang tidak dapat diikuti kisi). Perintah untuk angkanya dinonaktifkan, dan tooltip-nya menjelaskan hal yang sama.
- Bagan dengan jenis yang belum dapat digambar tetap didaftarkan, tetapi memilihnya tidak memasukkan apa pun, dan sebuah pesan akan memberi tahu Anda.

## Mengetik angka Anda sendiri

Pilih bagan lalu klik **Format Bagan > Edit Data**. Sebuah tabel akan terbuka.

- Kolom pertama berisi kata-kata di bawah titik (**kategori**), misalnya nama bulan.
- Baris pertama berisi nama setiap **seri**, yaitu satu kumpulan angka, misalnya satu produk.
- Sel lainnya berisi angkanya.

Klik **Tambah Baris** atau **Tambah Kolom** untuk menambah, atau **Hapus Baris Terakhir** atau **Hapus Kolom Terakhir** untuk mengurangi. Klik **OK**. Jika sebuah sel bukan angka, bagan tidak diubah, dan bilah status memberi tahu Anda baris mana yang bermasalah. Bagan dapat memiliki hingga 200 kategori dan 24 seri.

Untuk bagan sebaran, kolom pertama berisi angka yang menempatkan titik dari kiri ke kanan.

## Bagan dengan buku kerja: rumus diizinkan

Bagan yang memiliki buku kerja di belakangnya (yang dibuat di sini, atau yang datang bersama buku kerjanya) akan membuka buku kerja itu sebagai lembar saat Anda klik **Format Bagan > Edit Data**. Ketik di sel mana pun, gunakan bilah rumus di atas sel, dan gunakan tab jika buku kerja memiliki lebih dari satu lembar. Angka yang dibaca bagan boleh berupa rumus, seperti `=SUM(B2:B5)`, atau rujukan ke sel pada lembar lain dalam buku kerja yang sama. Klik **Selesai** dan bagan akan menampilkan isi sel saat ini. Buku kerja, dengan rumusnya, dan angka bagan disimpan bersama sebagai satu langkah yang dapat diurungkan. **Batal** atau **Esc** tidak mengubah apa pun.

Lembar ini tidak pernah membuka berkas lain atau mengambil apa pun dari web. Buku kerja yang sangat besar tidak dibuka sebagai lembar. Jika Anda menambah baris atau kolom di atas atau di dalam sel yang dibaca bagan, bagan akan mengikutinya. Jika Anda menambah, menghapus, mengganti nama, atau memindahkan lembar, atau menghapus sel yang dibaca bagan, lembar akan memberi tahu Anda, dan **Selesai** menunggu sampai Anda membatalkannya.

Sel yang dibaca bagan diberi warna, dan sebuah garis di atas sel menyebutkan namanya. Untuk menambah seri ke bagan yang dibuat di sini, isi kolom tepat di sebelah kanan seri terakhir, dengan namanya di atas dan angka di bawahnya. Untuk menambah titik, isi baris tepat di bawah yang terakhir. Pilih **Selesai** dan bagan akan menerimanya. Untuk menghapus seri atau titik terakhir, kosongkan kolom atau barisnya. Celah, yaitu kolom atau baris kosong di antaranya, tidak diambil; sel kosong, atau galat seperti #DIV/0!, menjadi celah dalam bagan.

**Pilih Data** dan **Tukar Baris dan Kolom** tetap tersedia untuk bagan yang dibuat di sini selama sel-selnya berdampingan seperti ini. Keduanya membuat buku kerja kembali dari angka yang dipegang bagan, sehingga rumus menjadi hasilnya (Urungkan akan mengembalikannya). Jika Anda memindahkan sel-sel itu berjauhan, misalnya dengan menyisipkan kolom di antara dua seri, **Selesai** akan memberi tahu Anda dan memberi kesempatan untuk kembali. Seri yang Anda sembunyikan dengan filter bagan tetap tersembunyi saat Anda mengedit data, dan lembar menampilkan semua selnya.

Bagan yang Anda buat di sini juga menyimpan buku kerja kecil (berkas lembar sebar) di dalam berkas Anda, dengan kata-kata dan angka yang sama, sehingga program lain dapat membuka data bagan tersebut. Kata-kata dalam bagan menyimpan paling banyak 256 karakter, dan jeda baris atau karakter kendali lainnya menjadi spasi. Seri tanpa nama diberi nama Series1, Series2, dan seterusnya. Jika dokumen sudah menyimpan jumlah buku kerja maksimum, bilah status akan menyatakan bahwa bagan tidak dapat menyimpan buku kerjanya, dan bagan menyimpan angkanya di dalam dirinya sendiri.

## Mengubah tampilannya

Perintah-perintah ini berada pada tab **Format Bagan**. Setiap perintah ini adalah satu langkah yang dapat diurungkan, dan bagan tetap mempertahankan warnanya serta tampilan lainnya.

- **Ubah Jenis Bagan** mengubah bagan menjadi jenis lain dengan angka yang sama. Mengubah ke jenis saham membutuhkan seri bagan dalam urutan yang diminta jenis tersebut; jika tidak, program akan memberi tahu urutannya dan membiarkan bagan apa adanya.
- **Judul Bagan** menampilkan atau menyembunyikan judul. **Edit Judul Bagan** mengubah tulisannya.
- **Keterangan** adalah kunci yang menjelaskan warna mana untuk seri mana. Letakkan di kanan, atas, kiri, atau bawah, atau hilangkan.
- **Sumbu** menampilkan atau menyembunyikan garis kata di bawah bagan (**kategori**) dan garis angka di sampingnya (**nilai**), serta memberi judul untuk masing-masing. Bagan lingkaran tidak memiliki sumbu.
- **Garis Kisi** menggambar garis tipis melintang pada bagan untuk membantu mata Anda mengikuti angka. Garis **utama** berada pada angka pokok di sisi, dan garis **minor** berada di antaranya.
- **Gaya Bagan** memilih salah satu dari delapan gaya keseluruhan.
- **Label Data** menuliskan setiap angka pada kolom, titik, atau irisannya.

## Menambah garis tren, bilah kesalahan, dan warna

Pilih bagan. Tiga tombol kecil berada di sampingnya, dan perintah yang sama juga ada pada tab **Format Bagan**.

- **Bagian Bagan** (tombol plus) menambah atau menghapus bagian bagan: judul, label, tabel angka, dan lainnya. Entri **Garis Tren** menggambar garis melalui titik-titik yang menunjukkan arah tujuannya (linear, eksponensial, dan jenis lainnya), dan dapat menuliskan persamaan garis di bagan. Entri **Bilah Kesalahan** menggambar batang kecil di setiap titik untuk menunjukkan seberapa jauh angka sebenarnya dapat berbeda dari angka yang ditampilkan: jumlah tetap, persentase, atau sebaran angka.
- **Tata Letak** memilih salah satu dari beberapa penempatan judul, keterangan, dan label yang sudah jadi.
- **Warna** mengubah warna yang dipakai seri. **Tampilan** (tombol kuas) memilih tampilan keseluruhan.
- **Filter Bagan** (tombol corong) menyembunyikan seri tanpa menghapus angkanya.
- **Format Bagan** membuka jendela untuk tampilan satu bagian: seluruh bagan, area plot, atau satu seri. **Format Sumbu Horizontal** dan **Format Sumbu Vertikal** mengatur rentang, langkah, dan format angka sebuah sumbu.
- **Pilihan Saat Ini** mendaftar bagian-bagian bagan: area bagan, area plot, dan setiap seri. Pilih salah satu, lalu **Format Pilihan** membuka jendela format pada bagian tersebut. **Atur Ulang agar Sesuai Gaya** menghapus apa yang sudah diatur pada bagian yang dipilih dan mengembalikan apa yang diberikan gaya bagan kepadanya. Untuk area bagan, itu berarti isiannya, garisnya, dan warna teks yang diberikan sebuah tampilan (teks terang pada tampilan gelap kembali ke warna teks tema). Untuk area plot, itu berarti isian dan garisnya. Untuk seri, itu berarti warnanya (yang diberikan pilihan **Warna** atau gaya bagan), garis tepinya, penandanya sebagaimana jenis bagan memilikinya, dan warna titik-titiknya; garis halus tetap halus jika jenis bagannya memang halus. Perintah ini tidak mengubah judul, keterangan, label, sumbu, garis kisi, atau data, dan tidak melakukan apa pun pada bagian yang sudah sesuai. Ini adalah satu langkah Urungkan.
- **Data Bagan** dan **Tukar Baris dan Kolom** mengubah angka mana yang menjadi seri dan mana yang menjadi kategori.

Setiap perintah ini dapat diurungkan dalam satu langkah.

## Menyimpan, mencetak, dan PDF

- Berkas **.jpub** menyimpan bagan sebagai bagan, sehingga Anda dapat membukanya nanti dan mengubah angkanya.
- Berkas **.pub** tidak dapat menyimpan bagan yang dibuka program lain sebagai bagan. JeffPub menyimpan bagan sebagai gambarnya, dan memberi tahu Anda berapa bagan yang disimpan dengan cara itu. Simpan salinan **.jpub** jika Anda ingin mengubah angkanya nanti.
- **PDF** dan pencetakan menggambar bagan sebagai garis, bentuk, dan teks asli, bukan sebagai gambar, sehingga tetap tajam pada ukuran berapa pun.
