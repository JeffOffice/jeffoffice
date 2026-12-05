# Bagan

<!-- keywords: chart, charts, graph, column chart, bar chart, line chart, pie chart, doughnut, area, scatter, insert chart, chart data, edit data, chart title, legend, data labels, chart type, chart format, axes, axis title, gridlines, chart style, chart parts, layouts, colors, looks, chart data, swap rows and columns, chart kind, format axis, error bars, trendline, chart filters, chart elements, bagan, grafik, diagram, bagan kolom, bagan batang, bagan garis, bagan lingkaran, bagan donat, area, sebaran, sisipkan bagan, data bagan, edit data, judul bagan, legenda, label data, jenis bagan, format bagan, sumbu, judul sumbu, garis kisi, gaya bagan, bagian bagan, tata letak, warna, tampilan, tukar baris dan kolom, jenis bagan, format sumbu, bilah kesalahan, garis tren, filter bagan, elemen bagan -->

Sebuah **bagan** mengubah angka menjadi gambar, seperti kolom, garis, atau irisan lingkaran. Topik ini menjelaskan cara memasukkan bagan ke dalam dokumen, cara mengetik angkanya, dan cara mengubah tampilannya.

## Memasukkan bagan

1. Letakkan kursor di tempat bagan akan ditampilkan.
2. Klik **Sisipkan > Bagan**, lalu pilih jenisnya: kolom, kolom bertumpuk, kolom bertumpuk 100%, batang, batang bertumpuk, garis, garis dengan penanda, lingkaran, donat, area, area bertumpuk, sebar, radar, radar dengan penanda, radar terisi, high-low-close, open-high-low-close, volume-high-low-close, volume-open-high-low-close, gelembung, atau gelembung dengan efek 3-D.

Bagan **saham** menampilkan harga: satu garis untuk setiap kategori dari harga tertinggi hingga terendah, dengan titik kecil untuk harga penutupan, atau, jika ada harga pembukaan, sebuah batang di antara harga pembukaan dan penutupan (terang untuk kenaikan, gelap untuk penurunan). Bagan dibuat dari kolom Anda persis seperti urutannya, dari kiri ke kanan, dan tidak ada pemeriksaan apakah angkanya sesuai dengan posisinya. Karena itu, susunlah dalam urutan ini: tinggi, rendah, dan penutupan; pembukaan, tinggi, rendah, dan penutupan; volume, tinggi, rendah, dan penutupan; atau volume, pembukaan, tinggi, rendah, dan penutupan. Jika kolom berada dalam urutan lain, bagan tetap digambar, tetapi tandanya memiliki arti lain (titik penutupan berada pada kolom harga ketiga, dan kotak membentang dari kolom harga pertama ke kolom harga terakhir). Dengan volume, volume dibaca dari sumbu kiri berupa kolom, dan harga dibaca dari sumbu kedua di sebelah kanan. Jika jumlah kolom tidak sesuai dengan jenisnya, JeffOffice memberi tahu berapa kolom yang dibutuhkan dan tidak membuat bagan.

