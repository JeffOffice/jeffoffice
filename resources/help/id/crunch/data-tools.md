# Alat data

<!-- keywords: peramalan, lembar peramalan, prediksi, nilai masa depan, interval kepercayaan, musiman, tren, pemulusan, formulir, form data, entri data, rekaman, rekaman baru, temukan berikutnya, cari sebelumnya, kriteria, pengelola skenario, skenario, analisis what-if, apa jika, ringkasan skenario, data, tab data, teks ke kolom, pisahkan, pemisah, koma, tab, lebar tetap, hapus duplikat, goal seek, pencarian target, subtotal, total, filter lanjutan, kondisi, validasi data, lingkari data tidak valid, lingkaran merah, hapus lingkaran validasi, konsolidasi, gabungkan rentang, izinkan, daftar, daftar turun, pesan masukan, peringatan galat, baris berulang, unik, file teks, csv, dari teks, kolom, pembatas, tanda kutip, edit tautan, perbarui nilai, ubah sumber, tautan, eksternal, sumber, putus tautan, periksa status, buka sumber -->

Tab **Data** berisi alat yang bekerja pada daftar nilai: mengambil teks dari berkas, mengurutkan daftar, memecah teks menjadi kolom, dan menghapus baris yang berulang.

## Dari Teks/CSV

**Dari Teks/CSV** membuka berkas teks (.csv, .tsv, atau .txt). Perintah ini sama dengan **Buka File Teks** pada tab Berkas. JeffCrunch menanyakan cara berkas dipisah menjadi kolom dan isi setiap kolom, lalu menampilkannya sebagai buku kerja baru. Jendela yang sama muncul saat Anda membuka berkas teks atau menggunakan **Tempel Impor Teks**.

Jendela menebak isi setiap kolom dari 200 baris pertama berkas dan menampilkan tebakannya di kotak di atas kolom. Ubah kolom mana pun sebelum Anda membuka berkas. Jenis yang Anda ubah tidak akan diganti oleh tebakan berikutnya, meskipun Anda kemudian mengubah pemisahnya. Tebakan hanya melakukan tiga hal pada kolom: membiarkan kolom **Seperti yang diketik**, yaitu cara berkas dibaca jika tidak ada yang ditebak; menjadikan kolom **Teks** untuk melindunginya; atau menjadikan kolom tanggal dalam satu urutan yang dibuktikan oleh nilainya. Aturannya sebagai berikut:

- Kolom tetap **Seperti yang diketik** jika Seperti yang diketik sudah membaca nilainya dengan benar: angka, benar dan salah, waktu, tanggal yang ditulis dengan nama bulan, angka bertanda seperti -5 dan +3, kata, dan nomor versi seperti 1.13.2. Mengubahnya hanya akan membuatnya lebih buruk.
- Kolom adalah **tanggal** hanya jika setiap nilainya memiliki tahun empat digit (atau merupakan tanggal lengkap seperti 2024-05-13) dan terbaca sebagai tanggal dalam satu urutan saja (bulan, hari, tahun; hari, bulan, tahun; atau tahun, bulan, hari). Tanggalnya ditampilkan seperti tanggal yang Anda ketik. Jika lebih dari satu urutan cocok untuk semua nilai, seperti 05/06/2024, kolom tetap berupa **Teks**, jendela mencantumkannya, dan Anda memilih urutannya dari kotaknya.
- Nilai dengan tiga angka dan tanpa tahun empat digit, seperti 1.13.2 atau 13.05.24, tidak pernah dijadikan tanggal oleh tebakan. Jika Seperti yang diketik akan menyimpannya sebagai teks, kolom tetap Seperti yang diketik; jika Seperti yang diketik akan menjadikannya tanggal, kolom menjadi **Teks**. Dalam kedua kasus, jendela mencantumkan kolom yang mungkin berupa tanggal dengan tahun dua digit, sehingga Anda dapat memilih urutannya.
- Kolom adalah **Teks** jika sebuah nilai memiliki nol di depan lebih banyak digit atau memiliki lebih dari 15 digit, jika tanda plus muncul sebelum tujuh digit atau lebih (nomor telepon), atau jika eksponen seperti 1E5 berada di samping nilai lain.
- Nilai yang diawali tanda sama dengan diserahkan ke kotak **Baca rumus**. Jika kotak dicentang, kolom tetap Seperti yang diketik agar nilai dibaca sebagai rumus. Jika tidak dicentang, kolom menjadi **Teks**.
- Centang **Baris pertama berisi nama kolom** dan baris pertama tidak digunakan untuk tebakan. Jendela mencentangnya jika baris pertama berupa teks di atas angka atau tanggal.
- Kolom setelah 100 kolom pertama dimasukkan sebagai teks.

Hanya 200 baris pertama yang diperiksa, jadi nilai yang lebih jauh ke bawah dapat mengejutkan. Pada kolom tanggal, nilai di bawah yang bukan tanggal dalam urutan yang dipilih dimasukkan sebagai teks, tidak pernah sebagai tanggal yang salah. Pada kolom Teks, setiap nilai dimasukkan persis seperti yang tertulis. Pada kolom Seperti yang diketik, nilai di bawah dibaca seperti Seperti yang diketik membacanya di tempat lain.

