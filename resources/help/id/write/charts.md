# Bagan

<!-- keywords: bagan, grafik, diagram, bagan kolom, bagan batang, bagan garis, bagan lingkaran, bagan donat, area, sebaran, sisipkan bagan, data bagan, edit data, judul bagan, keterangan, label data, jenis bagan, format bagan, sumbu, judul sumbu, garis kisi, gaya bagan, bagian bagan, tata letak, warna, tampilan, data bagan, tukar baris dan kolom, jenis bagan, format sumbu, bilah kesalahan, garis tren, filter bagan, elemen bagan -->

**Bagan** mengubah angka menjadi gambar, seperti kolom, garis, atau irisan lingkaran. Topik ini menunjukkan cara memasukkan bagan ke dalam dokumen, cara mengetik angkanya, dan cara mengubah tampilannya.

## Memasukkan bagan

1. Letakkan kursor di tempat bagan akan dimasukkan.
2. Klik **Sisipkan > Bagan**, lalu pilih jenisnya: kolom, kolom bertumpuk, kolom bertumpuk 100%, batang, batang bertumpuk, garis, garis dengan penanda, lingkaran, donat, area, area bertumpuk, sebar, radar, radar dengan penanda, radar terisi, high-low-close, open-high-low-close, volume-high-low-close, volume-open-high-low-close, gelembung, atau gelembung dengan efek 3-D.

Bagan **saham** menampilkan harga: sebuah garis untuk setiap kategori dari harga tertinggi ke harga terendah, dengan titik kecil untuk harga penutupan, atau, jika ada harga pembukaan, sebuah batang di antara pembukaan dan penutupan (terang untuk kenaikan, gelap untuk penurunan). Bagan dibuat dari kolom Anda persis seperti urutannya, dari kiri ke kanan, dan tidak ada pemeriksaan apakah angkanya sesuai dengan posisinya, jadi susunlah dalam urutan ini: tinggi, rendah, dan penutupan; pembukaan, tinggi, rendah, dan penutupan; volume, tinggi, rendah, dan penutupan; atau volume, pembukaan, tinggi, rendah, dan penutupan. Jika kolom berada dalam urutan lain, bagan tetap digambar, tetapi tandanya memiliki arti lain (titik penutupan berada pada kolom harga ketiga, dan kotak membentang dari kolom harga pertama ke kolom harga terakhir). Dengan volume, volume dibaca sebagai kolom pada sumbu kiri dan harga dibaca pada sumbu kedua di sebelah kanan. Jika jumlah kolom tidak sesuai dengan jenisnya, JeffOffice memberi tahu berapa kolom yang dibutuhkan dan tidak membuat bagan.

Bagan **gelembung** menampilkan tiga angka untuk setiap titik: seberapa jauh ke samping titik itu (x), seberapa tinggi (y), dan seberapa besar gelembungnya (ukuran). Di JeffCrunch, pilih sel yang berisi nilai x di kolom pertama, lalu untuk setiap seri, sebuah kolom nilai y dan sebuah kolom ukuran, sehingga kolom setelah kolom pertama datang berpasangan, dan kolom terakhir yang tersisa menjadi seri yang semua gelembungnya berukuran sama (tata letak yang sama, jika diputar menjadi baris, juga berlaku). Dengan hanya dua kolom, setiap gelembung berukuran sama. Satu kolom atau satu baris saja ditolak dengan pesan, dan tidak ada bagan yang dibuat. Di Write, Deck, dan Pub, **Edit Data** mencantumkan angka x terlebih dahulu, lalu secara berdampingan, angka y setiap seri dan ukurannya. Gelembung terbesar kira-kira seperempat tinggi area plot bagan, dan setiap gelembung lainnya digambar sehingga luasnya, bukan lebarnya, sebanding dengan ukurannya. Gelembung berukuran 0, tanpa ukuran, atau berukuran bukan angka tidak digambar, begitu pula gelembung negatif kecuali Anda menampilkan gelembung negatif; gelembung negatif yang ditampilkan berwarna putih dengan garis tepi hitam tipis dan sebesar ukurannya tanpa tanda minus. Sumbu dibuat cukup lebar agar tidak ada gelembung yang terpotong, kecuali Anda menetapkannya sendiri; jika demikian, gelembung dipotong di tepi area plot. Efek **3-D** memberi bayangan pada setiap gelembung seperti bola; gelembung tetap berupa lingkaran datar. Untuk mengubah cara gelembung digambar, klik tombol **Elemen Bagan** (+) lalu pilih **Gelembung**: **Skala Ukuran Gelembung** menetapkan seberapa besar gelembung terbesar, dari 0 sampai 300 persen (100 adalah ukuran biasa, dan gelembung membesar lebih lambat daripada angkanya), **Tampilkan Gelembung Negatif** menggambar gelembung berukuran negatif, dan **Ukuran Adalah Luas** atau **Ukuran Adalah Lebar** menentukan arti ukuran. **Tukar Baris dan Kolom** tidak ditawarkan untuk bagan gelembung, karena angka x, angka y, dan ukurannya bukan jenis angka yang sama. Mengubah bagan menjadi bagan gelembung menempatkan titik-titiknya menurut angka kategorinya (atau 1, 2, 3 jika berupa kata) dan memberi mereka satu ukuran yang sama; mengubahnya kembali mempertahankan ukurannya. Bagan gelembung digambar dari sebagian gelembungnya jika jumlahnya lebih banyak daripada yang dapat ditampilkan sebuah gambar, dan yang terbesar selalu dipertahankan.