Bagan **gelembung** menampilkan tiga angka untuk setiap titik: seberapa jauh ke samping (x), seberapa tinggi (y), dan seberapa besar gelembungnya (ukuran). Di JeffCrunch, pilih sel dengan nilai x di kolom pertama, lalu untuk setiap seri, sebuah kolom nilai y dan sebuah kolom ukuran, sehingga kolom setelah kolom pertama berpasangan, dan kolom terakhir yang tersisa menjadi seri dengan gelembung yang semuanya berukuran sama (cara yang sama juga berlaku jika data disusun dalam baris). Jika hanya ada dua kolom, semua gelembung berukuran sama. Satu kolom atau satu baris saja ditolak dengan pesan, dan tidak ada bagan yang dibuat. Di Write, Deck, dan Pub, **Edit Data** mencantumkan angka x terlebih dahulu, lalu berdampingan, angka y setiap seri beserta ukurannya. Gelembung terbesar kira-kira seperempat tinggi area plot bagan, dan setiap gelembung lainnya digambar sehingga luasnya, bukan lebarnya, sebanding dengan ukurannya. Gelembung berukuran 0, tanpa ukuran, atau berukuran bukan angka tidak digambar, begitu pula gelembung negatif kecuali Anda menampilkan gelembung negatif; gelembung negatif yang ditampilkan berwarna putih dengan garis tepi hitam tipis dan berukuran sama dengan nilainya tanpa tanda minus. Sumbu dibuat cukup lebar agar tidak ada gelembung yang terpotong, kecuali Anda mengunci sumbunya; jika dikunci, gelembung akan terpotong di tepi area plot. Efek **3-D** memberi bayangan pada setiap gelembung seperti bola; gelembung tetap berupa lingkaran datar. Untuk mengubah cara gelembung digambar, klik tombol **Elemen Bagan** (+) lalu pilih **Gelembung**: **Skala Ukuran Gelembung** menentukan seberapa besar gelembung terbesar, dari 0 hingga 300 persen (100 adalah ukuran biasa, dan gelembung membesar lebih lambat daripada angkanya); **Tampilkan Gelembung Negatif** menggambar gelembung berukuran negatif; dan **Ukuran Adalah Luas** atau **Ukuran Adalah Lebar** menentukan arti ukuran. **Tukar Baris dan Kolom** tidak ditawarkan untuk bagan gelembung, karena angka x, angka y, dan ukurannya bukan jenis angka yang sama. Mengubah bagan menjadi bagan gelembung akan menempatkan titiknya menurut angka kategorinya (atau 1, 2, 3 jika berupa kata) dan memberi semuanya satu ukuran yang sama; jika diubah kembali, ukurannya tetap tersimpan. Bagan gelembung digambar dari sebagian gelembungnya jika jumlahnya lebih banyak daripada yang dapat ditampilkan gambar, dan gelembung terbesar selalu dipertahankan.

Bagan **bertumpuk** menumpuk seri di atas satu sama lain. Bagan **bertumpuk 100%** membuat setiap tumpukan setinggi sama, sehingga Anda melihat proporsinya. Bagan **sebar** menempatkan setiap titik sesuai dengan dua angkanya.

Bagan muncul dengan angka contoh, sejajar dengan teks, seperti huruf besar di awal paragraf. Tab **Format Bagan** akan terbuka.

## Mengambil bagan dari berkas

Letakkan kursor di tempat bagan akan ditampilkan, klik **Sisipkan > Bagan > Dari Berkas**, lalu pilih sebuah presentasi (.pptx), dokumen (.docx), atau buku kerja (.xlsx). Jika berkas berisi satu bagan, bagan itu langsung dimasukkan. Jika berisi lebih dari satu, daftar akan menunjukkan letak setiap bagan (slaid, lembar, atau paragraf yang mendahuluinya); pilih satu lalu klik **OK**. Paling banyak 200 bagan pertama yang ditampilkan dalam daftar, dan daftar akan memberi tahu jika ada lebih banyak.

- Bagan dimasukkan sejajar dengan teks, sebagai satu langkah yang dapat diurungkan.
- Bagan dari presentasi atau dokumen dibawa bersama buku kerjanya. Jika kisi dapat menampung angkanya, **Edit Data** dapat mengubah selnya, sama seperti untuk bagan lain yang memiliki buku kerja.
- Bagan dari buku kerja dibawa bersama angka yang ditampilkannya, bukan sel buku kerjanya, dan bilah status akan memberi tahu Anda hal itu. Jika kisi dapat menampung angka tersebut, **Edit Data** dapat mengubahnya di sini, dan tidak pernah mengubah buku kerja.
- Bagan ini adalah salinan. Tidak ada tautan ke berkas yang disimpan, dan perubahan berikutnya pada berkas tidak akan memengaruhinya. Buku kerja yang dirujuk bagan melalui nama berkas atau alamat web tidak pernah dibuka: bagan tetap menyimpan angka yang ditampilkannya.
- Dokumen menyimpan paling banyak 300 buku kerja bagan, dengan total 64 MB untuk seluruh bagiannya. Bagan melebihi batas itu dibawa dengan angka yang ditampilkannya, dan bilah status akan memberi tahu Anda.
- Beberapa bagan hanya dapat dibaca: bagan ditampilkan apa adanya, angkanya tidak dapat diubah di sini, dan bilah status menjelaskan alasannya. Perintah untuk angkanya diredupkan, dan tips-nya menjelaskan hal yang sama.
- Bagan dengan jenis yang belum dapat digambar tetap dicantumkan, tetapi memilihnya tidak memasukkan apa pun, dan sebuah pesan akan menyatakannya.