**Tempel Impor Teks** memasukkan teks seolah-olah Anda mengetiknya, dengan tanda desimal dan tanda ribuan Anda sendiri, sehingga jendelanya tidak memiliki kotak untuk tanda-tanda itu, dan tebakan membaca teks dengan cara yang sama seperti saat ditempel. Jendela untuk berkas memilikinya.

## Dari Berkas

**Dari Berkas** pada grup **Dapatkan Data** memuat baris dari berkas JSON, berkas XML, atau buku kerja lain sebagai tabel. Hanya berkas di komputer ini yang dapat dimuat. Alamat web atau berkas di komputer lain ditolak.

1. Klik **Dari Berkas**, lalu **Telusuri** dan pilih berkasnya. Baris pertama langsung ditampilkan, beserta jenis yang ditemukan JeffCrunch untuk setiap kolom dari baris-baris pertama itu: angka, tanggal, benar atau salah, atau teks. Seluruh berkas diperiksa saat dimuat, sehingga sebuah kolom dapat berakhir sebagai teks. Tidak ada yang berubah di lembar sampai Anda mengklik **Muat**.
2. Jika berkas berisi lebih dari satu daftar, pilih daftar yang akan dimuat. Dalam berkas JSON, itu adalah daftar item dengan nilai bernama, seperti `$.items`. Dalam berkas XML, itu adalah item yang berulang, seperti `/feed/entry`. Dalam buku kerja, itu adalah lembar, tabel, atau rentang bernama.
3. Item JSON di dalam item menjadi kolom bernama `luar.dalam`, hingga empat tingkat. Daftar nilai sederhana digabungkan menjadi satu sel (10.000 nilai pertama), atau dibagi ke beberapa kolom (16 pertama), sesuai pilihan Anda. Dalam XML, atribut dan item anak menjadi kolom. Dua nilai yang berbeda tidak pernah berbagi kolom: jika dua nilai akan mendapat nama yang sama, nilai kedua diberi angka tambahan atau, dalam XML, awalannya, dan catatan menyebutkannya. Nama yang berulang di dalam satu item JSON menyimpan nilai terakhirnya, dan catatan menyebutkannya. Angka yang terlalu besar atau terlalu kecil untuk sel disimpan sebagai teks, seperti yang tertulis, dan karakter yang tidak dapat dibaca ditampilkan sebagai tanda pengganti; keduanya dicatat.
4. Centang **Muat setiap kolom sebagai teks** untuk menyimpan setiap nilai seperti yang tertulis. Kolom angka dengan nol di depan, seperti 007, selalu disimpan sebagai teks.
5. Ketik sel tempat tabel akan ditempatkan, lalu klik **Muat**. Jika tabel akan menutupi sel yang berisi sesuatu, JeffCrunch bertanya sebelum menggantinya. Jika tidak ada ruang, atau lembar dilindungi, Anda diberi tahu dan tidak ada yang berubah.

Tabel adalah satu langkah **Urungkan**. Tabel mengingat berkas dan pilihan Anda. Untuk membaca berkas lagi, klik sel dalam tabel lalu klik **Segarkan** pada tab Data. **Segarkan Semua** adalah tombol besar di sebelahnya: ia membaca setiap tabel yang dibuat oleh Dapatkan Data, lalu menyegarkan setiap tabel pivot, semuanya sebagai satu langkah Urungkan. Tabel bertambah atau berkurang mengikuti baris berkas. Kolom yang Anda tambahkan di sebelah tabel tetap ada: rumus yang Anda isi ke bawah akan diisikan ke baris baru, dan baris yang sudah tidak ada di berkas juga dihapus darinya. Jika berkas hilang atau tidak dapat dibaca, Anda diberi tahu dan tidak ada yang berubah. Jika kolom berkas berubah, Anda diberi tahu kolom mana yang hilang atau baru, dan tidak ada yang berubah. Buat tabel lagi dengan Dapatkan Data, atau kembalikan kolom ke berkas.

Tautan ke berkas disimpan di tabel, dalam buku kerja `.xlsx` yang tersimpan, di bagian yang diabaikan program lain. Tautan memuat jalur lengkap berkas di komputer ini, sehingga siapa pun yang menerima buku kerja dapat membaca jalur itu. Untuk menghapusnya sebelum Anda membagikan buku kerja, gunakan **Periksa**, lalu **Tautan ke file data**, lalu **Hapus**. Salinan yang disimpan sebagai jenis berkas lain tidak menyimpannya, dan **Periksa Kompatibilitas** akan menyebutkannya. **Periksa** mencantumkan tautan di bawah **Tautan ke file data** dan dapat menghapusnya. Tabel dan selnya tetap ada.

Berkas dibaca dengan batas: berkas hingga 64 MB, 200.000 baris, 256 kolom, dan 32.767 karakter dalam satu sel. XML yang memiliki deklarasi tipe dokumen atau entitas ditolak. Apa pun yang terpotong oleh batas akan diberitahukan.

