# Bagan
<!-- keywords: bagan, grafik, diagram, bagan kolom, bagan batang, bagan garis, bagan lingkaran, donat, area, sebar, sisipkan bagan, bagan dari berkas, bawa bagan, data bagan, edit data, judul bagan, keterangan, label data, jenis bagan, format bagan, sumbu, judul sumbu, garis kisi, gaya bagan, garis tren, bilah kesalahan, warna bagan, tata letak cepat, format bagian bagan -->

**Bagan** mengubah angka menjadi gambar, seperti kolom, garis, atau irisan lingkaran. Topik ini menjelaskan cara memasukkan bagan ke halaman, cara mengetik angkanya, dan cara mengubah tampilannya.

## Memasukkan bagan ke halaman

1. Buka halaman tempat bagan akan diletakkan.
2. Klik **Sisipkan > Bagan**, lalu pilih jenisnya: kolom, kolom bertumpuk, kolom bertumpuk 100%, batang, batang bertumpuk, garis, garis dengan penanda, lingkaran, donat, area, area bertumpuk, sebar, radar, radar dengan penanda, radar terisi, high-low-close, open-high-low-close, volume-high-low-close, volume-open-high-low-close, gelembung, atau gelembung dengan efek 3-D.

Bagan **saham** menampilkan harga: sebuah garis untuk setiap kategori dari harga tertinggi hingga terendahnya, dengan titik kecil untuk harga penutupan, atau, jika ada harga pembukaan, sebuah batang di antara pembukaan dan penutupan (terang untuk kenaikan, gelap untuk penurunan). Bagan dibuat dari kolom Anda persis seperti urutannya, dari kiri ke kanan, dan tidak ada pemeriksaan apakah angka sudah sesuai dengan posisinya, jadi susunlah dalam urutan ini: tertinggi, terendah, dan penutupan; pembukaan, tertinggi, terendah, dan penutupan; volume, tertinggi, terendah, dan penutupan; atau volume, pembukaan, tertinggi, terendah, dan penutupan. Jika kolom berada dalam urutan lain, bagan tetap digambar, tetapi tandanya berarti hal lain (titik penutupan berada pada kolom harga ketiga, dan kotak membentang dari kolom harga pertama ke kolom harga terakhir). Dengan volume, volume dibaca sebagai kolom pada sumbu kiri dan harga dibaca pada sumbu kedua di sebelah kanan. Jika jumlah kolom tidak sesuai dengan jenisnya, JeffOffice memberi tahu berapa kolom yang dibutuhkan dan tidak membuat bagan.

Bagan **gelembung** menampilkan tiga angka untuk setiap titik: seberapa jauh ke samping titik itu (x), seberapa tinggi (y), dan seberapa besar gelembungnya (ukuran). Di JeffCrunch, pilih sel berisi nilai x di kolom pertama, lalu untuk setiap seri, pilih sebuah kolom nilai y dan sebuah kolom ukuran, sehingga kolom setelah kolom pertama datang berpasangan, dan kolom terakhir yang tersisa menjadi seri yang gelembungnya semuanya berukuran sama (cara yang sama, jika diputar ke samping, juga berlaku untuk baris). Dengan hanya dua kolom, setiap gelembung berukuran sama. Satu kolom atau satu baris saja ditolak dengan pesan, dan bagan tidak dibuat. Di Write, Deck, dan Pub, **Edit Data** mendaftar angka x terlebih dahulu, lalu, berdampingan, angka y setiap seri beserta ukurannya. Gelembung terbesar kira-kira seperempat tinggi area plot bagan, dan setiap gelembung lainnya digambar sehingga luasnya, bukan lebarnya, sebanding dengan ukurannya. Gelembung berukuran 0, tanpa ukuran, atau berukuran bukan angka tidak digambar, begitu pula gelembung negatif kecuali Anda menampilkan gelembung negatif; gelembung negatif yang ditampilkan berwarna putih dengan garis tepi hitam tipis dan sebesar ukurannya tanpa tanda minus. Sumbu dibuat cukup lebar agar tidak ada gelembung yang terpotong, kecuali Anda menetapkannya sendiri; dalam hal itu gelembung dipotong di tepi area plot. Efek **3-D** memberi bayangan pada setiap gelembung seperti bola; gelembung tetap berupa lingkaran datar. Untuk mengubah cara gelembung digambar, klik tombol **Elemen Bagan** (+) lalu pilih **Gelembung**: **Skala Ukuran Gelembung** menentukan seberapa besar gelembung terbesar, dari 0 hingga 300 persen (100 adalah ukuran biasa, dan gelembung membesar lebih lambat daripada angkanya); **Tampilkan Gelembung Negatif** menggambar gelembung berukuran negatif; dan **Ukuran Adalah Luas** atau **Ukuran Adalah Lebar** menentukan arti ukuran. **Tukar Baris dan Kolom** tidak ditawarkan untuk bagan gelembung, karena angka x, angka y, dan ukurannya bukan jenis angka yang sama. Mengubah bagan menjadi bagan gelembung menempatkan titiknya berdasarkan nomor kategorinya (atau 1, 2, 3 untuk kata-kata) dan memberinya satu ukuran yang sama; mengubahnya kembali mempertahankan ukurannya. Bagan gelembung digambar hanya dari sebagian gelembungnya jika jumlahnya terlalu banyak untuk ditampilkan dalam gambar, dan gelembung terbesar selalu dipertahankan.

