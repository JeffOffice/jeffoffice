# Alat data

<!-- keywords: peramalan, lembar ramalan, nilai masa depan, interval kepercayaan, musiman, tren, pemulusan, formulir, formulir data, entri data, rekaman, catatan, rekaman baru, temukan berikutnya, temukan sebelumnya, kriteria, pengelola skenario, skenario, analisis what-if, apa jika, ringkasan skenario, data, tab data, teks ke kolom, pisah, pemisah, koma, tab, lebar tetap, hapus duplikat, goal seek, pencarian target, subtotal, total, filter lanjutan, kondisi, validasi data, lingkari data tidak valid, lingkaran merah, hapus lingkaran validasi, konsolidasi, gabungkan rentang, izinkan, daftar, tarik-turun, pesan masukan, peringatan galat, baris berulang, unik, berkas teks, csv, dari teks, kolom, pembatas, tanda kutip, edit tautan, perbarui nilai, ubah sumber, tautan, eksternal, sumber, putus tautan, periksa status, sumber terbuka -->

Tab **Data** berisi alat yang bekerja pada daftar nilai: mengambil teks dari berkas, mengurutkan daftar, memisahkan teks menjadi kolom, dan menghapus baris yang berulang.

## Impor Teks ke Lembar

**Impor Teks ke Lembar** berada di grup **Dapatkan Data**, di sebelah **Dari Teks/CSV**. Dari Teks/CSV membuka berkas sebagai buku kerja baru. Perintah ini memasukkan nilai berkas ke lembar yang sedang Anda kerjakan, dengan nilai pertama masuk ke sel yang Anda pilih. Pilih berkas, dan jendela yang sama akan terbuka untuk mengatur cara berkas dipisah menjadi kolom dan isi setiap kolom (lihat di bawah). Nilai dimasukkan sebagai satu langkah **Urungkan**, dan menggantikan isi sel-sel tersebut.

Ada beberapa batasan, dan Anda akan diberi tahu jika salah satunya tercapai:

- Hanya berkas teks berisi nilai yang dapat dibaca (.csv, .tsv, atau .txt). Buku kerja atau jenis berkas lain ditolak, bahkan jika namanya berakhiran .csv. Untuk melihatnya, gunakan **Buka**.
- Isian tetap berupa teks kecuali berupa angka biasa, sehingga kode seperti 007 tetap mempertahankan angka nolnya. Isian yang diawali tanda sama dengan menjadi rumus hanya jika kotak **Baca rumus** dicentang dan berkas tidak berasal dari luar, seperti unduhan. Berkas dari luar tetap menyimpan isian tersebut sebagai teks, dan Anda akan diberi tahu.
- Satu langkah memasukkan paling banyak 100.000 sel. Baris yang tidak muat akan dilewati.
- Lembar berakhir pada baris dan kolom terakhirnya. Kolom dan baris di luar tepi itu dilewati. Jika sel yang dipilih berada begitu jauh sehingga tidak ada yang muat, tidak ada yang dimasukkan, dan Anda diminta memilih sel yang lebih dekat ke awal.
- Hanya 32 megabita pertama dari berkas yang dibaca, dan Anda akan diberi tahu jika sisanya dilewati.

Jika ada yang dilewati, pesan akan menyebutkan jumlah baris dan kolomnya, dan mengingatkan bahwa **Buka Berkas Teks** pada tab Berkas membuka seluruh berkas sebagai buku kerja tersendiri.

## Dari Teks/CSV

**Dari Teks/CSV** membuka berkas teks (.csv, .tsv, atau .txt). Perintah ini sama dengan **Buka Berkas Teks** pada tab Berkas. JeffCrunch menanyakan cara berkas dipisah menjadi kolom dan isi setiap kolom, lalu menampilkannya sebagai buku kerja baru. Jendela yang sama terbuka saat Anda membuka berkas teks atau menggunakan **Tempel Impor Teks**.

Jendela menebak isi setiap kolom dari 200 baris pertama berkas, dan menampilkan tebakan di kotak di atas kolom. Ubah kolom mana pun sebelum Anda membuka berkas. Jenis yang Anda ubah tidak akan pernah diganti oleh tebakan berikutnya, meskipun Anda kemudian mengubah pemisah. Tebakan hanya melakukan tiga hal pada sebuah kolom: membiarkan kolom sebagai **Apa adanya**, yaitu cara berkas dibaca jika tidak ada yang ditebak; menjadikan kolom **Teks** agar terlindungi; atau menjadikan kolom tanggal dengan urutan yang dibuktikan oleh nilainya. Aturannya sebagai berikut:

- Kolom tetap **Apa adanya** jika Apa adanya membaca nilainya dengan benar: angka, benar dan salah, waktu, tanggal yang ditulis dengan nama bulan, angka bertanda seperti -5 dan +3, kata, dan nomor versi seperti 1.13.2. Mengubahnya hanya akan memperburuk keadaan.
- Kolom adalah **tanggal** hanya jika setiap nilainya memiliki tahun empat digit (atau berupa tanggal lengkap seperti 2024-05-13) dan terbaca sebagai tanggal dalam satu urutan saja (bulan, hari, tahun; hari, bulan, tahun; atau tahun, bulan, hari). Tanggalnya ditampilkan seperti tanggal yang Anda ketik. Jika lebih dari satu urutan cocok untuk semua nilai, seperti 05/06/2024, kolom tetap sebagai **Teks**, jendela mencantumkannya, dan Anda memilih urutannya dari kotaknya.
- Nilai dengan tiga angka dan tanpa tahun empat digit, seperti 1.13.2 atau 13.05.24, tidak pernah dijadikan tanggal oleh tebakan. Jika Apa adanya akan menyimpannya sebagai teks, kolom tetap Apa adanya; jika Apa adanya akan mengubahnya menjadi tanggal, kolom menjadi **Teks**. Dalam kedua kasus, jendela mencantumkan kolom yang mungkin berupa tanggal dengan tahun dua digit, sehingga Anda dapat memilih urutannya.
- Kolom adalah **Teks** jika sebuah nilai memiliki angka nol di depan lebih dari satu digit atau memiliki lebih dari 15 digit, jika tanda plus mendahului tujuh digit atau lebih (nomor telepon), atau jika eksponen seperti 1E5 berada di sebelah nilai lain.
- Nilai yang diawali tanda sama dengan diserahkan pada kotak **Baca rumus**. Jika kotak dicentang, kolom tetap Apa adanya agar nilai dibaca sebagai rumus. Jika tidak dicentang, kolom menjadi **Teks**.
- Centang **Baris pertama berisi nama kolom**, dan baris pertama tidak dipakai untuk tebakan. Jendela akan mencentangnya jika baris pertama berupa teks di atas angka atau tanggal.
- Kolom setelah kolom ke-100 dimasukkan sebagai teks.

Hanya 200 baris pertama yang diperiksa, sehingga nilai yang lebih jauh ke bawah bisa mengejutkan. Pada kolom tanggal, nilai yang lebih jauh ke bawah dan bukan tanggal dalam urutan yang dipilih akan dimasukkan sebagai teks, tidak pernah sebagai tanggal yang keliru. Pada kolom Teks, setiap nilai dimasukkan persis seperti yang tertulis. Pada kolom Apa adanya, nilai yang lebih jauh ke bawah dibaca seperti Apa adanya membacanya di tempat lain.

**Tempel Impor Teks** memasukkan teks seolah-olah Anda mengetiknya, dengan tanda desimal dan pemisah ribuan Anda sendiri. Karena itu, jendelanya tidak memiliki kotak untuk tanda-tanda tersebut, dan tebakan membaca teks dengan cara yang sama seperti saat ditempel. Jendela untuk berkas memilikinya.

## Dari Berkas

**Dari Berkas** di grup **Dapatkan Data** memuat baris dari berkas JSON, berkas XML, atau buku kerja lain sebagai tabel. Hanya berkas di komputer ini yang dapat dimuat. Alamat web atau berkas di komputer lain ditolak.

1. Klik **Dari Berkas**, lalu **Telusuri** dan pilih berkas. Baris pertama langsung ditampilkan, beserta jenis setiap kolom yang ditemukan JeffCrunch dari baris-baris pertama itu: angka, tanggal, benar atau salah, atau teks. Seluruh berkas diperiksa saat dimuat, sehingga sebuah kolom dapat berakhir sebagai teks. Tidak ada yang berubah di lembar sampai Anda mengklik **Muat**.
2. Jika berkas berisi lebih dari satu daftar, pilih daftar yang akan dimuat. Pada berkas JSON, daftar berupa item dengan nilai bernama, seperti `$.items`. Pada berkas XML, berupa item yang berulang, seperti `/feed/entry`. Pada buku kerja, berupa lembar, tabel, atau rentang bernama.
3. Item JSON di dalam item lain menjadi kolom bernama `luar.dalam`, hingga empat tingkat. Daftar nilai biasa digabung menjadi satu sel (10.000 nilai pertama), atau dibentangkan ke beberapa kolom (16 pertama), sesuai pilihan Anda. Pada XML, atribut dan item anak menjadi kolom. Dua nilai yang berbeda tidak pernah berbagi kolom: jika dua nilai akan mendapat nama yang sama, nilai kedua diberi angka tambahan, atau pada XML diberi awalan, dan catatan menyebutkannya. Nama yang berulang dalam satu item JSON menyimpan nilai terakhirnya, dan catatan menyebutkannya. Angka yang terlalu besar atau terlalu kecil untuk sebuah sel disimpan sebagai teks seperti yang tertulis, dan karakter yang tidak dapat dibaca ditampilkan sebagai tanda pengganti; keduanya dicatat.
4. Centang **Muat setiap kolom sebagai teks** untuk mempertahankan setiap nilai seperti yang tertulis. Kolom angka dengan angka nol di depan, seperti 007, selalu disimpan sebagai teks.
5. Ketik sel tempat tabel akan diletakkan, lalu klik **Muat**. Jika tabel akan menutupi sel yang berisi sesuatu, JeffCrunch bertanya dahulu sebelum menggantinya. Jika tidak ada ruang, atau lembarnya dilindungi, Anda akan diberi tahu dan tidak ada yang berubah.

Tabel adalah satu langkah **Urungkan**. Tabel mengingat berkas dan pilihan Anda. Untuk membaca berkas lagi, klik sel di dalam tabel lalu klik **Segarkan** pada tab Data. **Segarkan Semua** adalah tombol besar di sebelahnya: tombol ini membaca setiap tabel yang dibuat oleh Dapatkan Data, lalu menyegarkan setiap tabel pivot, semuanya sebagai satu langkah Urungkan. Tabel bertambah atau berkurang mengikuti baris berkas. Kolom yang Anda tambahkan di sebelah tabel tetap ada: rumus yang Anda salin ke bawah akan diisikan ke baris baru, dan baris yang hilang dari berkas juga dihapus darinya. Jika berkas hilang atau tidak dapat dibaca, Anda akan diberi tahu dan tidak ada yang berubah. Jika kolom berkas berubah, Anda diberi tahu kolom mana yang hilang atau baru, dan tidak ada yang berubah. Buat ulang tabel dengan Dapatkan Data, atau kembalikan kolom ke dalam berkas.