## Kueri & Koneksi

**Kueri & Koneksi** pada grup **Dapatkan Data** mencantumkan setiap tabel yang dibuat oleh Dapatkan Data. Setiap baris menampilkan nama kueri, berkas yang dibacanya, kapan terakhir dijalankan, jumlah baris yang dihasilkan, dan apakah kueri dapat dijalankan. Pilih baris lalu klik **Segarkan** untuk membaca ulang berkasnya, atau klik **Segarkan Semua** untuk setiap kueri yang dapat dijalankan. Kueri dapat memuat langkah, seperti memilih kolom, menyaring baris, mengurutkan, atau mengubah kolom menjadi angka atau tanggal. Segarkan menjalankannya lagi pada berkas seperti keadaannya sekarang. Jika sebuah langkah tidak dapat dijalankan, Anda diberi tahu langkah mana dan alasannya, dan tabel tetap menyimpan datanya yang lama. Kueri yang disimpan oleh versi program yang lebih baru tercantum, tidak dapat dijalankan, dan disimpan persis seperti aslinya. Kueri yang tidak dapat dibaca juga tercantum, dan itu dinyatakan.

Pilih baris lalu klik **Edit** (atau klik sel dalam tabel dan gunakan **Edit Kueri** pada **Alat Tabel**) untuk melihat dan mengubah langkahnya. Jendela mencantumkan langkah secara berurutan dan menampilkan 1.000 baris pertama berkas setelah langkah yang Anda pilih. Klik judul kolom, atau tekan tombol Menu pada sel, untuk menambah langkah untuk kolom itu: hapus, pilih kolom, ganti nama, saring baris, urutkan, atau ubah jenisnya. **Ganti Nama Langkah**, **Edit Pengaturan Langkah**, **Hapus Langkah**, **Pindah ke Atas**, dan **Pindah ke Bawah** mengubah daftar; langkah yang tidak dapat dijalankan menjelaskan alasannya di bawahnya, dan langkah-langkah sesudahnya diredupkan; baris yang ditampilkan adalah baris setelah langkah terakhir yang berhasil dijalankan. **Tutup & Muat** membaca ulang berkas melalui langkah-langkah itu dan memasukkan baris ke tabel sebagai satu langkah **Urungkan**; **Batal** tidak mengubah apa pun. Jendela meminta konfirmasi sebelum membaca berkas dari buku kerja yang dibuka, seperti yang dilakukan **Segarkan**.

Rumus, bagan, atau rentang lain di sebelah atau di bawah tabel kueri membaca sel di tempatnya, bukan baris yang pertama kali dilihat. Jadi setelah sebuah langkah atau **Segarkan** mengubah jumlah baris atau baris yang mana, rumus itu membaca apa pun yang ada di sel-sel tersebut saat itu.

Saat Anda membuka buku kerja yang dibuat orang lain, kuerinya tidak dibaca sampai Anda menyetujuinya. Saat pertama kali Anda mengklik **Segarkan** atau **Segarkan Semua** untuk kueri dari buku kerja yang dibuka, sebuah kotak menampilkan jalur lengkap berkas yang diminta buku kerja untuk dibaca. Klik **Baca Berkas** hanya jika Anda mempercayai asal buku kerja itu. **Jangan Baca** membiarkan semuanya seperti semula. Setelah Anda mengklik **Baca Berkas**, jendela tidak lagi menanyakan berkas yang sama sampai Anda menutupnya. Jawaban itu tidak pernah disimpan di dalam buku kerja. Jika Anda memilih **Perbarui** di **Opsi > Keamanan**, JeffCrunch juga mengingat pasangan (buku kerja ini dan berkas itu) dalam pengaturan Anda sendiri, dan **Lupakan Semua** di sana menghapusnya. Kueri yang Anda buat sendiri dengan **Dari Berkas** dibaca tanpa bertanya.

**Ubah Jenis** mengubah kolom menjadi teks, angka, atau tanggal. Angka dapat memiliki tanda desimal dan tanda pengelompokan, seperti 1.234,5 atau 1,234.5. Tanda pengelompokan hanya dihitung di antara kelompok tiga digit, sehingga 12,34 tidak dibaca sebagai 1234. Tanggal dibaca dalam urutan yang Anda pilih, dengan empat digit untuk tahun. Tahun dua digit, angka negatif dalam tanda kurung seperti (5), dan persen seperti 5% tidak dibaca. Langkah berhenti, menyebutkan nilai dan barisnya, dan tabel tetap menyimpan datanya yang lama. Filter dan urutan menempatkan angka terlebih dahulu, lalu tanggal yang ditulis tahun-bulan-hari, lalu teks, dan sel kosong di akhir. Filter yang membandingkan angka dengan teks atau tanggal tidak menyisakan apa pun.

## Edit Tautan