Bagan **bertumpuk** menumpuk seri satu di atas yang lain. Bagan **bertumpuk 100%** membuat setiap tumpukan memiliki tinggi yang sama, sehingga Anda melihat proporsinya. Bagan **sebar** menempatkan setiap titik sesuai dengan dua angkanya.

Bagan muncul dengan angka contoh, di tengah halaman, dan tab **Format Bagan** terbuka. Bagan adalah objek seperti gambar atau bentuk: seret untuk memindahkannya, seret pegangan untuk mengubah ukurannya (bagan digambar ulang agar pas, sehingga tulisannya tetap berbentuk benar), dan putar dengan **Putar** pada grup **Atur**.

## Memasukkan bagan dari berkas

Klik **Sisipkan > Bagan > Dari Berkas**, lalu pilih presentasi (.pptx), dokumen (.docx), atau buku kerja (.xlsx). Jika berkas itu berisi satu bagan, bagan itu langsung dimasukkan. Jika berisi lebih dari satu, sebuah daftar menunjukkan lokasi setiap bagan (slaid, lembar, atau paragraf tempat bagan itu berada); pilih satu dan klik **OK**. Paling banyak 200 bagan pertama didaftar, dan daftar akan menyebutkan jika ada lebih banyak.

- Bagan dimasukkan di tengah halaman sebagai satu langkah Urungkan.
- Bagan dari presentasi atau dokumen disertai buku kerjanya. Jika kisi dapat menampung angkanya, **Edit Data** mengubah sel-selnya, sama seperti untuk bagan lain yang memiliki buku kerja.
- Bagan dari buku kerja disertai angka yang ditampilkannya, bukan sel-sel buku kerjanya, dan bilah status memberi tahu Anda hal itu. Jika kisi dapat menampung angka tersebut, **Edit Data** mengubahnya di sini, dan tidak pernah mengubah buku kerja.
- Bagan adalah salinan. Tidak ada tautan ke berkas yang disimpan, dan perubahan berikutnya pada berkas tidak sampai ke bagan. Buku kerja yang diacu bagan melalui nama berkas atau alamat web tidak pernah dibuka: bagan menyimpan angka yang ditampilkannya, dan bilah status menyatakan bahwa buku kerjanya tidak dapat disimpan.
- Beberapa bagan dimasukkan dalam mode baca saja: bagan ditampilkan apa adanya, angkanya tidak dapat diubah di sini, dan bilah status menjelaskan alasannya (misalnya, bagan memiliki bagian yang disimpan apa adanya, atau membaca sel yang tidak dapat diikuti kisi). Perintah untuk angkanya tampak redup, dan tipsnya menjelaskan hal yang sama.
- Bagan dengan jenis yang belum dapat digambar tetap didaftar, tetapi memilihnya tidak memasukkan apa pun, dan sebuah pesan menyatakan hal itu.

## Mengetik angka sendiri

Pilih bagan lalu klik **Format Bagan > Edit Data**. Sebuah tabel terbuka.

- Kolom pertama berisi kata-kata di bawah titik (**kategori**), seperti nama bulan.
- Baris pertama berisi nama setiap **seri**, yaitu satu kumpulan angka, seperti satu produk.
- Sel lainnya berisi angkanya.

Klik **Tambah Baris** atau **Tambah Kolom** untuk menambah, atau **Hapus Baris Terakhir** atau **Hapus Kolom Terakhir** untuk mengurangi. Klik **OK**. Jika sebuah sel bukan angka, bagan tidak berubah, dan bilah status memberi tahu Anda baris mana. Bagan dapat memiliki hingga 200 kategori dan 24 seri.