## Mengetik angka sendiri

Pilih bagan lalu klik **Format Bagan > Edit Data**. Sebuah tabel akan terbuka.

- Kolom pertama berisi kata-kata di bawah titik (**kategori**), misalnya nama bulan.
- Baris pertama berisi nama setiap **seri**, yaitu satu kelompok angka, misalnya satu produk.
- Sel lainnya berisi angkanya.

Klik **Tambah Baris** atau **Tambah Kolom** untuk menambah, atau **Hapus Baris Terakhir** atau **Hapus Kolom Terakhir** untuk mengurangi. Klik **OK**. Jika sebuah sel bukan angka, bagan tidak akan berubah, dan bilah status memberi tahu baris mana yang bermasalah. Sebuah bagan dapat memiliki hingga 200 kategori dan 24 seri.

Untuk bagan sebar, kolom pertama berisi angka yang menempatkan titik dari kiri ke kanan.

Bagan yang Anda buat di sini juga menyimpan buku kerja kecil (berkas lembar kerja) di dalam berkas Anda, dengan kata-kata dan angka yang sama, sehingga program lain dapat membuka data bagan tersebut. Kata-kata dalam bagan disimpan paling banyak 256 karakter, dan pemisah baris atau karakter kontrol lainnya diubah menjadi spasi. Seri tanpa nama diberi nama **Seri1**, **Seri2**, dan seterusnya. Jika dokumen sudah menyimpan jumlah buku kerja terbanyak yang diizinkan, bilah status akan menyatakan bahwa bagan tidak dapat menyimpan buku kerjanya, dan bagan menyimpan angkanya di dalam dirinya sendiri.

## Bagan dengan buku kerja: rumus diperbolehkan

Bagan yang memiliki buku kerja di belakangnya (yang dibuat di sini, atau yang dibawa bersama buku kerjanya) akan membuka buku kerja itu sebagai lembar ketika Anda mengklik **Edit Data** pada tab **Bagan** atau tab **Format Bagan**. Ketik di sel mana pun, gunakan bilah rumus di atas sel, dan gunakan tab jika buku kerja memiliki lebih dari satu lembar. Angka yang dibaca bagan boleh berupa rumus, seperti `=SUM(B2:B5)`, atau rujukan ke sel pada lembar lain dalam buku kerja yang sama. Klik **Selesai** dan bagan akan menampilkan isi sel saat ini. Buku kerja, dengan rumusnya, dan angka bagan dimasukkan bersama sebagai satu langkah yang dapat diurungkan. **Batal** atau **Esc** tidak mengubah apa pun.

Lembar tidak pernah membuka berkas lain dan tidak pernah mengambil apa pun dari web. Buku kerja yang sangat besar tidak dibuka sebagai lembar. Jika Anda menambah baris atau kolom di atas atau di dalam sel yang dibaca bagan, bagan akan mengikutinya. Jika Anda menambah, menghapus, mengganti nama, atau memindahkan lembar, atau menghapus sel yang dibaca bagan, lembar akan memberi tahu Anda, dan **Selesai** menunggu sampai Anda membatalkan perubahan itu.

Sel yang dibaca bagan ditandai dengan warna, dan sebuah garis di atas sel menyebutkannya. Untuk menambah seri pada bagan yang dibuat di sini, isi kolom tepat di sebelah kanan seri terakhir, dengan namanya di atas dan angka di bawahnya. Untuk menambah titik, isi baris tepat di bawah baris terakhir. Pilih **Selesai** dan bagan akan menerimanya. Untuk menghapus seri atau titik terakhir, kosongkan kolom atau barisnya. Celah, yaitu kolom atau baris kosong di antaranya, tidak diambil, dan sel kosong, atau galat seperti #DIV/0!, menjadi celah dalam bagan.

**Pilih Data** dan **Tukar Baris dan Kolom** tetap tersedia untuk bagan yang dibuat di sini selama selnya berdampingan seperti ini. Keduanya membuat ulang buku kerja dari angka yang dimiliki bagan, sehingga rumus menjadi hasilnya (Urungkan akan mengembalikannya). Jika Anda memindahkan sel-sel itu berjauhan, misalnya dengan menyisipkan kolom di antara dua seri, **Selesai** akan memberi tahu Anda terlebih dahulu dan memungkinkan Anda kembali. Seri yang Anda sembunyikan dengan filter bagan tetap tersembunyi saat Anda mengedit data, dan lembar akan menampilkan seluruh selnya.