Jika buku kerja memiliki rumus yang membaca buku kerja lain (seperti ='[Harga.xlsx]Sheet1'!A1), **Edit Tautan** pada grup **Dapatkan Data** mencantumkan buku kerja lain tersebut, yang disebut sumber. Setiap baris menampilkan lokasi sumbernya dan statusnya. Sampai buku kerja dibuka lagi bersama sumbernya, buku kerja menampilkan angka yang disimpan berkasnya dari sumber tersebut.

- **Periksa Status** mencari setiap sumber di komputer ini dan menyatakan **Ditemukan**, atau menyatakan bahwa sumber tidak ditemukan. Sumber di web tidak diambil, sehingga statusnya menyatakan belum diperiksa.
- **Perbarui Nilai** membaca sumber yang dipilih dari komputer ini dan memberi setiap sel yang hanya merupakan referensi ke salah satu selnya nilai yang dimiliki sel itu sekarang. Sel yang melakukan sesuatu dengan nilainya, seperti `=[1]Harga!A1*2`, tetap menyimpan angka yang disimpan berkasnya, dan pesan di bawah daftar menyebutkan berapa sel yang diperbarui dan berapa yang tidak. Perbarui Nilai adalah satu langkah, sehingga **Urungkan** mengembalikan nilai lama. Nilai baru juga ditulis ke bagian tautan itu sendiri di berkas saat Anda menyimpan, sehingga buku kerja menampilkannya saat dibuka lagi, meskipun sumbernya tidak ada.
- **Ubah Sumber** memungkinkan Anda memilih berkas lain untuk tautan yang dipilih, misalnya ketika buku kerja dipindahkan. Rumusnya tetap seperti semula. Lokasi baru ditulis ke berkas saat Anda menyimpan, dan **Urungkan** membatalkan perubahan itu.
- **Buka Sumber** membuka sumber yang dipilih di jendela baru, jika sumber itu dapat ditemukan.
- **Putus Tautan** mengubah setiap sel yang membaca sumber yang dipilih menjadi nilai yang ditampilkannya sekarang, dan nama yang mewakili suatu tempat di dalamnya menjadi **#REF!**. JeffCrunch bertanya terlebih dahulu. Putus Tautan adalah satu langkah, sehingga **Urungkan** mengembalikan rumus, nama, dan tautan, sampai Anda menyimpan buku kerja. Jika tidak ada tautan yang tersisa, berkas disimpan tanpa bagian yang memuatnya.

## Formulir

**Formulir** (pada grup **Alat Data**, dan di kotak pencarian) menampilkan satu baris daftar pada satu waktu, sebagai formulir kecil. Daftar adalah tabel, atau blok sel dengan baris nama di atas dan baris data di bawah setiap nama. Klik sel mana pun dalam daftar terlebih dahulu.

- Setiap kotak adalah satu kolom, diberi label dengan nama di baris teratas. Ketik di kotak untuk mengubah nilai. Kotak yang diredupkan berisi rumus: formulir menampilkan hasilnya, dan Anda mengubah rumusnya di lembar.
- **Temukan Berikutnya** dan **Cari Sebelumnya** pindah ke baris berikutnya dan sebelumnya. Berpindah ke baris lain, atau menekan **Enter**, menulis apa yang Anda ketik di baris ini.
- **Baru** menampilkan formulir kosong. Isi, lalu tekan **Baru** lagi, **Temukan Berikutnya**, atau **Tutup**. Baris ditambahkan di bawah baris terakhir daftar. Tabel bertambah satu baris. Jika sel di bawah daftar tidak kosong, formulir memberi tahu Anda dan tidak menambahkan apa pun.
- **Hapus** menghapus baris yang sedang Anda lihat, setelah bertanya kepada Anda. Baris di bawahnya naik. Tabel selalu menyimpan setidaknya satu baris data. Baris yang disembunyikan, atau yang disembunyikan filter, tidak ditampilkan di formulir, tidak dihitung, dan tidak pernah dihapus olehnya. Jika daftar terlalu panjang untuk ditelusuri seluruhnya, formulir menyatakan bahwa ia hanya menampilkan baris-baris pertama.
- **Pulihkan** mengembalikan apa yang Anda ketik di baris ini, sebelum Anda meninggalkannya.
- **Kriteria** memungkinkan Anda mencari baris. Ketik kondisi di satu atau beberapa kotak, lalu tekan **Temukan Berikutnya** atau **Cari Sebelumnya**. Kondisi berupa nilai, seperti **Ann** (teks cocok dengan awal kata, dan **?** serta ***** mewakili huruf), atau nilai setelah tanda: **>100**, **<=5**, **<>0**, **=Oslo**. Sebuah baris harus memenuhi setiap kondisi yang Anda ketik. Tekan **Formulir** untuk kembali, atau **Hapus** untuk memulai lagi. Selama kriteria diatur, **Temukan Berikutnya** dan **Cari Sebelumnya** melewati baris yang tidak memenuhinya.
- **Tutup** menulis baris dan menutup formulir.

Setiap baris yang Anda ubah, tambahkan, atau hapus adalah satu langkah, sehingga **Urungkan** di lembar membatalkannya sekaligus.

