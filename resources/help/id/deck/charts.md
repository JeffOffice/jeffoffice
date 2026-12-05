# Bagan

<!-- keywords: bagan, grafik, diagram, bagan kolom, bagan batang, bagan garis, bagan lingkaran, bagan donat, bagan area, sebaran, sisipkan bagan, bagan dari berkas, bawa bagan, data bagan, edit data, judul bagan, keterangan, label data, jenis bagan, format bagan, sumbu, judul sumbu, garis kisi, gaya bagan, bagian bagan, tata letak, warna, tampilan, tukar baris dan kolom, jenis bagan, format sumbu, bilah kesalahan, garis tren, filter bagan, elemen bagan -->

Sebuah **bagan** mengubah angka menjadi gambar, seperti kolom, garis, atau irisan lingkaran. Topik ini menjelaskan cara menempatkan bagan pada slaid, cara mengetik angkanya, dan cara mengubah tampilannya.

## Menempatkan bagan pada slaid

1. Buka slaid tempat bagan akan diletakkan.
2. Klik **Sisipkan > Bagan**, lalu pilih jenisnya: kolom, kolom bertumpuk, kolom bertumpuk 100%, batang, batang bertumpuk, garis, garis dengan penanda, lingkaran, donat, area, area bertumpuk, sebaran, radar, radar dengan penanda, radar terisi, high-low-close, open-high-low-close, volume-high-low-close, volume-open-high-low-close, gelembung, atau gelembung dengan efek 3-D.

Bagan **saham** menampilkan harga: sebuah garis untuk setiap kategori dari harga tertinggi hingga terendah, dengan titik kecil untuk harga penutupan, atau, jika ada harga pembukaan, sebuah batang di antara pembukaan dan penutupan (terang untuk kenaikan, gelap untuk penurunan). Bagan dibuat dari kolom Anda persis seperti urutannya, dari kiri ke kanan, dan tidak ada pemeriksaan apakah angkanya sesuai dengan posisinya, jadi susunlah dalam urutan ini: tertinggi, terendah, dan penutupan; pembukaan, tertinggi, terendah, dan penutupan; volume, tertinggi, terendah, dan penutupan; atau volume, pembukaan, tertinggi, terendah, dan penutupan. Jika kolom berada dalam urutan lain, bagan tetap digambar, tetapi tandanya memiliki arti lain (titik penutupan berada pada kolom harga ketiga, dan kotaknya membentang dari kolom harga pertama ke kolom harga terakhir). Pada bagan dengan volume, volume dibaca sebagai kolom pada sumbu kiri, dan harga dibaca pada sumbu kedua di sebelah kanan. Jika jumlah kolom tidak sesuai dengan jenisnya, JeffOffice memberi tahu berapa banyak kolom yang diperlukan dan tidak membuat bagan.