## Bagan yang disimpan program lain

Beberapa bagan yang disimpan program lain menyimpan angkanya dalam **buku kerja** kecil (berkas lembar kerja) yang tersimpan di dalam berkas Anda. Pilih bagan seperti itu lalu klik **Format Bagan > Edit Data**. Tabel menampilkan sel-sel buku kerja tersebut yang dibaca bagan. Ubah angka, nama di bawah titik, atau nama seri, lalu klik **OK**. Perubahan masuk ke buku kerja dan bagan sekaligus, sebagai satu langkah yang dapat diurungkan, sehingga program lain juga menampilkan angka baru.

Anda tidak dapat menambah atau menghapus baris atau kolom dari bagan seperti ini, dan **Data Bagan** serta **Tukar Baris dan Kolom** diredupkan, karena bagan terikat pada sel-sel tersebut. Hal yang sama berlaku jika bagan membaca sel di berkas lain, pada blok yang bukan satu kolom atau satu baris, atau pada sel yang berisi rumus, tanggal, atau kata sebagai ganti angka. Perintah itu diredupkan, dan tipsnya menjelaskan alasannya.

## Mengubah tampilannya

Perintah-perintah ini berada pada tab **Format Bagan**. Setiap perintah merupakan satu langkah yang dapat diurungkan, dan bagan tetap mempertahankan warnanya serta tampilan lainnya.

- **Ubah Jenis Bagan** mengubah bagan menjadi jenis lain dengan angka yang sama. Mengubah ke jenis saham memerlukan seri bagan dalam urutan yang diminta jenis tersebut; jika tidak, program akan menyebutkan urutannya dan membiarkan bagan apa adanya.
- **Judul Bagan** menampilkan atau menyembunyikan judul. **Edit Judul Bagan** mengubah kata-katanya.
- **Legenda** adalah kunci yang menjelaskan warna mana untuk seri mana. Letakkan di kanan, atas, kiri, atau bawah, atau hilangkan.
- **Sumbu** menampilkan atau menyembunyikan garis kata-kata di bawah bagan (**kategori**) dan garis angka di sampingnya (**nilai**), serta menetapkan judul untuk masing-masing. Bagan lingkaran tidak memiliki sumbu.
- **Garis Kisi** menggambar garis tipis melintasi bagan untuk membantu mata Anda mengikuti angka. Garis **utama** berada pada angka utama di sisi, dan garis **kecil** berada di antaranya.
- **Gaya Bagan** memilih salah satu dari delapan gaya keseluruhan.
- **Label Data** menuliskan setiap angka pada kolom, titik, atau irisannya.
- **Tata Letak Teks**, **Teks Alternatif**, serta **Tinggi** dan **Lebar** bekerja seperti pada gambar. Lihat [Menambah dan mengubah gambar](pictures).

## Tab Bagan

Pilih sebuah bagan dan tab **Bagan** akan terbuka di samping tab **Format Bagan**. Semua yang ada di dalamnya mengubah bagan dalam satu langkah yang dapat Anda urungkan.