## Urutkan dan filter

Grup **Urutkan & Filter** memiliki perintah yang sama dengan menu **Urutkan dan Pilih Baris** pada tab Beranda. Lihat [Urutkan dan filter](sort-filter).

## Teks ke Kolom

Gunakan ini ketika satu kolom berisi beberapa potongan teks yang ingin Anda pisahkan ke kolom terpisah, seperti "Smith, Ann, 31".

1. Pilih sel dari **satu** kolom.
2. Pilih **Teks ke Kolom** pada tab **Data**.
3. Pilih cara memisahkan teks:
   - **Pisahkan pada pemisah**: centang tanda yang berada di antara potongan: **Tab**, **Titik koma**, **Koma**, **Spasi**, atau **Lainnya**, tempat Anda mengetik tanda sendiri. **Perlakukan pemisah berurutan sebagai satu** mencegah dua koma berturut-turut membuat potongan kosong. **Teks dalam tanda kutip** menamai tanda yang membungkus potongan yang tidak boleh dipisah, seperti "Lee, Bo". Di dalam tanda kutip, dua tanda berturut-turut mewakili satu.
   - **Pisahkan pada posisi tetap**: ketik posisi tempat kolom baru dimulai, dengan menghitung karakter dari 1. Misalnya, 5, 12 memulai kolom baru pada karakter kelima dan kedua belas.
4. Pilih jenis setiap potongan: **Umum** membaca angka dan tanggal seolah-olah Anda mengetiknya, dan **Teks** menyimpan setiap potongan apa adanya, sehingga "007" tetap "007".
   Untuk memperlakukan satu potongan secara berbeda, ketik nomornya di **Bagian** dan pilih cara membacanya: **Sama seperti di atas**, **Seperti yang diketik**, **Teks**, tanggal yang ditulis sebagai **bulan, hari, tahun**, **hari, bulan, tahun**, atau **tahun, bulan, hari**, atau **Abaikan**, yang tidak menempatkan potongan itu di mana pun. Potongan pertama adalah 1. Potongan tanggal dapat memiliki bulan berupa nama (**5 Mar 2024**, **March 5, 2024**) dalam bahasa Inggris atau bahasa Anda, dapat dipisahkan dengan /, -, titik, koma, atau spasi, dan dapat diikuti waktu (**10:30**, **10:30:45**, atau **10:30 PM**). Potongan yang bukan tanggal dalam urutan yang Anda pilih (bulan 13, hari yang tidak ada, tahun yang bukan dua atau empat digit, atau waktu yang tidak masuk akal) disimpan sebagai teks, persis seperti yang diketik; potongan itu tidak pernah dibaca dengan urutan lain.
5. Di **Letakkan bagian-bagian dari**, ketik sel pertama untuk bagian-bagian tersebut. Awalnya itu adalah sel pertama yang Anda pilih.
6. Kotak di bawah pilihan menampilkan baris-baris pertama yang dipecah sesuai pilihan Anda. Tekan **OK**.

Bagian-bagian masuk ke sel di sebelah kanan sel pertama, dan menggantikan isi yang ada di sana. Teks ke Kolom adalah satu langkah yang dapat Anda urungkan.

## Hapus Duplikat

Gunakan ini untuk menyimpan hanya yang pertama dari setiap kelompok baris yang berulang.

1. Pilih sel daftar, atau satu sel di dalamnya. JeffCrunch mengambil seluruh blok data di sekitar satu sel.
2. Pilih **Hapus Duplikat**.
3. Centang **Data saya memiliki baris header** jika baris pertama berisi nama. Baris itu tetap ada, dan tidak dibandingkan.
4. Centang kolom yang harus sama agar dua baris dianggap berulang. Dua baris berulang hanya jika setiap kolom yang dicentang sama. Huruf besar dan kecil dianggap sama, dan rumus dihitung sebagai nilai yang dihasilkannya.
5. Tekan **OK**. Dialog memberi tahu berapa baris yang dihapus dan berapa yang tersisa.

Baris di bawah baris yang dihapus naik di dalam sel yang dipilih, beserta format dan rumusnya. Sel di bawah pilihan tidak bergerak. Baris kosong yang tersisa di bagian bawah pilihan dikosongkan. Hapus Duplikat adalah satu langkah yang dapat Anda urungkan.

## Goal Seek

Gunakan ini ketika Anda tahu jawaban yang diinginkan tetapi tidak tahu angka yang menghasilkannya. Misalnya, sebuah sel pembayaran berisi rumus yang memakai suku bunga, dan Anda ingin pembayarannya 500. Goal Seek mencoba angka di sel suku bunga sampai pembayarannya 500.

1. Pilih **Goal Seek** pada tab **Data**.
2. Di **Sel dengan rumus**, ketik sel yang berisi rumus, misalnya B3. Awalnya itu adalah sel yang Anda pilih.
3. Di **Nilai yang diinginkan**, ketik jawaban yang ingin dihasilkan rumus.
4. Di **Sel yang diubah**, ketik sel yang boleh diubah Goal Seek, misalnya B1. Sel itu harus berisi angka, bukan rumus.
5. Tekan **OK**.