Untuk bagan sebar, kolom pertama berisi angka yang menempatkan titik dari kiri ke kanan.

## Bagan dengan buku kerja: rumus diizinkan

Bagan yang memiliki buku kerja di belakangnya (yang dibuat di sini, atau yang datang bersama buku kerjanya) membuka buku kerja itu sebagai lembar ketika Anda klik **Format Bagan > Edit Data**. Ketik di sel mana pun, gunakan bilah rumus di atas sel, dan gunakan tab jika buku kerja memiliki lebih dari satu lembar. Angka yang dibaca bagan boleh berupa rumus, seperti `=SUM(B2:B5)`, atau rujukan ke sel di lembar lain dalam buku kerja yang sama. Klik **Selesai** dan bagan menampilkan isi sel saat ini. Buku kerja, dengan rumusnya, dan angka bagan dimasukkan bersama sebagai satu langkah Urungkan. **Batal** atau **Esc** tidak mengubah apa pun.

Lembar tidak pernah membuka berkas lain dan tidak pernah mengambil apa pun dari web. Buku kerja yang sangat besar tidak dibuka sebagai lembar. Jika Anda menambah baris atau kolom di atas atau di dalam sel yang dibaca bagan, bagan akan mengikutinya. Jika Anda menambah, menghapus, mengganti nama, atau memindahkan lembar, atau menghapus sel yang dibaca bagan, lembar akan memberi tahu Anda, dan **Selesai** menunggu sampai Anda mengurungkannya.

Sel yang dibaca bagan diberi warna, dan sebuah garis di atas sel menyebutkannya. Untuk menambah seri pada bagan yang dibuat di sini, isi kolom tepat di sebelah kanan seri terakhir, dengan namanya di atas dan sebuah angka di bawahnya. Untuk menambah titik, isi baris tepat di bawah yang terakhir. Pilih **Selesai** dan bagan akan menerimanya. Untuk menghapus seri atau titik terakhir, kosongkan kolom atau barisnya. Celah, yaitu kolom atau baris kosong di antaranya, tidak diambil; sel kosong, atau galat seperti #DIV/0!, menjadi celah dalam bagan.

**Pilih Data** dan **Tukar Baris dan Kolom** tetap tersedia untuk bagan yang dibuat di sini selama sel-selnya berdampingan seperti ini. Keduanya membuat ulang buku kerja dari angka yang dimiliki bagan, sehingga rumus menjadi hasilnya (Urungkan mengembalikannya). Jika Anda memindahkan sel-sel itu berjauhan, misalnya dengan menyisipkan kolom di antara dua seri, **Selesai** akan memberi tahu Anda terlebih dahulu dan membiarkan Anda kembali. Seri yang Anda sembunyikan dengan filter bagan tetap tersembunyi saat Anda mengedit data, dan lembar menampilkan semua selnya.

Bagan yang Anda buat di sini juga menyimpan buku kerja kecil (berkas spreadsheet) di dalam berkas Anda, dengan kata-kata dan angka yang sama, sehingga program lain dapat membuka data bagan. Kata-kata dalam bagan dibatasi paling banyak 256 karakter, dan pemisah baris atau karakter kontrol lain menjadi spasi. Ketika Anda memilih **Selesai** di lembar data sebuah bagan, dan sebuah nama atau kata yang dibaca bagan lebih panjang dari itu atau memiliki pemisah baris, sebuah catatan akan memberi tahu Anda bahwa bagan akan menampilkannya sebagai satu baris; sel tetap menyimpan apa yang Anda ketik, dan memilih **Selesai** lagi akan melanjutkan prosesnya. Seri tanpa nama diberi nama **Series1**, **Series2**, dan seterusnya. Jika dokumen sudah menyimpan buku kerja sebanyak yang diizinkan, bilah status menyatakan bahwa bagan tidak dapat menyimpan buku kerjanya, dan bagan menyimpan angkanya di dalam dirinya sendiri.

## Mengubah tampilannya

Perintah-perintah ini berada pada tab **Format Bagan**. Setiap perintah adalah satu langkah Urungkan, dan bagan mempertahankan warnanya serta tampilan lainnya.