- **Bagian Bagan** menambah, menghapus, atau menempatkan bagian dari bagan: **Sumbu**, **Judul Sumbu**, **Judul Bagan**, **Label Data** (isinya, letaknya, dan tanda di antaranya), **Garis Kisi**, **Legenda**, **Bilah Kesalahan** (batang pendek yang menunjukkan seberapa jauh sebuah angka mungkin meleset), **Garis** (garis jatuh, garis tinggi-rendah, dan batang naik-turun), **Tabel Data** (kisi angka di bawah bagan, dengan kolom untuk setiap kategori; daftarnya menyalakan dan mematikan tabel, serta mengatur garis di antara baris, garis di antara kolom, garis tepi, dan kunci legenda yang menampilkan warna setiap seri di samping namanya; tersedia untuk bagan kolom, garis, dan area), dan **Garis Tren** (garis yang menunjukkan ke mana arah angka, dengan persamaannya jika Anda menginginkannya).
- **Tata Letak** mengatur beberapa bagian sekaligus, seperti judul, legenda, label, dan garis kisi.
- **Warna** memberi seri kumpulan warna baru. **Tampilan** memberi seluruh bagan suatu tampilan, seperti polos, bersih, gelap, atau lembut.
- **Tukar Baris dan Kolom** membalik angka: seri menjadi kata-kata di bawah titik, dan kata-kata itu menjadi seri.
- **Data Bagan** mencantumkan seri. Centang seri yang akan digambar, ubah namanya, dan pindahkan ke atas atau ke bawah.
- **Edit Data** membuka tabel angka.
- **Jenis Bagan** menampilkan gambar setiap jenis. Pilih satu jenis untuk seluruh bagan, atau pilih jenis untuk setiap seri, seperti kolom dengan garis di atasnya.
- **Format Bagian Bagan** mengatur isian dan garis tepi halaman bagan, area plot (kotak tempat tanda-tanda berdiri), atau satu seri. Untuk garis, juga diatur apakah garisnya halus dan tanda apa yang berdiri di setiap titik.
- **Pilihan Saat Ini** mencantumkan bagian-bagian bagan: area bagan, area plot, dan setiap seri. Pilih salah satu, dan **Format Pilihan** akan membuka jendela format pada bagian tersebut. **Atur Ulang agar Sesuai Gaya** menghapus yang telah diatur pada bagian yang dipilih dan mengembalikan apa yang diberikan gaya bagan kepadanya. Untuk area bagan, itu berarti isiannya, garis tepinya, dan warna teks yang diatur oleh sebuah tampilan (teks terang pada tampilan gelap kembali ke warna teks tema). Untuk area plot, itu berarti isian dan garis tepinya. Untuk seri, itu berarti warnanya (yang diberikan oleh pilihan Warna atau gaya bagan), garis tepinya, penandanya sebagaimana jenis bagan memilikinya, dan warna titik-titiknya; garis halus tetap halus jika jenis bagannya memang halus. Perintah ini tidak mengubah judul, legenda, label, sumbu, garis kisi, atau data, dan tidak berpengaruh pada bagian yang sudah sesuai. Perintah ini merupakan satu langkah Urungkan.
- **Format Sumbu Horizontal** dan **Format Sumbu Vertikal** mengatur angka terendah dan tertinggi, ukuran setiap langkah, urutan, tempat sumbu lain memotong, tampilan angka, dan tanda skala.

## Tombol di samping bagan

Tiga tombol kecil berada di sebelah kanan bagan yang dipilih.

- **Elemen Bagan** (tanda plus) membuka menu yang sama dengan **Bagian Bagan**.
- **Warna dan Gaya Bagan** (kuas) mencantumkan kumpulan warna dan tampilan.
- **Filter Bagan** (corong) mencantumkan seri. Hapus centang pada sebuah seri untuk menyembunyikannya dari gambar. Berkas tetap menyimpan seri tersebut, sehingga seri akan kembali saat Anda mencentangnya lagi. Bagan selalu menyisakan setidaknya satu seri yang terlihat.

## Menyimpan bagan dalam berkas OpenDocument

Jika Anda menyimpan dokumen sebagai berkas **teks OpenDocument** (`.odt`), setiap bagan dimasukkan sebagai objek tersendiri, dan saat dibuka kembali, bagan tetap dapat diubah. Jenis, angka, judul, legenda, label, warna, sumbu, garis kisi, hingga empat garis tren untuk setiap seri, dan bilah kesalahan tetap dipertahankan. Beberapa bagian tidak cocok dengan format itu, seperti tabel data, garis jatuh, garis tinggi-rendah, batang naik-turun, dan bilah kesalahan yang nilainya Anda ketik sendiri. JeffWrite mencantumkan apa saja yang dihilangkan ketika Anda menyimpan.

## Bagan dalam dokumen lain

JeffWrite menampilkan bagan yang dimiliki sebuah dokumen dan mempertahankannya seperti semula. JeffWrite dapat mengubah jenis, judul, legenda, dan label sebuah bagan yang dapat ditulis secara utuh. Jika bagan memiliki bagian yang tidak diubah JeffWrite, seperti efek khusus, program akan memberi tahu dan membiarkan bagan itu apa adanya. Jika bagan membaca angkanya dari lembar kerja yang disimpan bersamanya, Anda dapat mengubah segala sesuatu selain angkanya.