Bagan **bertumpuk** menumpuk seri satu di atas yang lain. Bagan **bertumpuk 100%** membuat setiap tumpukan memiliki tinggi yang sama, sehingga Anda melihat proporsinya. Bagan **sebar** menempatkan setiap titik sesuai dengan kedua angkanya.

Bagan muncul dengan angka contoh, sejajar dengan teks, seperti huruf besar di awal paragraf. Tab **Format Bagan** terbuka.

## Memasukkan bagan dari berkas

Letakkan kursor di tempat bagan akan dimasukkan, klik **Sisipkan > Bagan > Dari Berkas**, lalu pilih presentasi (.pptx), dokumen (.docx), atau buku kerja (.xlsx). Jika berkas hanya berisi satu bagan, bagan itu langsung dimasukkan. Jika berisi lebih dari satu, sebuah daftar menunjukkan posisi setiap bagan (slaid, lembar, atau paragraf tempat ia berada), lalu Anda memilih satu dan mengklik **OK**. Paling banyak 200 bagan pertama yang didaftarkan, dan daftar akan menyebutkan jika ada lebih banyak.

- Bagan dimasukkan sejajar dengan teks, sebagai satu langkah yang dapat diurungkan.
- Bagan dari presentasi atau dokumen disertai buku kerjanya. Jika kisi dapat menampung angkanya, **Edit Data** mengubah sel-selnya, sama seperti bagan lain yang memiliki buku kerja.
- Bagan dari buku kerja disertai angka yang ditampilkannya, bukan sel-sel buku kerjanya, dan bilah status memberi tahu Anda hal itu. Jika kisi dapat menampung angka tersebut, **Edit Data** mengubahnya di sini, dan tidak pernah mengubah buku kerja.
- Bagan adalah salinan. Tidak ada tautan ke berkas yang disimpan, dan perubahan berkas di kemudian hari tidak sampai ke bagan. Buku kerja yang diberi nama berkas atau alamat web oleh bagan tidak pernah dibuka: bagan tetap menyimpan angka yang ditampilkannya.
- Dokumen menyimpan paling banyak 300 buku kerja bagan, dan 64 MB dari semua bagiannya. Bagan melebihi batas itu disertakan dengan angka yang ditampilkannya, dan bilah status memberi tahu Anda.
- Beberapa bagan hanya dapat dibaca: bagan ditampilkan apa adanya, angkanya tidak dapat diubah di sini, dan bilah status menjelaskan alasannya. Perintah untuk angkanya redup, dan tipnya menjelaskan hal yang sama.
- Bagan dengan jenis yang belum dapat digambar tetap tercantum, tetapi memilihnya tidak memasukkan apa pun, dan sebuah pesan memberi tahu Anda.

## Mengetik angka Anda sendiri

Pilih bagan lalu klik **Format Bagan > Edit Data**. Sebuah tabel terbuka.

- Kolom pertama berisi kata-kata di bawah titik (**kategori**), seperti nama bulan.
- Baris pertama berisi nama setiap **seri**, yaitu satu kumpulan angka, seperti satu produk.
- Sel-sel lain berisi angka.