Jika Goal Seek menemukan angka, angka itu tetap berada di sel yang diubah, dan bilah status menyebutkannya. Jika tidak, tidak ada yang berubah dan Anda diberi tahu. Coba angka awal lain di sel yang diubah, dan pastikan rumusnya memang memakai sel itu. Goal Seek adalah satu langkah yang dapat Anda urungkan.

## Pengelola Skenario

Skenario adalah kumpulan nilai bernama untuk beberapa sel. Gunakan skenario untuk mencoba "apa jika" pada satu lembar. Misalnya, simpan skenario "Penjualan rendah" dan "Penjualan tinggi" untuk sel masukan yang sama, lalu tampilkan yang ingin Anda lihat.

1. Pilih **Pengelola Skenario** pada tab **Data**.
2. Tekan **Tambah**. Ketik nama, misalnya Penjualan tinggi. Di **Sel yang diubah**, ketik sel yang diatur skenario, misalnya B1:B3 atau D5. Sebuah skenario dapat mengubah hingga 32 sel. Sel yang Anda pilih sudah terisi untuk Anda. Setiap sel dimulai dengan nilai yang dimilikinya sekarang. Ketik nilai yang harus digunakan skenario ini di tabel, lalu tekan **OK**.
3. Pilih skenario di daftar dan tekan **Tampilkan** untuk memasukkan nilainya ke sel. Mengklik dua kali nama juga melakukan hal yang sama. Tekan **Edit** untuk mengubah namanya, komentarnya, atau nilainya. Tekan **Hapus** untuk menghilangkannya.

Tampilkan, Tambah, Edit, dan Hapus masing-masing adalah satu langkah yang dapat Anda urungkan.

**Ringkasan** menempatkan semua skenario berdampingan pada lembar baru bernama Ringkasan Skenario. Ia meminta sel hasil, yaitu sel yang ingin Anda bandingkan, misalnya total di B10. Untuk setiap skenario, ringkasan menampilkan nilai sel yang diubah dan hasil sel hasil, yang dihitung dengan nilai skenario tersebut. Kolom bernama Nilai Saat Ini menampilkan keadaan sel saat Anda membuat ringkasan. Sel Anda sendiri tetap seperti semula.

Skenario disimpan di dalam buku kerja. Buku kerja yang dibuat program lain menyimpan skenarionya, dan Anda melihatnya di sini. Salinan yang disimpan sebagai berkas .xls versi lama atau sebagai .ods tidak menyimpannya, dan penyimpanan akan memberi tahu Anda.

## Subtotal

Gunakan ini untuk menempatkan baris total di bawah setiap kelompok baris yang memiliki entri sama di satu kolom, serta total keseluruhan di bagian bawah. Daftar memerlukan baris header, dan sebaiknya diurutkan menurut kolom yang dikelompokkan, agar entri yang sama berdampingan.

1. Pilih sel dalam daftar.
2. Pilih **Subtotal** pada grup **Garis Besar** tab **Data**.
3. Di **Pada setiap perubahan di**, pilih kolom yang mengelompokkan baris, misalnya Wilayah.
4. Di **Gunakan fungsi**, pilih apa yang akan dihitung: **Jumlah**, **Hitung**, **Rata-rata**, **Maks**, **Min**, dan lainnya.
5. Di **Tambahkan subtotal ke**, centang setiap kolom yang akan dijumlahkan.
6. Biarkan **Ganti subtotal saat ini** tercentang untuk mengganti subtotal yang sudah ada.
7. **Ringkasan di bawah data** mengikuti pengaturan garis besar lembar. Biarkan tercentang untuk menempatkan setiap baris total di bawah kelompoknya, atau hapus centangnya untuk menempatkan setiap baris total di atas kelompoknya, dengan total keseluruhan di bagian atas. Tekan **OK**.

Setiap baris total bertuliskan "Total Wilayah Timur" (atau entri yang menjadi haknya) dan berisi rumus SUBTOTAL, sehingga tidak ikut menghitung baris total lain. Baris dalam setiap kelompok dikelompokkan, sehingga Anda dapat memakai tombol 1, 2, dan 3 di sebelah baris untuk hanya menampilkan total. Untuk menghapus total, buka **Subtotal** lagi lalu tekan **Hapus Semua**. Jika total dipindahkan ke sisi lain lembar yang sudah memiliki kelompok sendiri, bilah status memberi tahu bahwa kelompok tersebut kini memiliki baris ringkasan di sisi itu, dan Hapus Semua mengembalikan sisi itu seperti sebelum subtotal pertama, kecuali jika Anda mengubahnya sendiri sejak itu. Jika total berada di atas, tombol garis besar berada di baris total, sehingga tombol plus atau minus di sebelah "Total Wilayah Timur" menampilkan atau menyembunyikan baris Timur di bawahnya. Jika Anda mematikan **Ganti subtotal saat ini**, subtotal baru harus berada di sisi yang sama dengan yang sudah ada. Jika tidak, tidak ada yang berubah, dan pesan akan menyatakannya. Menambah atau menghapus subtotal adalah satu langkah yang dapat Anda urungkan.