Bagan **gelembung** menampilkan tiga angka untuk setiap titik: seberapa jauh ke samping titik itu (x), seberapa tinggi (y), dan seberapa besar gelembungnya (ukuran). Di JeffCrunch, pilih sel-sel berisi nilai x di kolom pertama, lalu untuk setiap seri, sebuah kolom nilai y dan sebuah kolom ukuran, sehingga kolom setelah kolom pertama datang berpasangan. Kolom terakhir yang tersisa menjadi seri yang gelembungnya semua berukuran sama (hal yang sama, jika diputar ke samping, juga berlaku untuk baris). Jika hanya ada dua kolom, setiap gelembung berukuran sama. Satu kolom atau satu baris saja ditolak dengan pesan, dan tidak ada bagan yang dibuat. Di Write, Deck, dan Pub, **Edit Data** mencantumkan angka x terlebih dahulu, lalu secara berdampingan, angka y setiap seri dan ukurannya. Gelembung terbesar kira-kira seperempat tinggi area plot bagan, dan setiap gelembung lainnya digambar sedemikian rupa sehingga luasnya, bukan lebarnya, sebanding dengan ukurannya. Gelembung berukuran 0, tanpa ukuran, atau berukuran bukan angka tidak digambar, begitu pula gelembung negatif, kecuali Anda menampilkan gelembung negatif; gelembung negatif yang ditampilkan berwarna putih dengan garis tepi hitam tipis dan sebesar ukurannya tanpa tanda minus. Sumbu dibuat cukup lebar agar tidak ada gelembung yang terpotong, kecuali jika Anda menetapkannya sendiri; dalam hal itu gelembung dipotong di tepi area plot. Efek **3-D** memberi bayangan pada setiap gelembung seperti bola; gelembung tetap berupa lingkaran datar. Untuk mengubah cara gelembung digambar, klik tombol **Elemen Bagan** (+) lalu pilih **Gelembung**: **Skala Ukuran Gelembung** menetapkan seberapa besar gelembung terbesar, dari 0 hingga 300 persen (100 adalah ukuran biasa, dan gelembung membesar lebih lambat daripada angkanya), **Tampilkan Gelembung Negatif** menggambar gelembung dengan ukuran negatif, dan **Ukuran Adalah Luas** atau **Ukuran Adalah Lebar** menentukan arti ukurannya. **Tukar Baris dan Kolom** tidak ditawarkan untuk bagan gelembung, karena angka x, angka y, dan ukurannya bukan jenis angka yang sama. Mengubah bagan menjadi bagan gelembung menempatkan titik-titiknya menurut angka kategorinya (atau 1, 2, 3 untuk kata-kata) dan memberinya satu ukuran yang sama; mengubahnya kembali mempertahankan ukurannya. Bagan gelembung digambar dari sebagian gelembungnya jika jumlahnya lebih banyak daripada yang dapat ditampilkan gambar, dan yang terbesar selalu dipertahankan.

Bagan **bertumpuk** menumpuk seri satu di atas yang lain. Bagan **bertumpuk 100%** membuat setiap tumpukan memiliki tinggi yang sama, sehingga Anda melihat proporsinya. Bagan **sebaran** menempatkan setiap titik pada posisi yang ditunjukkan oleh kedua angkanya.

Bagan muncul dengan angka contoh, di tengah slaid, dan tab **Format Bagan** terbuka. Bagan adalah objek seperti gambar atau bentuk: seret untuk memindahkannya, seret pegangan untuk mengubah ukurannya (bagan digambar ulang agar sesuai, sehingga tulisannya tetap berbentuk benar), dan putar dengan **Putar** pada grup **Gambar** di tab **Beranda**.

## Mengambil bagan dari berkas

Klik **Sisipkan > Bagan > Dari Berkas**, lalu pilih presentasi (.pptx), dokumen (.docx), atau buku kerja (.xlsx). Jika berkas hanya berisi satu bagan, bagan itu langsung dimasukkan. Jika berisi lebih dari satu, sebuah daftar menampilkan letak setiap bagan (slaid, lembar, atau paragraf yang berada sebelumnya), lalu Anda memilih satu dan mengklik **OK**. Paling banyak 200 bagan pertama yang didaftarkan, dan daftar memberi tahu jika ada lebih banyak.

- Bagan dimasukkan di tengah slaid sebagai satu langkah yang dapat diurungkan.
- Bagan dari presentasi atau dokumen dibawa bersama buku kerjanya. Jika kisi dapat menampung angkanya, **Edit Data** mengubah sel-selnya, sama seperti untuk bagan lain yang memiliki buku kerja.
- Bagan dari buku kerja dibawa bersama angka yang ditampilkannya, bukan sel-sel buku kerja, dan bilah status memberi tahu Anda hal itu. Jika kisi dapat menampung angka tersebut, **Edit Data** mengubahnya di sini, dan tidak pernah mengubah buku kerja.
- Bagan adalah salinan. Tidak ada tautan ke berkas yang disimpan, dan perubahan berikutnya pada berkas tidak sampai ke bagan. Buku kerja yang dirujuk bagan dengan nama berkas atau alamat web tidak pernah dibuka: bagan tetap menyimpan angka yang ditampilkannya, dan bilah status menyatakan bahwa buku kerjanya tidak dapat disimpan.
- Beberapa bagan dimasukkan sebagai hanya-baca: bagan ditampilkan apa adanya, angkanya tidak dapat diubah di sini, dan bilah status menjelaskan alasannya (misalnya, bagan memiliki bagian yang dipertahankan apa adanya, atau membaca sel yang tidak dapat diikuti kisi). Perintah untuk angkanya diredupkan, dan tipsnya menjelaskan hal yang sama.
- Bagan dengan jenis yang belum dapat digambar tercantum, tetapi memilihnya tidak memasukkan apa pun, dan sebuah pesan memberi tahu Anda.