Klik **Tambah Baris** atau **Tambah Kolom** untuk menambah, atau **Hapus Baris Terakhir** atau **Hapus Kolom Terakhir** untuk mengurangi. Klik **OK**. Jika sebuah sel bukan angka, bagan tidak berubah, dan bilah status memberi tahu Anda baris mana. Sebuah bagan dapat memiliki hingga 200 kategori dan 24 seri.

Untuk bagan sebar, kolom pertama berisi angka yang menempatkan titik dari kiri ke kanan.

Bagan yang Anda buat di sini juga menyimpan buku kerja kecil (berkas lembar kerja) di dalam berkas Anda, dengan kata dan angka yang sama, sehingga program lain dapat membuka data bagan itu. Kata-kata dalam bagan disimpan paling banyak 256 karakter, dan jeda baris atau karakter kontrol lain menjadi spasi. Ketika Anda memilih **Selesai** di lembar data bagan dan sebuah nama atau kata yang dibaca bagan lebih panjang dari itu atau memiliki jeda baris, sebuah catatan memberi tahu Anda dan menjelaskan bahwa bagan akan menampilkannya sebagai satu baris; sel tetap menyimpan apa yang Anda ketik, dan memilih **Selesai** lagi akan melanjutkan. Seri tanpa nama diberi nama **Series1**, **Series2**, dan seterusnya. Ketika dokumen sudah menyimpan jumlah buku kerja maksimum, bilah status menyatakan bahwa bagan tidak dapat menyimpan buku kerjanya, dan bagan menyimpan angkanya di dalam dirinya sendiri.

Dengan **Lacak Perubahan** aktif, bagan yang Anda masukkan melalui **Sisipkan > Bagan** atau **Dari Berkas** adalah satu perubahan yang disisipkan, seperti gambar yang Anda tempel: sebuah batang muncul di margin, **Tolak** menghapus bagan, dan **Terima** mempertahankannya. Jika ada teks yang dipilih, teks itu menjadi perubahan hapus di sebelahnya, dan masing-masing diterima atau ditolak secara terpisah.

## Bagan dengan buku kerja: rumus diperbolehkan

Bagan yang memiliki buku kerja di baliknya (yang dibuat di sini, atau yang datang bersama buku kerjanya) membuka buku kerja itu sebagai lembar ketika Anda mengklik **Edit Data** pada tab **Bagan** atau tab **Format Bagan**. Ketik di sel mana pun, gunakan bilah rumus di atas sel, dan gunakan tab jika buku kerja memiliki lebih dari satu lembar. Angka yang dibaca bagan boleh berupa rumus, seperti `=SUM(B2:B5)`, atau rujukan ke sel pada lembar lain di buku kerja yang sama. Klik **Selesai** dan bagan menampilkan isi sel saat ini. Buku kerja beserta rumusnya dan angka bagan disimpan bersama sebagai satu langkah yang dapat diurungkan. **Batal** atau **Esc** tidak mengubah apa pun.

Lembar ini tidak pernah membuka berkas lain dan tidak pernah mengambil apa pun dari web. Buku kerja yang sangat besar tidak dibuka sebagai lembar. Jika Anda menambahkan baris atau kolom di atas atau di dalam sel yang dibaca bagan, bagan mengikutinya. Jika Anda menambah, menghapus, mengganti nama, atau memindahkan lembar, atau menghapus sel yang dibaca bagan, lembar akan memberi tahu Anda, dan **Selesai** menunggu sampai Anda membatalkannya.

Sel yang dibaca bagan ditandai dengan warna, dan sebuah garis di atas sel menyebutkannya. Untuk menambah seri ke bagan yang dibuat di sini, isi kolom tepat di sebelah kanan seri terakhir, dengan namanya di atas dan sebuah angka di bawahnya. Untuk menambah titik, isi baris tepat di bawah yang terakhir. Pilih **Selesai** dan bagan akan menerimanya. Untuk menghapus seri atau titik terakhir, kosongkan kolom atau barisnya. Celah, yaitu kolom atau baris kosong di antaranya, tidak diambil, dan sel kosong, atau galat seperti #DIV/0!, menjadi celah dalam bagan.