- **Ubah Jenis Bagan** mengubah bagan menjadi jenis lain dengan angka yang sama. Mengubah ke jenis saham memerlukan seri bagan berada dalam urutan yang diminta jenis itu; jika tidak, program memberi tahu urutannya dan membiarkan bagan apa adanya.
- **Judul Bagan** menampilkan atau menyembunyikan judul. **Edit Judul Bagan** mengubah kata-katanya.
- **Keterangan** adalah kunci yang menjelaskan warna mana untuk seri mana. Letakkan di kanan, atas, kiri, atau bawah, atau hilangkan.
- **Sumbu** menampilkan atau menyembunyikan garis kata-kata di bawah bagan (**kategori**) dan garis angka di sampingnya (**nilai**), serta menetapkan judul untuk masing-masing. Bagan lingkaran tidak memiliki sumbu.
- **Garis Kisi** menggambar garis tipis melintasi bagan untuk membantu mata Anda mengikuti angka. Garis **utama** berada pada angka pokok di sisi, dan garis **minor** berada di antaranya.
- **Gaya Bagan** memilih salah satu dari delapan gaya keseluruhan.
- **Label Data** menuliskan setiap angka pada kolom, titik, atau irisannya.

## Menambah garis tren, bilah kesalahan, dan warna

Pilih bagan. Tiga tombol kecil berada di sebelahnya, dan perintah yang sama juga ada pada tab **Format Bagan**.

- **Bagian Bagan** (tombol plus) menambah atau menghapus bagian bagan: judul, label, tabel angka, dan lainnya. Entri **Garis Tren** menggambar garis melalui titik-titik yang menunjukkan arah tujuannya (linear, eksponensial, dan jenis lainnya), dan dapat menuliskan persamaan garis itu pada bagan. Entri **Bilah Kesalahan** menggambar batang kecil di setiap titik untuk menunjukkan seberapa jauh angka sebenarnya mungkin dari angka yang ditampilkan: nilai tetap, persentase, atau sebaran angka.
- **Tata Letak** memilih salah satu dari beberapa penempatan siap pakai untuk judul, keterangan, dan label.
- **Warna** mengubah warna yang digunakan untuk menggambar seri. **Tampilan** (tombol kuas) memilih tampilan keseluruhan.
- **Filter Bagan** (tombol corong) menyembunyikan seri tanpa menghapus angkanya.
- **Format Bagan** membuka jendela untuk tampilan satu bagian: seluruh bagan, area plot, atau satu seri. **Format Sumbu Horizontal** dan **Format Sumbu Vertikal** mengatur rentang, langkah, dan format angka pada sumbu.
- **Pilihan Saat Ini** mendaftar bagian bagan: area bagan, area plot, dan setiap seri. Pilih satu, lalu **Format Pilihan** membuka jendela format pada bagian itu. **Atur Ulang agar Sesuai Gaya** menghapus apa yang diatur pada bagian yang dipilih dan mengembalikan apa yang diberikan gaya bagan kepadanya. Untuk area bagan, itu berarti isiannya, garisnya, dan warna teks yang diatur oleh suatu tampilan (teks terang pada tampilan gelap kembali ke warna teks tema). Untuk area plot, itu berarti isian dan garisnya. Untuk seri, itu berarti warnanya (yang diberikan oleh pilihan Warna atau gaya bagan), garis tepinya, penandanya sesuai jenis bagan, dan warna titik-titiknya; garis halus tetap halus jika jenis bagannya halus. Perintah ini tidak mengubah judul, keterangan, label, sumbu, garis kisi, atau data, dan tidak melakukan apa pun pada bagian yang sudah sesuai. Perintah ini adalah satu langkah Urungkan.
- **Data Bagan** dan **Tukar Baris dan Kolom** mengubah angka mana yang menjadi seri dan mana yang menjadi kategori.

Setiap perintah ini adalah satu langkah Urungkan.

## Menyimpan, mencetak, dan PDF

- Berkas **.jpub** menyimpan bagan sebagai bagan, sehingga Anda dapat membukanya nanti dan mengubah angkanya.
- Berkas **.pub** tidak dapat menyimpan bagan yang dibuka sebagai bagan oleh program lain. JeffPub menyimpan bagan sebagai gambarnya, dan memberi tahu Anda berapa bagan yang disimpan dengan cara itu. Simpan salinan **.jpub** jika Anda ingin mengubah angkanya nanti.
- **PDF** dan pencetakan menggambar bagan sebagai garis, bentuk, dan teks asli, bukan sebagai gambar, sehingga tetap tajam pada ukuran berapa pun.