## Mengetik angka Anda sendiri

Pilih bagan lalu klik **Format Bagan > Edit Data**. Sebuah tabel terbuka.

- Kolom pertama berisi kata-kata di bawah titik (**kategori**), misalnya nama bulan.
- Baris pertama berisi nama setiap **seri**, yaitu satu kumpulan angka, misalnya satu produk.
- Sel-sel lainnya berisi angka.

Klik **Tambah Baris** atau **Tambah Kolom** untuk menambah, atau **Hapus Baris Terakhir** atau **Hapus Kolom Terakhir** untuk mengurangi. Klik **OK**. Jika sebuah sel bukan angka, bagan tidak diubah, dan bilah status memberi tahu Anda baris mana yang bermasalah. Sebuah bagan dapat memiliki hingga 200 kategori dan 24 seri.

Untuk bagan sebaran, kolom pertama berisi angka yang menempatkan titik dari kiri ke kanan.

## Bagan dengan buku kerja: rumus diizinkan

Bagan yang memiliki buku kerja di belakangnya (yang dibuat di sini, atau yang datang bersama buku kerjanya) membuka buku kerja itu sebagai lembar ketika Anda mengklik **Edit Data** pada tab **Bagan** atau tab **Format Bagan**. Ketik di sel mana pun, gunakan bilah rumus di atas sel, dan gunakan tab jika buku kerja memiliki lebih dari satu lembar. Angka yang dibaca bagan dapat berupa rumus, seperti `=SUM(B2:B5)`, atau rujukan ke sel pada lembar lain di buku kerja yang sama. Klik **Selesai**, dan bagan menampilkan isi sel saat ini. Buku kerja, beserta rumusnya, dan angka bagan disimpan bersama sebagai satu langkah yang dapat diurungkan. **Batal** atau **Esc** tidak mengubah apa pun.

Lembar ini tidak pernah membuka berkas lain dan tidak pernah mengambil apa pun dari web. Buku kerja yang sangat besar tidak dibuka sebagai lembar. Jika Anda menambah baris atau kolom di atas atau di dalam sel yang dibaca bagan, bagan akan mengikutinya. Jika Anda menambah, menghapus, mengganti nama, atau memindahkan lembar, atau menghapus sel yang dibaca bagan, lembar akan memberi tahu Anda, dan **Selesai** menunggu sampai Anda mengurungkannya.

Sel-sel yang dibaca bagan ditandai dengan warna, dan sebuah garis di atas sel-sel tersebut menyebutkannya. Untuk menambah seri pada bagan yang dibuat di sini, isi kolom tepat di sebelah kanan seri terakhir, dengan namanya di bagian atas dan angka di bawahnya. Untuk menambah titik, isi baris tepat di bawah yang terakhir. Pilih **Selesai** dan bagan akan menerimanya. Untuk menghapus seri atau titik terakhir, kosongkan kolom atau barisnya. Celah, yaitu kolom atau baris kosong di antaranya, tidak diambil; sel kosong, atau galat seperti #DIV/0!, menjadi celah pada bagan.

**Pilih Data** dan **Tukar Baris dan Kolom** tetap tersedia untuk bagan yang dibuat di sini selama sel-selnya berdampingan seperti ini. Keduanya membuat ulang buku kerja dari angka yang dimiliki bagan, sehingga sebuah rumus menjadi hasilnya (Urungkan akan mengembalikannya). Jika Anda memindahkan sel-sel berjauhan, misalnya dengan menyisipkan kolom di antara dua seri, **Selesai** akan memberi tahu Anda terlebih dahulu dan memungkinkan Anda kembali. Seri yang Anda sembunyikan dengan filter bagan tetap tersembunyi saat Anda mengedit data, dan lembar menampilkan semua selnya.