**Pilih Data** dan **Tukar Baris dan Kolom** tetap tersedia untuk bagan yang dibuat di sini selama selnya berdampingan seperti ini. Keduanya membuat ulang buku kerja dari angka yang dimiliki bagan, sehingga rumus menjadi hasilnya (Urungkan mengembalikannya). Jika Anda memindahkan sel-sel itu berjauhan, misalnya dengan menyisipkan kolom di antara dua seri, **Selesai** akan memberi tahu Anda dan memberi kesempatan untuk kembali. Seri yang Anda sembunyikan dengan filter bagan tetap tersembunyi ketika Anda mengedit data, dan lembar menampilkan semua selnya.

## Bagan yang disimpan program lain

Beberapa bagan yang disimpan program lain menyimpan angkanya dalam **buku kerja** kecil (berkas lembar kerja) yang tersimpan di dalam berkas Anda. Pilih bagan seperti itu lalu klik **Format Bagan > Edit Data**. Tabel menampilkan sel-sel buku kerja itu yang dibaca bagan. Ubah sebuah angka, nama di bawah titik, atau nama seri, lalu klik **OK**. Perubahan masuk ke buku kerja dan bagan sekaligus, sebagai satu langkah yang dapat diurungkan, sehingga program lain juga menampilkan angka baru.

Anda tidak dapat menambah atau menghapus baris atau kolom dari bagan seperti ini, dan **Data Bagan** serta **Tukar Baris dan Kolom** redup, karena bagan terikat pada sel-sel tersebut. Hal yang sama berlaku ketika bagan membaca sel dalam berkas lain, dalam blok yang bukan satu kolom atau satu baris, atau dalam sel yang berisi rumus, tanggal, atau kata-kata tempat angka seharusnya berada. Perintah itu redup, dan tipnya menjelaskan alasannya.

## Mengubah tampilannya

Perintah-perintah ini ada pada tab **Format Bagan**. Setiap perintah adalah satu langkah yang dapat diurungkan, dan bagan mempertahankan warnanya serta tampilan lainnya.

- **Ubah Jenis Bagan** mengubah bagan menjadi jenis lain dengan angka yang sama. Mengubah ke jenis saham memerlukan seri bagan dalam urutan yang diminta jenis itu; jika tidak, program memberi tahu urutannya dan membiarkan bagan apa adanya.
- **Judul Bagan** menampilkan atau menyembunyikan judul. **Edit Judul Bagan** mengubah katanya.
- **Keterangan** adalah kunci yang menunjukkan warna mana untuk seri mana. Letakkan di kanan, atas, kiri, atau bawah, atau hapus.
- **Sumbu** menampilkan atau menyembunyikan garis kata di bawah bagan (**kategori**) dan garis angka di sampingnya (**nilai**), dan menetapkan judul untuk masing-masing. Bagan lingkaran tidak memiliki sumbu.
- **Garis Kisi** menggambar garis tipis melintasi bagan agar mata Anda lebih mudah mengikuti angkanya. Garis **utama** berada pada angka utama di sisi, dan garis **kecil** berada di antaranya.
- **Gaya Bagan** memilih salah satu dari delapan gaya keseluruhan.
- **Label Data** menulis setiap angka pada kolom, titik, atau irisannya.
- **Rata Teks**, **Teks Alternatif**, serta **Tinggi** dan **Lebar** bekerja seperti pada gambar. Lihat [Menambah dan mengubah gambar](pictures).

## Tab Bagan

Pilih bagan dan tab **Bagan** terbuka di sebelah tab **Format Bagan**. Semua yang ada di sana mengubah bagan dalam satu langkah yang dapat Anda urungkan.