Tautan ke berkas disimpan di dalam tabel, dalam buku kerja `.xlsx` yang tersimpan, pada bagian yang diabaikan program lain. Tautan memuat jalur lengkap berkas di komputer ini, sehingga siapa pun yang menerima buku kerja dapat membaca jalur tersebut. Untuk menghapusnya sebelum Anda membagikan buku kerja, gunakan **Periksa**, lalu **Tautan ke berkas data**, lalu **Hapus**. Salinan yang disimpan dalam jenis berkas lain tidak menyimpannya, dan **Periksa Kompatibilitas** akan memberi tahu Anda. **Periksa** mencantumkan tautan di bawah **Tautan ke berkas data** dan dapat menghapusnya. Tabel dan selnya tetap ada.

Berkas dibaca dengan batasan: berkas hingga 64 MB, 200.000 baris, 256 kolom, dan 32.767 karakter dalam satu sel. XML yang memuat deklarasi tipe dokumen atau entitas ditolak. Apa pun yang terpotong oleh batasan akan disebutkan.

## Kueri & Koneksi

**Kueri & Koneksi** di grup **Dapatkan Data** mencantumkan setiap tabel yang dibuat oleh Dapatkan Data. Setiap baris menampilkan nama kueri, berkas yang dibacanya, waktu terakhir dijalankan, jumlah baris yang dihasilkan, dan apakah kueri dapat dijalankan. Pilih satu baris dan klik **Segarkan** untuk membaca berkasnya lagi, atau klik **Segarkan Semua** untuk setiap kueri yang dapat dijalankan. Sebuah kueri dapat memiliki langkah, seperti memilih kolom, memfilter baris, mengurutkan, atau mengubah kolom menjadi angka atau tanggal. Segarkan menjalankan langkah-langkah itu lagi pada berkas sebagaimana adanya saat ini. Jika sebuah langkah tidak dapat dijalankan, Anda diberi tahu langkah mana dan alasannya, dan tabel tetap menyimpan datanya yang lama. Kueri yang disimpan oleh versi program yang lebih baru tercantum, tidak dapat dijalankan, dan disimpan persis seperti semula. Kueri yang tidak dapat dibaca juga tercantum, dan keterangannya disebutkan.

Pilih satu baris lalu klik **Edit** (atau klik sel di dalam tabel dan gunakan **Edit Kueri** pada **Alat Tabel**) untuk melihat dan mengubah langkah-langkahnya. Jendela mencantumkan langkah secara berurutan dan menampilkan 1.000 baris pertama berkas setelah langkah yang Anda pilih. Klik judul kolom, atau tekan tombol Menu pada sebuah sel, untuk menambahkan langkah untuk kolom tersebut: menghapusnya, memilih kolom, mengganti namanya, memfilter baris, mengurutkan, atau mengubah jenisnya. **Ganti Nama Langkah**, **Edit Pengaturan Langkah**, **Hapus Langkah**, **Pindah ke Atas**, dan **Pindah ke Bawah** mengubah daftar; langkah yang tidak dapat dijalankan menjelaskan alasannya di bawahnya, dan langkah-langkah setelahnya dibuat redup; baris yang ditampilkan adalah baris setelah langkah terakhir yang berhasil dijalankan. **Tutup & Muat** membaca berkas lagi melalui langkah-langkah itu dan memasukkan baris ke dalam tabel sebagai satu langkah **Urungkan**; **Batal** tidak mengubah apa pun. Jendela akan bertanya dahulu sebelum membaca berkas dari buku kerja yang dibuka, sebagaimana **Segarkan** lakukan.

Rumus, bagan, atau rentang lain di sebelah atau di bawah tabel kueri membaca sel pada posisinya, bukan baris yang pertama kali dilihatnya. Jadi setelah langkah atau **Segarkan** mengubah jumlah baris atau baris yang dimaksud, rumus itu membaca apa pun yang ada di sel-sel tersebut saat itu.

Saat Anda membuka buku kerja yang dibuat orang lain, kuerinya tidak dibaca sampai Anda menyetujuinya. Pertama kali Anda mengklik **Segarkan** atau **Segarkan Semua** untuk kueri dari buku kerja yang dibuka, sebuah kotak menampilkan jalur lengkap berkas yang diminta untuk dibaca oleh buku kerja. Klik **Baca Berkas** hanya jika Anda mempercayai asal buku kerja tersebut. **Jangan Baca** membiarkan semuanya seperti semula. Setelah Anda mengklik **Baca Berkas**, jendela tidak akan menanyakan berkas yang sama lagi sampai Anda menutupnya. Jawabannya tidak pernah disimpan di dalam buku kerja. Jika Anda memilih **Perbarui semuanya** di **Opsi > Keamanan**, JeffCrunch juga mengingat pasangan (buku kerja ini dan berkas itu) dalam pengaturan Anda sendiri, dan **Lupakan Semua** di sana menghapusnya. Kueri yang Anda buat sendiri dengan **Dari Berkas** dibaca tanpa bertanya.

**Ubah Jenis** mengubah kolom menjadi teks, angka, atau tanggal. Angka dapat memiliki tanda desimal dan tanda pemisah kelompok, seperti 1.234,5 atau 1,234.5. Tanda pemisah kelompok hanya dihitung di antara kelompok tiga digit, sehingga 12,34 tidak dibaca sebagai 1234. Tanggal dibaca dalam urutan yang Anda pilih, dengan empat digit untuk tahun. Tahun dua digit, angka negatif dalam tanda kurung seperti (5), dan persen seperti 5% tidak dibaca. Langkah berhenti, menyebutkan nilai dan barisnya, dan tabel tetap menyimpan data lamanya. Filter dan pengurutan menempatkan angka terlebih dahulu, kemudian tanggal yang ditulis sebagai tahun-bulan-hari, kemudian teks, dan sel kosong di akhir. Filter yang membandingkan angka dengan teks atau tanggal tidak menyisakan apa pun.