## Bagan yang disimpan program lain

Sebagian bagan yang disimpan program lain menyimpan angkanya di dalam sebuah **buku kerja** kecil (berkas lembar kerja) yang tersimpan di dalam berkas Anda. Pilih bagan seperti itu lalu klik **Format Bagan > Edit Data**. Tabel menampilkan sel-sel buku kerja tersebut yang dibaca bagan. Ubah sebuah angka, nama di bawah suatu titik, atau nama seri, lalu klik **OK**. Perubahan masuk ke buku kerja dan bagan sekaligus, sebagai satu langkah yang dapat diurungkan, sehingga program lain juga menampilkan angka baru.

Anda tidak dapat menambah atau menghapus baris atau kolom pada bagan seperti ini, dan **Data Bagan** serta **Tukar Baris dan Kolom** diredupkan, karena bagan terikat pada sel-sel tersebut. Hal yang sama berlaku jika bagan membaca sel dalam berkas lain, dalam blok yang bukan satu kolom atau satu baris, atau pada sel yang berisi rumus, tanggal, atau kata-kata di tempat yang seharusnya berisi angka. Perintahnya diredupkan, dan tipsnya menjelaskan alasannya.

## Mengubah tampilannya

Perintah-perintah ini berada pada tab **Format Bagan**. Masing-masing adalah satu langkah yang dapat diurungkan, dan bagan mempertahankan warnanya serta sisa tampilannya.

- **Ubah Jenis Bagan** mengubah bagan menjadi jenis lain dengan angka yang sama. Mengubah ke jenis saham membutuhkan seri bagan berada dalam urutan yang diminta jenis itu; jika tidak, program memberi tahu urutannya dan membiarkan bagan apa adanya.
- **Judul Bagan** menampilkan atau menyembunyikan judul. **Edit Judul Bagan** mengubah kata-katanya.
- **Keterangan** adalah kunci yang menunjukkan warna mana untuk seri mana. Letakkan di kanan, atas, kiri, atau bawah, atau hilangkan.
- **Sumbu** menampilkan atau menyembunyikan garis kata-kata di bawah bagan (**kategori**) dan garis angka di sampingnya (**nilai**), serta menetapkan judul untuk masing-masing. Bagan lingkaran tidak memiliki sumbu.
- **Garis Kisi** menggambar garis tipis melintasi bagan untuk membantu mata Anda mengikuti angka. Garis **utama** berada pada angka utama di sisi, dan garis **kecil** berada di antaranya.
- **Gaya Bagan** memilih salah satu dari delapan gaya keseluruhan.
- **Label Data** menuliskan setiap angka pada kolom, titik, atau irisannya.

## Tab Bagan

Pilih bagan dan tab **Bagan** terbuka di samping tab **Format Bagan**. Semua yang ada di sini mengubah bagan dalam satu langkah yang dapat Anda urungkan.