## Filter Lanjutan

Tombol Filter memilih baris berdasarkan satu kolom pada satu waktu. **Lanjutan** (pada grup **Urutkan & Filter**) memungkinkan Anda menulis kondisi di lembar, sehingga dapat sepanjang yang Anda perlukan.

1. Di sebelah daftar, salin header kolom yang ingin Anda uji ke baris sel kosong.
2. Di bawah setiap header, tulis kondisi. Kondisi dalam **baris yang sama** harus semuanya benar (ini adalah "dan"). Kondisi di **baris yang berbeda** adalah alternatif: sebuah baris daftar cukup memenuhi salah satu baris tersebut (ini adalah "atau").
3. Pilih **Lanjutan**. Pastikan **Rentang daftar** adalah daftar dengan baris header-nya, dan ketik sel header serta kondisi Anda di **Rentang kondisi**.
4. Pilih **Sembunyikan baris lain, dalam daftar**, atau **Salin baris ke tempat lain** lalu ketik sel pertama tempat itu, misalnya H1. Centang **Abaikan baris yang menduplikasi baris sebelumnya** untuk menyalin hanya satu dari setiap jenis.
5. Tekan **OK**.

Cara menulis kondisi:

- Sebuah kata, seperti **An**, memilih teks yang diawali dengannya. Huruf besar dan kecil dianggap sama. **?** mewakili satu karakter apa pun dan ***** mewakili rangkaian karakter apa pun.
- Sebuah angka memilih sel yang sama dengannya.
- **=Ann** memilih teks yang persis Ann. **=** saja memilih sel kosong.
- **>**, **>=**, **<**, **<=**, dan **<>** (tidak sama) sebelum angka atau kata membandingkan dengannya, misalnya **>25**. **<>** saja memilih sel yang tidak kosong.

Baris kondisi yang kosong memilih setiap baris. Untuk menampilkan kembali baris yang disembunyikan, pilih **Hapus**. Salinan dibuat seketika dan tidak berubah ketika daftar berubah. Filter Lanjutan adalah satu langkah yang dapat Anda urungkan.

## Validasi Data

Gunakan ini untuk menentukan apa yang boleh diketik di beberapa sel, sehingga entri yang salah dihentikan atau dipertanyakan.

1. Pilih sel-selnya.
2. Pilih **Validasi Data** pada grup **Alat Data** tab **Data**.
3. Pada tab **Pengaturan**, pilih apa yang **Izinkan**: **Nilai apa saja** (tanpa aturan), **Bilangan bulat**, **Desimal**, **Daftar**, **Tanggal**, **Waktu**, **Panjang teks**, atau **Kustom**.
4. Untuk angka, tanggal, waktu, atau panjang teks, pilih **Data** (**di antara**, **tidak di antara**, **sama dengan**, dan lainnya) lalu ketik batasnya. Batas dapat berupa nilai atau rumus yang diawali =.
5. Untuk **Daftar**, ketik pilihannya dengan koma di antaranya, misalnya Merah,Hijau,Biru, atau ketik rentang sel setelah =, misalnya =$A$1:$A$5. Sel kemudian menampilkan panah dengan pilihannya. Matikan **Daftar tarik-turun dalam sel** untuk menyembunyikan panah.
6. Untuk **Kustom**, ketik rumus yang diawali =. Entri diizinkan ketika rumus itu benar.
7. **Abaikan kosong** membiarkan sel kosong lolos.

Pada tab **Pesan Masukan**, centang kotaknya lalu tulis judul dan pesan. Keduanya tampil di sebelah sel setiap kali sel itu dipilih.

Pada tab **Peringatan Galat**, pilih apa yang terjadi pada entri yang tidak diizinkan. **Berhenti** menolaknya. **Peringatan** menanyakan apakah akan tetap disimpan. **Informasi** memberi tahu orang tersebut dan tetap menyimpannya. Tulis judul dan pesan untuk peringatan itu.

**Lingkari Data Tidak Valid** (di sebelah **Validasi Data**) menempatkan lingkaran merah di setiap sel pada lembar yang nilainya tidak diizinkan oleh aturannya, seperti angka yang sudah ada sebelum aturan dibuat, atau hasil rumus. Sebuah pesan memberi tahu Anda jika semua sel sudah benar. Sel yang Anda perbaiki kehilangan lingkarannya. **Hapus Lingkaran Validasi** menghilangkan semua lingkaran.

**Hapus Semua** menghapus aturan dari sel yang dipilih. Aturan baru menggantikan aturan apa pun yang dimiliki sel yang dipilih; sel lain tetap memiliki aturannya. Mengubah aturan adalah satu langkah yang dapat Anda urungkan, dan aturan disimpan dalam berkas.

## Konsolidasi

Gunakan ini untuk menggabungkan rentang yang mirip, seperti tabel yang sama dari beberapa lembar, menjadi satu tabel.