- **Bagian Bagan** menambah, menghapus, atau menempatkan bagian dari bagan: **Sumbu**, **Judul Sumbu**, **Judul Bagan**, **Label Data** (apa yang ditampilkannya, di mana letaknya, dan tanda di antaranya), **Garis Kisi**, **Keterangan**, **Bilah Kesalahan** (bilah pendek yang menunjukkan seberapa jauh sebuah angka mungkin meleset), **Garis** (garis jatuh, garis tinggi-rendah, dan batang naik dan turun), **Tabel Data** (kisi angka di bawah bagan, dengan kolom untuk setiap kategori; daftarnya menyalakan dan mematikan tabel, serta menetapkan garis di antara baris, garis di antara kolom, garis tepi, dan kunci keterangan, yang menampilkan warna setiap seri di sebelah namanya; tersedia untuk bagan kolom, garis, dan area), dan **Garis Tren** (garis yang menunjukkan arah angka menuju, dengan persamaannya jika Anda menghendaki).
- **Tata Letak** menetapkan beberapa bagian sekaligus, seperti judul, keterangan, label, dan garis kisi.
- **Warna** memberi seri sekumpulan warna baru. **Tampilan** memberi seluruh bagan suatu tampilan, seperti polos, bersih, gelap, atau lembut.
- **Tukar Baris dan Kolom** membalik angka: seri menjadi kata di bawah titik, dan kata-kata itu menjadi seri.
- **Data Bagan** mencantumkan seri. Centang yang akan digambar, ubah namanya, dan pindahkan ke atas atau ke bawah.
- **Edit Data** membuka tabel angka.
- **Jenis Bagan** menampilkan gambar setiap jenis. Pilih satu jenis untuk seluruh bagan, atau pilih jenis untuk setiap seri, misalnya kolom dengan garis di atasnya.
- **Format Bagian Bagan** menetapkan isian dan garis dari halaman bagan, dari area plot (kotak tempat tanda-tanda berdiri), atau dari satu seri. Untuk garis, ia juga menetapkan apakah garis itu halus dan tanda apa yang berdiri di setiap titik.
- **Pilihan Saat Ini** mencantumkan bagian-bagian bagan: area bagan, area plot, dan setiap seri. Pilih satu, dan **Format Pilihan** membuka jendela format pada bagian itu. **Atur Agar Sesuai Gaya** menghapus apa yang ditetapkan pada bagian yang dipilih dan mengembalikan apa yang diberikan gaya bagan kepadanya. Untuk area bagan, itu adalah isiannya, garisnya, dan warna teks yang ditetapkan sebuah tampilan (teks terang pada tampilan gelap kembali ke warna teks tema). Untuk area plot, itu adalah isian dan garisnya. Untuk seri, itu adalah warnanya (yang diberikan oleh pilihan Warna atau gaya bagan), garis tepinya, tandanya sesuai jenis bagan, dan warna titik-titiknya; garis halus tetap halus jika jenis bagannya halus. Ini tidak mengubah judul, keterangan, label, sumbu, garis kisi, atau data, dan tidak berpengaruh pada bagian yang sudah sesuai. Ini adalah satu langkah Urungkan.
- **Format Sumbu Horizontal** dan **Format Sumbu Vertikal** menetapkan angka terendah dan tertinggi, ukuran setiap langkah, urutannya, tempat sumbu lain memotong, tampilan angka, dan tanda skala.

## Tombol di sebelah bagan

Tiga tombol kecil berada di sebelah kanan bagan yang dipilih.

- **Elemen Bagan** (tanda plus) membuka menu yang sama dengan **Bagian Bagan**.
- **Warna dan Gaya Bagan** (kuas) mencantumkan kumpulan warna dan tampilan.
- **Filter Bagan** (corong) mencantumkan seri. Hapus centang pada sebuah seri untuk mengeluarkannya dari gambar. Berkas tetap menyimpannya, sehingga ia kembali ketika Anda mencentangnya lagi. Bagan selalu mempertahankan setidaknya satu seri yang terlihat.

## Menyimpan bagan dalam berkas OpenDocument

Jika Anda menyimpan dokumen sebagai berkas **teks OpenDocument** (`.odt`), setiap bagan dimasukkan sebagai objek tersendiri, dan terbuka lagi sebagai bagan yang dapat Anda ubah. Jenis, angka, judul, keterangan, label, warna, sumbu, garis kisi, hingga empat garis tren untuk setiap seri, dan bilah kesalahan tetap ada. Beberapa bagian tidak cocok dengan format itu, seperti tabel data, garis jatuh, garis tinggi-rendah, batang naik dan turun, serta bilah kesalahan yang nilainya Anda ketik. JeffWrite mencantumkan apa yang dihilangkan ketika Anda menyimpan.

## Bagan dalam dokumen lain

JeffWrite menampilkan bagan yang dimiliki dokumen, dan mempertahankannya seperti semula. Ia dapat mengubah jenis, judul, keterangan, dan label bagan yang dapat ditulisnya secara utuh. Jika sebuah bagan memiliki bagian yang tidak diubah JeffWrite, seperti efek khusus, program akan memberi tahu Anda dan membiarkan bagan itu. Jika sebuah bagan membaca angkanya dari lembar kerja yang disimpan bersamanya, Anda dapat mengubah semuanya kecuali angkanya.