- **Bagian Bagan** menambah, menghapus, atau menempatkan bagian bagan: **Sumbu**, **Judul Sumbu**, **Judul Bagan**, **Label Data** (isinya, letaknya, dan tanda di antaranya), **Garis Kisi**, **Keterangan**, **Bilah Kesalahan** (bilah pendek yang menunjukkan seberapa jauh suatu angka mungkin meleset), **Garis** (garis jatuh, garis tinggi-rendah, dan batang naik-turun), **Tabel Data** (kisi angka di bawah bagan, dengan kolom untuk setiap kategori; daftarnya menyalakan dan mematikan tabel, serta menetapkan garis di antara baris, garis di antara kolom, garis tepi, dan kunci keterangan, yang menampilkan warna setiap seri di samping namanya; tersedia untuk bagan kolom, garis, dan area), dan **Garis Tren** (garis yang menunjukkan arah angka menuju, dengan persamaannya jika Anda menginginkannya).
- **Tata Letak** menetapkan beberapa bagian sekaligus, seperti judul, keterangan, label, dan garis kisi.
- **Warna** memberi seri sekumpulan warna baru. **Tampilan** memberi seluruh bagan suatu tampilan, seperti polos, bersih, gelap, atau lembut.
- **Tukar Baris dan Kolom** memutar angkanya: seri menjadi kata-kata di bawah titik, dan kata-kata itu menjadi seri.
- **Data Bagan** mencantumkan seri. Centang seri yang akan digambar, ubah namanya, dan pindahkan ke atas atau ke bawah.
- **Edit Data** membuka tabel angka.
- **Jenis Bagan** menampilkan gambar setiap jenis. Pilih satu jenis untuk seluruh bagan, atau pilih jenis untuk setiap seri, misalnya kolom dengan garis di atasnya.
- **Format Bagian Bagan** menetapkan isian dan garis tepi halaman bagan, area plot (kotak tempat tanda-tanda berdiri), atau satu seri. Untuk garis, opsi ini juga menetapkan apakah garis dibuat halus dan tanda apa yang berdiri di setiap titik.
- **Pilihan Saat Ini** mencantumkan bagian-bagian bagan: area bagan, area plot, dan setiap seri. Pilih satu, dan **Format Pilihan** membuka jendela format pada bagian itu. **Atur Ulang agar Sesuai Gaya** menghapus apa yang telah ditetapkan pada bagian yang dipilih dan mengembalikan apa yang diberikan gaya bagan kepadanya. Untuk area bagan, itu berarti isiannya, garis tepinya, dan warna teks yang ditetapkan oleh suatu tampilan (teks terang pada tampilan gelap kembali ke warna teks tema). Untuk area plot, itu berarti isian dan garis tepinya. Untuk seri, itu berarti warnanya (yang diberikan oleh pilihan Warna atau gaya bagan), garis tepinya, tanda-tandanya sebagaimana jenis bagan memilikinya, dan warna titik-titiknya; garis halus tetap halus jika jenis bagannya memang halus. Ini tidak mengubah judul, keterangan, label, sumbu, garis kisi, atau data, dan tidak melakukan apa pun pada bagian yang sudah sesuai. Ini adalah satu langkah Urungkan.
- **Format Sumbu Horizontal** dan **Format Sumbu Vertikal** menetapkan angka terendah dan tertinggi, ukuran setiap langkah, urutan, tempat sumbu lain berpotongan, tampilan angka, serta tanda skala.

## Tombol di samping bagan

Tiga tombol kecil berada di sisi kanan bagan yang dipilih.

- **Elemen Bagan** (tanda plus) membuka menu yang sama dengan **Bagian Bagan**.
- **Warna dan Gaya Bagan** (kuas) mencantumkan kumpulan warna dan tampilan.
- **Filter Bagan** (corong) mencantumkan seri. Hilangkan centang pada seri untuk membiarkannya keluar dari gambar. Berkas tetap menyimpannya, sehingga seri kembali saat Anda mencentangnya lagi. Bagan selalu mempertahankan setidaknya satu seri yang terlihat.

## Bagan dalam presentasi lain

Bagan dalam berkas **.pptx** dibuka sebagai bagan yang dapat Anda ubah, jika angkanya tersimpan di dalam bagan. Jika bagan membaca angkanya dari lembar kerja yang disimpan bersamanya, Anda dapat mengubah segala sesuatu kecuali angkanya. Bagan dengan bagian yang tidak diubah JeffDeck, seperti efek khusus, dipertahankan apa adanya.

## Menyimpan, mencetak, dan PDF

- Berkas **.pptx** menyimpan bagan sebagai bagan, sehingga bagan itu terbuka sebagai bagan di sini dan di program lain.
- Berkas **.odp** tidak memiliki tempat untuk bagan yang dapat dibuka sebagai bagan di sini. JeffDeck menyimpan bagan sebagai gambar, dan pesan setelah penyimpanan memberi tahu Anda hal itu.
- **PDF** dan pencetakan menggambar bagan sebagai garis, bentuk, dan teks asli, bukan sebagai gambar, sehingga tetap tajam pada ukuran berapa pun.