1. Pilih **Konsolidasi** pada grup **Alat Data** tab **Data**.
2. Pilih **Fungsi** untuk digabungkan, seperti **Jumlah** atau **Rata-rata**.
3. Ketik rentang di kotak lalu tekan **Tambah**. Gunakan **Lembar2!A1:C10** untuk rentang di lembar lain. Tambahkan setiap rentang yang ingin digabungkan. Pilih rentang di daftar lalu tekan **Hapus** untuk mengeluarkannya.
4. Jika rentang memiliki nama di baris pertamanya, centang **Baris teratas berisi nama kolom**. Jika memiliki nama di kolom pertamanya, centang **Kolom kiri berisi nama baris**.
5. Di **Letakkan hasil di**, ketik sel pertama untuk hasilnya.
6. Centang **Buat tautan ke data sumber** jika setiap hasil harus berupa rumus yang membaca sel sumbernya, sehingga ikut berubah ketika sel sumber berubah. Tanpa itu, hasilnya berupa angka biasa.
7. Tekan **OK**.

Jika tidak ada nama yang dicentang, sel di tempat yang sama pada setiap rentang digabungkan (sel pertama dari setiap rentang, lalu sel kedua, dan seterusnya). Jika nama dicentang, sel dengan nama yang sama digabungkan, di mana pun letaknya dalam setiap rentang, dan nama yang hanya dimiliki sebagian rentang tetap mendapat baris atau kolom. Konsolidasi adalah satu langkah yang dapat Anda urungkan.

## Lembar Peramalan

Lembar Peramalan membuat lembar baru dengan tabel dan bagan nilai masa depan, dihitung dari garis waktu dan deret nilai. Ia menemukan tren dan musim yang berulang pada nilai, lalu menambahkan pita tempat nilai masa depan kemungkinan besar berada.

1. Pilih garis waktu dan nilainya, dua kolom berdampingan (garis waktu di depan). Garis waktu berupa tanggal atau angka dengan jarak yang sama, misalnya setiap bulan atau setiap 5 satuan. Baris pertama berisi nama dan tidak diikutsertakan.
2. Pilih **Lembar Peramalan** pada grup **Peramalan** tab **Data**.
3. Gambar menampilkan peramalan dan berubah ketika Anda mengubah pilihan. Pilih **Bagan garis** atau **Bagan kolom**.
4. Atur pilihannya:
   - **Rentang garis waktu** dan **Rentang nilai** adalah sel yang dibaca. Tulis sel lain di sini jika pilihan awal salah.
   - **Awal peramalan** dibiarkan kosong untuk mulai setelah titik terakhir. Tanggal atau angka sebelum titik terakhir memulai di sana dan hanya memakai titik-titik sebelumnya, sehingga Anda dapat membandingkan peramalan dengan yang terjadi.
   - **Akhir peramalan** adalah waktu terakhir yang diramalkan. Paling banyak 10.000 titik yang diramalkan.
   - **Interval kepercayaan** adalah seberapa yakin pita itu, mulai dari 95%.
   - **Musiman** ditemukan dengan memeriksa nilai, atau Anda dapat mengatur panjang musim dalam titik, atau memilih tidak ada. Nilai harus memuat dua musim penuh.
   - **Isi titik yang hilang dengan** menentukan apa yang didapat waktu tanpa nilai: garis lurus di antara tetangganya, atau nol.
   - **Gabungkan duplikat dengan** menentukan cara nilai pada waktu yang sama digabungkan: Rata-rata, Hitung, CountA, Maks, Median, Min, atau Jumlah.
   - **Sertakan statistik peramalan** menambahkan tabel Alpha, Beta, Gamma, MASE, SMAPE, MAE, dan RMSE, yang menunjukkan seberapa baik peramalan cocok dengan nilainya.
5. Jika ada yang salah, dialog menjelaskannya dengan kata-kata sederhana (langkah yang tidak sama, terlalu sedikit titik, teks dalam nilai), dan **Buat** menunggu.
6. Tekan **Buat**.

Lembar baru ditempatkan sebelum lembar tempat Anda berada. Tabelnya memiliki kolom Garis Waktu, Nilai, Peramalan, Batas Kepercayaan Bawah, dan Batas Kepercayaan Atas. Peramalan dan batasnya adalah rumus yang memakai `FORECAST.ETS` dan `FORECAST.ETS.CONFINT` pada kolom Garis Waktu dan Nilai milik tabel itu sendiri, sehingga dihitung ulang ketika Anda mengubah nilai. Bagan menampilkan nilai, peramalan, dan pita. Lembar Peramalan adalah satu langkah yang dapat Anda urungkan.

Angkanya dapat berbeda beberapa persen dari program lembar kerja lain, yang memakai cara sendiri untuk menyesuaikan pemulusan, dan peramalan yang sudah ada di berkas tetap menyimpan nilai yang disimpan berkas sampai data yang dibacanya diubah.

Berkas dengan lebih dari 1.000.000 titik tidak digunakan.