## Edit Tautan

Jika sebuah buku kerja memiliki rumus yang membaca buku kerja lain (seperti ='[Harga.xlsx]Sheet1'!A1), **Edit Tautan** di grup **Dapatkan Data** mencantumkan buku kerja lain tersebut, yang disebut sumber. Setiap baris menampilkan lokasi sumber dan statusnya. Sampai buku kerja dibuka kembali bersama sumbernya, buku kerja menampilkan angka yang disimpan berkasnya dari sumber tersebut.

- **Periksa Status** mencari setiap sumber di komputer ini dan menyatakan **Ditemukan**, atau menyatakan bahwa sumber tidak ditemukan. Sumber di web tidak pernah diambil: statusnya **Belum diperbarui**, **Perbarui Nilai** dan **Ubah Sumber** ke alamat web tidak mengubah apa pun, dan nilai yang tersimpan dalam berkas ditampilkan. Tautan disimpan seperti semula saat Anda menyimpan.
- **Perbarui Nilai** membaca sumber yang dipilih dari komputer ini dan memberi setiap sel yang hanya merupakan referensi ke salah satu selnya nilai yang dimiliki sel tersebut sekarang. Sel yang melakukan sesuatu dengan nilainya, seperti `=[1]Harga!A1*2`, tetap menyimpan angka yang disimpan berkasnya, dan pesan di bawah daftar menyebutkan berapa sel yang diperbarui dan berapa yang tidak. Perbarui Nilai adalah satu langkah, sehingga **Urungkan** mengembalikan nilai lama. Nilai baru juga ditulis ke bagian tautan itu sendiri dalam berkas saat Anda menyimpan, sehingga buku kerja menampilkannya saat dibuka kembali, meskipun sumbernya tidak ada.
- **Ubah Sumber** memungkinkan Anda memilih berkas lain untuk tautan yang dipilih, misalnya saat buku kerja dipindahkan. Rumusnya tetap seperti semula. Lokasi baru ditulis ke berkas saat Anda menyimpan, dan **Urungkan** membatalkan perubahan itu.
- **Buka Sumber** membuka sumber yang dipilih di jendela baru, jika sumbernya ditemukan.
- **Putus Tautan** mengubah setiap sel yang membaca sumber yang dipilih menjadi nilai yang ditampilkannya sekarang, dan nama yang mewakili lokasi di dalamnya menjadi **#REF!**. JeffCrunch bertanya dahulu. Putus Tautan adalah satu langkah, sehingga **Urungkan** mengembalikan rumus, nama, dan tautan, sampai Anda menyimpan buku kerja. Jika tidak ada tautan yang tersisa, berkas disimpan tanpa bagian-bagian yang menyimpannya.

### Mengetik tautan ke buku kerja lain

Anda dapat mengetik nama buku kerja dalam rumus, seperti `=[Harga.xlsx]Sheet1!A1*10`, atau dengan folder, seperti `='Anggaran/[Harga.xlsx]Sheet1'!A1` atau `='/home/saya/Anggaran/[Harga.xlsx]Sheet1'!A1`. Jika buku kerja itu terbuka, rumus membacanya. Jika tidak terbuka, JeffCrunch mencari di folder buku kerja ini (atau folder yang Anda ketik), dan tidak ada yang dibaca sampai sebuah kotak menampilkan jalur lengkap berkas dan Anda mengklik **Baca Berkas**. Jika Anda mengklik **Jangan Baca**, atau berkasnya tidak ada, rumus tidak dimasukkan dan sebuah pesan menjelaskan alasannya. Buku kerja yang belum disimpan tidak memiliki folder, jadi simpan terlebih dahulu. Jawabannya diingat dengan cara yang sama seperti untuk tautan buku kerja yang Anda buka (lihat Keamanan). Alamat web tidak pernah dibaca, dan buku kerja di komputer lain tidak dibaca dari rumus: gunakan **Edit Tautan** untuk itu. Buku kerja yang dibuka dari salinan yang disimpan JeffCrunch setelah terjadi kegagalan tidak pernah membaca tautannya saat dibuka; nilai yang tersimpan di dalamnya ditampilkan, dan **Perbarui Nilai** tergantung Anda untuk mengkliknya. Hanya yang Anda ketik sendiri, di sel atau di formulir data, yang dapat menimbulkan pertanyaan ini: nilai yang tersimpan dalam skenario, kontrol formulir, atau daftar tidak pernah membuat tautan ke buku kerja yang tidak terbuka, dan tidak ada yang ditanyakan atau dibaca untuknya. Alamat web, berkas di komputer lain, dan nama yang tidak dibaca program ini (seperti `CON` atau nama yang diawali `\\?\`) tidak pernah dibaca dari rumus, dan pesan hanya menampilkan awal dan akhir nama yang sangat panjang.

## Formulir

**Formulir** (di grup **Alat Data**, dan di kotak pencarian) menampilkan satu baris daftar sekaligus, sebagai formulir kecil. Daftar adalah tabel, atau blok sel dengan baris nama di atas dan baris data di bawah setiap nama. Klik sel mana pun di dalam daftar terlebih dahulu.

- Setiap kotak adalah satu kolom, diberi label sesuai nama di baris atas. Ketik di dalam kotak untuk mengubah nilai. Kotak yang berwarna abu-abu redup berisi rumus: formulir menampilkan hasilnya, dan Anda mengubah rumus di lembar.
- **Temukan Berikutnya** dan **Temukan Sebelumnya** pergi ke baris berikutnya dan sebelumnya. Berpindah ke baris lain, atau menekan **Enter**, menuliskan apa yang Anda ketik di baris ini.
- **Baru** menampilkan formulir kosong. Isi, lalu tekan **Baru** lagi, **Temukan Berikutnya**, atau **Tutup**. Baris ditambahkan di bawah baris terakhir daftar. Tabel bertambah satu baris. Jika sebuah sel di bawah daftar tidak kosong, formulir memberi tahu Anda dan tidak menambahkan apa pun.
- **Hapus** menghapus baris yang sedang Anda lihat, setelah meminta konfirmasi. Baris di bawahnya naik. Tabel selalu menyimpan paling sedikit satu baris data. Baris yang disembunyikan, atau yang disembunyikan oleh filter, tidak ditampilkan di formulir, tidak dihitung, dan tidak pernah dihapus olehnya. Jika daftar terlalu panjang untuk ditelusuri seluruhnya, formulir memberi tahu bahwa hanya baris pertama yang ditampilkan.
- **Pulihkan** membatalkan apa yang Anda ketik di baris ini, sebelum Anda berpindah darinya.
- **Kriteria** membantu Anda mencari baris. Ketik kondisi di satu atau beberapa kotak, lalu tekan **Temukan Berikutnya** atau **Temukan Sebelumnya**. Kondisi berupa nilai, seperti **Ann** (teks cocok dengan awal kata, dan **?** serta ***** mewakili huruf), atau nilai setelah tanda: **>100**, **<=5**, **<>0**, **=Oslo**. Sebuah baris harus memenuhi setiap kondisi yang Anda ketik. Tekan **Formulir** untuk kembali, atau **Hapus** untuk memulai lagi. Selama kriteria diatur, **Temukan Berikutnya** dan **Temukan Sebelumnya** melewati baris yang tidak memenuhinya.
- **Tutup** menuliskan baris dan menutup formulir.

Setiap baris yang Anda ubah, tambahkan, atau hapus adalah satu langkah, sehingga **Urungkan** di lembar membatalkannya sekaligus.

## Urutkan dan filter

Grup **Urutkan & Filter** memiliki perintah yang sama dengan menu **Urutkan dan Pilih Baris** pada tab Beranda. Lihat [Urutkan dan filter](sort-filter).

## Teks ke Kolom

Gunakan ini saat satu kolom memuat beberapa potong teks yang ingin Anda letakkan di kolom terpisah, seperti "Smith, Ann, 31".

1. Pilih sel-sel dari **satu** kolom.
2. Pilih **Teks ke Kolom** pada tab **Data**.
3. Pilih cara memisahkan teks:
   - **Pisah pada pemisah**: centang tanda yang berada di antara potongan: **Tab**, **Titik koma**, **Koma**, **Spasi**, atau **Lainnya**, tempat Anda mengetik tanda sendiri. **Perlakukan pemisah berurutan sebagai satu** mencegah dua koma berturut-turut membuat potongan kosong. **Teks dalam tanda kutip** menentukan tanda yang membungkus potongan yang tidak boleh dipisah, seperti "Lee, Bo". Di dalam tanda kutip, dua tanda berturut-turut berarti satu.
   - **Pisah pada posisi tetap**: ketik posisi tempat kolom baru dimulai, dengan menghitung karakter dari 1. Misalnya, 5, 12 memulai kolom baru pada karakter kelima dan kedua belas.
4. Pilih jenis setiap potongan: **Umum** membaca angka dan tanggal seperti yang Anda ketik, dan **Teks** mempertahankan setiap potongan apa adanya, sehingga "007" tetap "007".
   Untuk memperlakukan satu potongan secara berbeda, ketik nomornya di **Potongan** dan pilih cara membacanya: **Sama seperti di atas**, **Apa adanya**, **Teks**, tanggal yang ditulis sebagai **bulan, hari, tahun**, **hari, bulan, tahun**, atau **tahun, bulan, hari**, atau **Lewati**, yang menempatkan potongan itu di mana pun. Potongan pertama adalah 1. Potongan tanggal boleh memiliki bulan berupa nama (**5 Mar 2024**, **March 5, 2024**) dalam bahasa Inggris atau bahasa Anda, boleh dipisah dengan /, -, titik, koma, atau spasi, dan boleh diikuti waktu (**10:30**, **10:30:45**, atau **10:30 PM**). Potongan yang bukan tanggal dalam urutan yang Anda pilih (bulan 13, hari yang tidak ada, tahun yang bukan dua atau empat digit, atau waktu yang tidak masuk akal) disimpan sebagai teks, persis seperti yang diketik; tidak pernah dibaca dengan urutan lain.
5. Pada **Letakkan potongan mulai dari**, ketik sel pertama untuk potongan. Awalnya adalah sel pertama yang Anda pilih.
6. Kotak di bawah pilihan menampilkan beberapa baris pertama yang terpisah sesuai pilihan Anda. Tekan **OK**.

Potongan dimasukkan ke sel-sel di kanan sel pertama, dan menggantikan isi sel-sel tersebut. Teks ke Kolom adalah satu langkah yang dapat Anda urungkan.

## Hapus Duplikat

Gunakan ini untuk menyimpan hanya yang pertama dari setiap kelompok baris yang berulang.

1. Pilih sel-sel daftar, atau satu sel di dalamnya. JeffCrunch mengambil seluruh blok data di sekitar satu sel.
2. Pilih **Hapus Duplikat**.
3. Centang **Data saya memiliki baris header** jika baris pertama memuat nama. Baris itu tetap ada dan tidak dibandingkan.
4. Centang kolom yang harus sama agar dua baris dihitung sebagai berulang. Dua baris berulang hanya jika setiap kolom yang dicentang sama. Huruf besar dan kecil dianggap sama, dan rumus dihitung sebagai nilai yang dihasilkannya.
5. Tekan **OK**. Dialog memberi tahu berapa baris yang dihapus dan berapa yang tersisa.

Baris di bawah baris yang dihapus naik di dalam sel-sel yang dipilih, beserta format dan rumusnya. Sel-sel di bawah pilihan tidak bergeser. Baris kosong yang tertinggal di bagian bawah pilihan dikosongkan. Hapus Duplikat adalah satu langkah yang dapat Anda urungkan.

## Pencarian Target

Gunakan ini saat Anda tahu jawaban yang diinginkan tetapi tidak tahu angka yang menghasilkannya. Misalnya, sel pembayaran berisi rumus yang memakai suku bunga, dan Anda ingin pembayarannya 500. Pencarian Target mencoba angka di sel suku bunga sampai pembayarannya 500.

1. Pilih **Pencarian Target** pada tab **Data**.
2. Pada **Sel dengan rumus**, ketik sel yang berisi rumus, misalnya B3. Awalnya adalah sel yang Anda pilih.
3. Pada **Nilai yang diinginkan**, ketik jawaban yang ingin dihasilkan rumus.
4. Pada **Sel yang diubah**, ketik sel yang boleh diubah Pencarian Target, misalnya B1. Sel itu harus berisi angka, bukan rumus.
5. Tekan **OK**.

Jika Pencarian Target menemukan angka, angka itu tetap berada di sel yang diubah, dan bilah status menyebutkan angkanya. Jika tidak menemukan, tidak ada yang berubah dan Anda diberi tahu. Cobalah angka awal yang berbeda di sel yang diubah, dan periksa apakah rumus memang memakai sel itu. Pencarian Target adalah satu langkah yang dapat Anda urungkan.

## Pengelola Skenario

Skenario adalah kumpulan nilai bernama untuk beberapa sel. Gunakan skenario untuk mencoba "apa jika" pada satu lembar. Misalnya, simpan skenario "Penjualan rendah" dan "Penjualan tinggi" untuk sel masukan yang sama, lalu tampilkan yang ingin Anda lihat.

1. Pilih **Pengelola Skenario** pada tab **Data**.
2. Tekan **Tambah**. Ketik nama, misalnya Penjualan tinggi. Pada **Sel yang diubah**, ketik sel-sel yang diatur skenario, misalnya B1:B3 atau D5. Sebuah skenario dapat mengubah hingga 32 sel. Sel yang Anda pilih sudah diisikan untuk Anda. Setiap sel mulai dengan nilai yang dimilikinya sekarang. Ketik nilai yang harus digunakan skenario ini di tabel, lalu tekan **OK**.
3. Pilih skenario di daftar dan tekan **Tampilkan** untuk memasukkan nilainya ke sel-sel. Mengklik dua kali nama juga melakukan hal yang sama. Tekan **Edit** untuk mengubah namanya, komentarnya, atau nilainya. Tekan **Hapus** untuk menghapusnya.

Tampilkan, Tambah, Edit, dan Hapus masing-masing adalah satu langkah yang dapat Anda urungkan.

**Ringkasan** menempatkan semua skenario berdampingan pada lembar baru bernama Ringkasan Skenario. Ringkasan meminta sel hasil, yaitu sel-sel yang ingin Anda bandingkan, misalnya total di B10. Untuk setiap skenario, ringkasan menampilkan nilai sel-sel yang berubah dan hasil sel-sel hasil, dihitung dengan nilai skenario tersebut. Kolom bernama Nilai Saat Ini menampilkan keadaan sel saat Anda membuat ringkasan. Sel Anda sendiri dibiarkan seperti semula.

Skenario disimpan di dalam buku kerja. Buku kerja yang dibuat program lain tetap menyimpan skenarionya, dan Anda dapat melihatnya di sini. Salinan yang disimpan sebagai berkas .xls versi lama atau sebagai .ods tidak menyimpannya, dan penyimpanan akan memberi tahu Anda.

## Subtotal

Gunakan ini untuk menempatkan baris total di bawah setiap kelompok baris yang memiliki isi sama pada satu kolom, dan total keseluruhan di bagian bawah. Daftar memerlukan baris header, dan sebaiknya diurutkan berdasarkan kolom yang dikelompokkan, agar isi yang sama berdampingan.

1. Pilih sel di dalam daftar.
2. Pilih **Subtotal** di grup **Garis Besar** pada tab **Data**.
3. Pada **Pada setiap perubahan di**, pilih kolom yang mengelompokkan baris, misalnya Wilayah.
4. Pada **Gunakan fungsi**, pilih yang akan dihitung: **Jumlah**, **Hitung**, **Rata-rata**, **Maks**, **Min**, dan lainnya.
5. Pada **Tambahkan subtotal ke**, centang setiap kolom yang akan dijumlahkan.
6. Biarkan **Ganti subtotal saat ini** tercentang untuk menggantikan subtotal yang sudah ada.
7. **Ringkasan di bawah data** mengikuti pengaturan garis besar lembar. Biarkan tercentang untuk menempatkan setiap baris total di bawah kelompoknya, atau hapus centangnya untuk menempatkannya di atas kelompok, dengan total keseluruhan di bagian atas. Tekan **OK**.

Setiap baris total bertuliskan "Total Timur" (atau isi yang diwakilinya) dan berisi rumus SUBTOTAL, sehingga melewati baris total lainnya. Baris dalam setiap kelompok dikelompokkan, sehingga Anda dapat memakai tombol 1, 2, dan 3 di samping baris untuk hanya menampilkan total. Untuk menghapus total, buka **Subtotal** lagi dan tekan **Hapus Semua**. Jika total dipindahkan ke sisi lain lembar yang sudah memiliki kelompoknya sendiri, bilah status memberi tahu bahwa kelompok itu sekarang memiliki baris ringkasan di sisi tersebut, dan Hapus Semua mengembalikan sisi seperti sebelum subtotal pertama, kecuali jika Anda mengubahnya sendiri sejak itu. Jika total berada di atas, tombol garis besar berada di baris total, sehingga tombol plus atau minus di samping "Total Timur" menampilkan atau menyembunyikan baris Timur di bawahnya. Jika Anda mematikan **Ganti subtotal saat ini**, subtotal baru harus berada di sisi yang sama dengan yang sudah ada. Jika tidak, tidak ada yang diubah, dan sebuah pesan memberi tahu Anda. Menambah atau menghapus subtotal adalah satu langkah yang dapat Anda urungkan.

## Filter Lanjutan

Tombol Filter memilih baris berdasarkan satu kolom sekaligus. **Lanjutan** (di grup **Urutkan & Filter**) memungkinkan Anda menulis kondisi di lembar, sehingga dapat sepanjang yang Anda perlukan.

1. Di sebelah daftar, salin header kolom yang ingin diuji ke sebuah baris sel kosong.
2. Di bawah setiap header, tulis kondisi. Kondisi di **baris yang sama** harus semuanya benar (ini "dan"). Kondisi di **baris berbeda** adalah alternatif: sebuah baris daftar cukup memenuhi salah satu baris tersebut (ini "atau").
3. Pilih **Lanjutan**. Pastikan **Rentang daftar** adalah daftar beserta baris headernya, dan ketik sel-sel header dan kondisi Anda pada **Rentang kondisi**.
4. Pilih **Sembunyikan baris lain, dalam daftar**, atau **Salin baris ke tempat lain** dan ketik sel pertama tempat tujuan, misalnya H1. Centang **Abaikan baris yang menduplikasi baris sebelumnya** untuk menyalin hanya satu dari setiap baris.
5. Tekan **OK**.

Cara menulis kondisi:

- Sebuah kata, seperti **An**, memilih teks yang diawali dengannya. Huruf besar dan kecil dianggap sama. **?** mewakili satu karakter apa pun dan ***** mewakili rangkaian karakter apa pun.
- Sebuah angka memilih sel yang sama dengannya.
- **=Ann** memilih teks yang persis Ann. **=** saja memilih sel kosong.
- **>**, **>=**, **<**, **<=**, dan **<>** (tidak sama) sebelum angka atau kata membandingkan dengannya, seperti **>25**. **<>** saja memilih sel yang tidak kosong.

Baris kondisi yang kosong memilih semua baris. Untuk menampilkan kembali baris yang disembunyikan, pilih **Hapus**. Salinan dibuat seketika dan tidak berubah ketika daftar berubah. Filter Lanjutan adalah satu langkah yang dapat Anda urungkan.

## Validasi Data

Gunakan ini untuk menentukan apa yang boleh diketik di sebagian sel, sehingga entri yang salah dihentikan atau dipertanyakan.

1. Pilih sel-selnya.
2. Pilih **Validasi Data** pada grup **Alat Data** di tab **Data**.
3. Pada tab **Pengaturan**, pilih apa yang diizinkan (**Izinkan**): **Nilai apa pun** (tanpa aturan), **Bilangan bulat**, **Desimal**, **Daftar**, **Tanggal**, **Waktu**, **Panjang teks**, atau **Kustom**.
4. Untuk angka, tanggal, waktu, atau panjang teks, pilih **Data** (**di antara**, **tidak di antara**, **sama dengan**, dan seterusnya) dan ketik batasnya. Batas dapat berupa nilai atau rumus yang diawali =.
5. Untuk **Daftar**, ketik pilihan dengan koma di antaranya, seperti Merah,Hijau,Biru, atau ketik rentang sel setelah =, seperti =$A$1:$A$5. Sel kemudian menampilkan panah dengan pilihannya. Matikan **Tarik-turun dalam sel** untuk menyembunyikan panah.
6. Untuk **Kustom**, ketik rumus yang diawali =. Entri diizinkan jika rumus itu benar.
7. **Abaikan kosong** membiarkan sel kosong lolos.

Pada tab **Pesan Masukan**, centang kotaknya dan tulis judul serta pesan. Keduanya muncul di samping sel setiap kali sel itu dipilih.

Pada tab **Peringatan Galat**, pilih apa yang terjadi pada entri yang tidak diizinkan. **Berhenti** menolaknya. **Peringatan** menanyakan apakah akan tetap disimpan. **Informasi** memberi tahu orang tersebut dan tetap menyimpannya. Tulis judul dan pesan untuk peringatan.

**Lingkari Data Tidak Valid** (di samping **Validasi Data**) menempatkan lingkaran merah di sekitar setiap sel di lembar yang nilainya tidak diizinkan oleh aturannya, misalnya angka yang sudah ada sebelum aturan dibuat, atau hasil rumus. Sebuah pesan memberi tahu Anda jika semua sel sudah benar. Sel yang Anda perbaiki kehilangan lingkarannya. **Hapus Lingkaran Validasi** menghilangkan semua lingkaran.

**Hapus Semua** menghapus aturan dari sel-sel yang dipilih. Aturan baru menggantikan aturan apa pun yang dimiliki sel-sel yang dipilih; sel lain tetap menyimpan aturannya. Mengubah aturan adalah satu langkah yang dapat Anda urungkan, dan aturannya disimpan di dalam berkas.

## Konsolidasi

Gunakan ini untuk menggabungkan rentang yang serupa, seperti tabel yang sama dari beberapa lembar, menjadi satu tabel.

1. Pilih **Konsolidasi** pada grup **Alat Data** di tab **Data**.
2. Pilih **Fungsi** untuk digabungkan, seperti **Jumlah** atau **Rata-rata**.
3. Ketik rentang di kotak dan tekan **Tambah**. Gunakan **Sheet2!A1:C10** untuk rentang di lembar lain. Tambahkan setiap rentang yang ingin digabungkan. Pilih rentang di daftar dan tekan **Hapus** untuk mengeluarkannya.
4. Jika rentang memiliki nama di baris pertamanya, centang **Baris atas berisi nama kolom**. Jika memiliki nama di kolom pertamanya, centang **Kolom kiri berisi nama baris**.
5. Pada **Letakkan hasil di**, ketik sel pertama untuk hasilnya.
6. Centang **Buat tautan ke data sumber** jika setiap hasil sebaiknya berupa rumus yang membaca sel sumbernya, sehingga berubah ketika sel sumber berubah. Tanpa centang ini, hasilnya berupa angka biasa.
7. Tekan **OK**.

Jika tidak ada nama yang dicentang, sel di posisi yang sama pada setiap rentang digabungkan (sel pertama dari setiap rentang, lalu sel kedua, dan seterusnya). Jika nama dicentang, sel dengan nama yang sama digabungkan, di mana pun letaknya dalam setiap rentang, dan nama yang hanya dimiliki sebagian rentang tetap mendapat baris atau kolom. Konsolidasi adalah satu langkah yang dapat Anda urungkan.

## Lembar Peramalan

Lembar Peramalan membuat lembar baru dengan tabel dan bagan nilai masa depan, dihitung dari garis waktu dan sederet nilai. Lembar ini menemukan tren dan musim berulang dari nilai-nilai tersebut, lalu menambahkan pita tempat nilai masa depan kemungkinan besar berada.

1. Pilih garis waktu dan nilainya, dua kolom berdampingan (garis waktu di sebelah kiri). Garis waktu berupa tanggal atau angka yang berjarak sama, misalnya setiap bulan atau setiap 5 satuan. Baris nama di baris pertama tidak diikutsertakan.
2. Pilih **Lembar Peramalan** pada grup **Peramalan** di tab **Data**.
3. Gambar menampilkan peramalan dan berubah saat Anda mengubah pilihan. Pilih **Bagan garis** atau **Bagan kolom**.
4. Atur pilihannya:
   - **Rentang garis waktu** dan **Rentang nilai** adalah sel yang dibaca. Tulis sel lain di sini jika pilihan awal salah.
   - **Awal peramalan** dikosongkan untuk mulai setelah titik terakhir. Tanggal atau angka sebelum titik terakhir memulai peramalan di sana dan hanya memakai titik-titik sebelumnya, sehingga Anda dapat membandingkan peramalan dengan yang sebenarnya terjadi.
   - **Akhir peramalan** adalah waktu terakhir yang diramalkan. Paling banyak 10.000 titik diramalkan.
   - **Interval kepercayaan** adalah seberapa yakin pita tersebut, mulai dari 95%.
   - **Musiman** ditemukan dengan memeriksa nilainya, atau Anda dapat mengatur panjang musim dalam jumlah titik, atau memilih tidak ada. Nilai harus memuat dua musim penuh.
   - **Isi titik yang hilang dengan** menentukan apa yang diterima waktu yang tidak memiliki nilai: garis lurus di antara tetangganya, atau nol.
   - **Gabungkan duplikat dengan** menentukan cara nilai pada waktu yang sama digabungkan: Rata-rata, Hitung, CountA, Maks, Median, Min, atau Jumlah.
   - **Sertakan statistik peramalan** menambahkan tabel Alpha, Beta, Gamma, MASE, SMAPE, MAE, dan RMSE, yang menunjukkan seberapa baik peramalan cocok dengan nilainya.
5. Jika ada yang salah, dialog menjelaskan apa dengan kata-kata biasa (langkah yang tidak sama, titik yang terlalu sedikit, teks pada nilai), dan **Buat** menunggu.
6. Tekan **Buat**.

Lembar baru ditempatkan sebelum lembar tempat Anda berada. Tabelnya memiliki kolom Garis Waktu, Nilai, Peramalan, Batas Kepercayaan Bawah, dan Batas Kepercayaan Atas. Kolom Peramalan dan batasnya berupa rumus yang memakai `FORECAST.ETS` dan `FORECAST.ETS.CONFINT` pada kolom Garis Waktu dan Nilai milik tabel itu sendiri, sehingga dihitung ulang saat Anda mengubah nilai. Bagan menampilkan nilai, peramalan, dan pita. Lembar Peramalan adalah satu langkah yang dapat Anda urungkan.

Angkanya dapat berbeda beberapa persen dari program lembar kerja lain, yang memakai caranya sendiri untuk menyesuaikan pemulusan, dan peramalan yang sudah dimiliki sebuah berkas mempertahankan nilai yang disimpan berkas sampai data yang dibacanya diubah.

Berkas dengan lebih dari 1.000.000 titik tidak digunakan.
