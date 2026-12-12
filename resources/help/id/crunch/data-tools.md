# Alat data

<!-- keywords: prakiraan lembar, prakiraan, nilai masa depan, interval kepercayaan, musiman, tren, pemulusan, formulir, form data, entri data, rekaman, rekaman baru, temukan berikutnya, temukan sebelumnya, kriteria, pengelola skenario, skenario, analisis what-if, apa jika, ringkasan skenario, data, tab data, teks ke kolom, pisah, pemisah, koma, tab, lebar tetap, hapus duplikat, goal seek, pencarian target, subtotal, total, filter lanjutan, kondisi, validasi data, lingkari data tidak valid, lingkaran merah, hapus lingkaran validasi, konsolidasi, gabung rentang, izinkan, daftar, tarik-turun, pesan masukan, peringatan galat, baris berulang, unik, berkas teks, csv, dari teks, kolom, pemisah, tanda kutip, edit tautan, perbarui nilai, ubah sumber, tautan, eksternal, sumber, putus tautan, periksa status, buka sumber -->

Tab **Data** memuat alat yang bekerja pada daftar nilai: mengambil teks dari berkas, mengurutkan daftar, memecah teks menjadi kolom, dan menghapus baris yang berulang.

## Dari Teks/CSV

**Dari Teks/CSV** membuka berkas teks (.csv, .tsv, atau .txt). Perintah ini sama dengan **Buka Berkas Teks** pada tab Berkas. JeffCrunch menanyakan bagaimana berkas dipisah menjadi kolom dan apa isi setiap kolom, lalu menampilkannya sebagai buku kerja baru. Jendela yang sama muncul saat Anda membuka berkas teks atau menggunakan **Tempel Impor Teks**.

Jendela menebak isi setiap kolom dari 200 baris pertama berkas dan menampilkan tebakan itu di kotak di atas kolom. Ubah kolom mana pun sebelum Anda membuka berkas. Jenis yang Anda ubah tidak akan diganti oleh tebakan berikutnya, meskipun Anda kemudian mengubah pemisahnya. Tebakan hanya melakukan tiga hal pada sebuah kolom: membiarkan kolom sebagai **Seperti yang diketik**, yaitu cara berkas dibaca jika tidak ada yang ditebak; membuat kolom menjadi **Teks** agar terlindungi; atau membuat kolom berisi tanggal dengan satu urutan yang dibuktikan oleh nilainya. Aturannya sebagai berikut:

- Kolom tetap **Seperti yang diketik** apabila Seperti yang diketik sudah membaca nilainya dengan benar: angka, benar dan salah, waktu, tanggal yang ditulis dengan nama bulan, angka bertanda seperti -5 dan +3, kata, dan nomor versi seperti 1.13.2. Mengubahnya hanya akan memperburuk keadaan.
- Kolom adalah **tanggal** hanya jika setiap nilainya memiliki tahun empat digit (atau berupa tanggal lengkap seperti 2024-05-13) dan terbaca sebagai tanggal dalam satu urutan saja (bulan, hari, tahun; hari, bulan, tahun; atau tahun, bulan, hari). Tanggalnya ditampilkan seperti tanggal yang Anda ketik. Jika lebih dari satu urutan cocok untuk setiap nilai, seperti 05/06/2024, kolom tetap sebagai **Teks**, jendela mencantumkannya, dan Anda memilih urutannya dari kotaknya.
- Nilai dengan tiga angka dan tanpa tahun empat digit, seperti 1.13.2 atau 13.05.24, tidak pernah dijadikan tanggal oleh tebakan. Jika Seperti yang diketik akan menyimpannya sebagai teks, kolom tetap Seperti yang diketik; jika Seperti yang diketik akan mengubahnya menjadi tanggal, kolom menjadi **Teks**. Dalam kedua kasus, jendela mencantumkan kolom yang mungkin berupa tanggal dengan tahun dua digit, sehingga Anda dapat memilih urutannya.
- Kolom adalah **Teks** jika sebuah nilai diawali angka nol yang diikuti lebih banyak digit atau memiliki lebih dari 15 digit, jika tanda plus mendahului tujuh digit atau lebih (nomor telepon), atau jika eksponen seperti 1E5 berada di antara nilai lain.
- Nilai yang diawali tanda sama dengan diserahkan ke kotak **Baca rumus**. Jika kotak dicentang, kolom tetap Seperti yang diketik agar nilainya dibaca sebagai rumus. Jika tidak dicentang, kolom menjadi **Teks**.
- Centang **Baris pertama berisi nama kolom** dan baris pertama tidak dipakai untuk tebakan. Jendela mencentangnya ketika baris pertama berupa teks di atas angka atau tanggal.
- Kolom setelah 100 kolom pertama dimasukkan sebagai teks.

Hanya 200 baris pertama yang diperiksa, sehingga nilai yang lebih ke bawah bisa mengejutkan. Pada kolom tanggal, nilai yang lebih ke bawah yang bukan tanggal dalam urutan yang dipilih dimasukkan sebagai teks, tidak pernah sebagai tanggal yang salah. Pada kolom Teks, setiap nilai dimasukkan persis seperti yang tertulis. Pada kolom Seperti yang diketik, nilai yang lebih ke bawah dibaca seperti Seperti yang diketik membacanya di tempat lain.

**Tempel Impor Teks** memasukkan teks seolah-olah Anda mengetiknya, dengan tanda desimal dan tanda ribuan Anda sendiri, sehingga jendelanya tidak memiliki kotak untuk tanda-tanda itu dan tebakan membaca teks dengan cara yang sama seperti saat ditempel. Jendela untuk berkas memilikinya.

## Dari Berkas

**Dari Berkas** pada grup **Dapatkan Data** memuat baris dari berkas JSON, berkas XML, atau buku kerja lain sebagai tabel. Hanya berkas di komputer ini yang dapat dimuat. Alamat web atau berkas di komputer lain ditolak.

1. Klik **Dari Berkas**, lalu **Telusuri**, dan pilih berkas. Baris pertama langsung ditampilkan, dengan jenis yang ditemukan JeffCrunch untuk setiap kolom dari baris-baris pertama itu: angka, tanggal, benar atau salah, atau teks. Seluruh berkas diperiksa saat dimuat, sehingga sebuah kolom bisa berakhir sebagai teks. Tidak ada yang berubah di lembar sebelum Anda mengklik **Muat**.
2. Jika berkas berisi lebih dari satu daftar, pilih daftar yang akan dimuat. Pada berkas JSON, itu berupa daftar item dengan nilai yang bernama, seperti `$.items`. Pada berkas XML, itu berupa item yang berulang, seperti `/feed/entry`. Pada buku kerja, itu berupa lembar, tabel, atau rentang bernama.
3. Item JSON di dalam item menjadi kolom bernama `luar.dalam`, hingga empat tingkat. Daftar nilai biasa digabung menjadi satu sel (10.000 nilai pertama), atau dibagi ke beberapa kolom (16 pertama), sesuai pilihan Anda. Pada XML, atribut dan item anak menjadi kolom. Dua nilai yang berbeda tidak pernah berbagi kolom: jika dua nilai akan mendapat nama yang sama, nilai kedua diberi angka tambahan atau, pada XML, awalan, dan catatan menyebutkannya. Nama yang berulang di dalam satu item JSON menyimpan nilai terakhirnya, dan catatan menyebutkannya. Angka yang terlalu besar atau terlalu kecil untuk sebuah sel disimpan sebagai teks, sebagaimana tertulis, dan karakter yang tidak dapat dibaca ditampilkan sebagai tanda pengganti; keduanya dicatat.
4. Centang **Muat setiap kolom sebagai teks** untuk menyimpan setiap nilai seperti yang tertulis. Kolom angka dengan angka nol di depan, seperti 007, selalu disimpan sebagai teks.
5. Ketik sel tempat tabel akan diletakkan, lalu klik **Muat**. Jika tabel akan menutupi sel yang berisi sesuatu, JeffCrunch bertanya sebelum menggantinya. Jika tidak ada ruang, atau lembar dilindungi, Anda diberi tahu dan tidak ada yang berubah.

Tabel adalah satu langkah **Urungkan**. Tabel mengingat berkas dan pilihan Anda. Untuk membaca berkas lagi, klik sel di dalam tabel lalu klik **Segarkan** pada tab Data. **Segarkan Semua** adalah tombol besar di sebelahnya: tombol ini membaca setiap tabel yang dibuat oleh Dapatkan Data, lalu menyegarkan setiap tabel pivot, semuanya sebagai satu langkah Urungkan. Tabel bertambah atau berkurang mengikuti baris berkas. Kolom yang Anda tambahkan di samping tabel tetap ada: rumus yang Anda isi ke bawah akan diisikan ke baris baru, dan baris yang hilang dari berkas juga dihapus darinya. Jika berkas hilang atau tidak dapat dibaca, Anda diberi tahu dan tidak ada yang berubah. Jika kolom berkas berubah, Anda diberi tahu kolom mana yang hilang atau baru, dan tidak ada yang berubah. Buat ulang tabel dengan Dapatkan Data, atau kembalikan kolom ke dalam berkas.

Tautan ke berkas disimpan di dalam tabel, pada buku kerja `.xlsx` yang tersimpan, di bagian yang diabaikan program lain. Tautan memuat jalur lengkap berkas di komputer ini, sehingga siapa pun yang menerima buku kerja dapat membaca jalur itu. Untuk menghapusnya sebelum Anda membagikan buku kerja, gunakan **Periksa**, lalu **Tautan ke berkas data**, lalu **Hapus**. Salinan yang disimpan sebagai jenis berkas lain tidak menyimpannya, dan **Periksa Kompatibilitas** akan memberitahukan hal itu. **Periksa** mencantumkan tautan di bawah **Tautan ke berkas data** dan dapat menghapusnya. Tabel dan selnya tetap ada.

Berkas dibaca dengan batas: berkas hingga 64 MB, 200.000 baris, 256 kolom, dan 32.767 karakter dalam satu sel. XML yang memiliki tipe dokumen atau entitas ditolak. Apa pun yang terpotong oleh batas akan disebutkan.

## Kueri & Koneksi

**Kueri & Koneksi** pada grup **Dapatkan Data** mencantumkan setiap tabel yang dibuat oleh Dapatkan Data. Setiap baris menampilkan nama kueri, berkas yang dibacanya, kapan terakhir dijalankan, jumlah baris yang dihasilkannya, dan apakah kueri itu dapat dijalankan. Pilih sebuah baris lalu klik **Segarkan** untuk membaca berkasnya lagi, atau klik **Segarkan Semua** untuk setiap kueri yang dapat dijalankan. Sebuah kueri dapat memuat langkah-langkah, seperti memilih kolom, menyaring baris, mengurutkan, atau mengubah kolom menjadi angka atau tanggal. Segarkan menjalankannya lagi pada berkas seperti keadaannya sekarang. Jika sebuah langkah tidak dapat dijalankan, Anda diberi tahu langkah mana dan alasannya, dan tabel tetap menyimpan datanya yang lama. Kueri yang disimpan oleh versi program yang lebih baru tercantum, tidak dapat dijalankan, dan disimpan persis seperti aslinya. Kueri yang tidak dapat dibaca juga tercantum, dan itu dikatakan.

Pilih sebuah baris lalu klik **Edit** (atau klik sel di dalam tabel dan gunakan **Edit Kueri** pada **Alat Tabel**) untuk melihat dan mengubah langkah-langkahnya. Jendela mencantumkan langkah secara berurutan dan menampilkan 1.000 baris pertama berkas setelah langkah yang Anda pilih. Klik judul kolom, atau tekan tombol Menu pada sebuah sel, untuk menambahkan langkah untuk kolom itu: menghapusnya, memilih kolom, mengganti namanya, menyaring baris, mengurutkan, atau mengubah jenisnya. **Ganti Nama Langkah**, **Edit Pengaturan Langkah**, **Hapus Langkah**, **Pindah ke Atas**, dan **Pindah ke Bawah** mengubah daftar; langkah yang tidak dapat dijalankan menjelaskan alasannya di bawahnya, dan langkah-langkah sesudahnya dibuat pudar; baris yang ditampilkan adalah baris setelah langkah terakhir yang berhasil dijalankan. **Tutup & Muat** membaca berkas lagi melalui langkah-langkah tersebut dan memasukkan baris ke dalam tabel sebagai satu langkah **Urungkan**; **Batal** tidak mengubah apa pun. Jendela akan bertanya sebelum membaca berkas dari buku kerja yang dibuka, seperti yang dilakukan **Segarkan**.

Rumus, bagan, atau rentang lain di samping atau di bawah tabel kueri membaca sel di lokasinya, bukan baris yang pertama kali dilihatnya. Jadi setelah sebuah langkah atau **Segarkan** mengubah jumlah baris atau baris mana yang ada, rumus tersebut membaca apa pun yang berada di sel-sel itu saat itu.

Saat Anda membuka buku kerja yang dibuat orang lain, kuerinya tidak dibaca sampai Anda menyetujuinya. Pertama kali Anda mengklik **Segarkan** atau **Segarkan Semua** untuk sebuah kueri dari buku kerja yang dibuka, sebuah kotak menampilkan jalur lengkap berkas yang diminta untuk dibaca oleh buku kerja. Klik **Baca Berkas** hanya jika Anda mempercayai asal buku kerja itu. **Jangan Baca** membiarkan semuanya seperti semula. Setelah Anda mengklik **Baca Berkas**, jendela itu tidak akan bertanya lagi tentang berkas yang sama sampai Anda menutupnya. Jawaban itu tidak pernah disimpan di dalam buku kerja. Jika Anda memilih **Perbarui** pada **Opsi > Keamanan**, JeffCrunch juga mengingat pasangan (buku kerja ini dan berkas itu) di pengaturan Anda sendiri, dan **Lupakan Semua** di sana menghapusnya. Kueri yang Anda buat sendiri dengan **Dari Berkas** dibaca tanpa bertanya.

**Ubah Jenis** mengubah sebuah kolom menjadi teks, angka, atau tanggal. Angka boleh memakai tanda desimal dan tanda pengelompokan, seperti 1.234,5 atau 1,234.5. Tanda pengelompokan hanya dihitung di antara kelompok tiga digit, sehingga 12,34 tidak dibaca sebagai 1234. Tanggal dibaca dalam urutan yang Anda pilih, dengan empat digit untuk tahun. Tahun dua digit, angka negatif dalam tanda kurung seperti (5), dan persentase seperti 5% tidak dibaca. Langkah berhenti, menyebutkan nilai dan barisnya, dan tabel tetap menyimpan datanya yang lama. Saring dan urutkan menempatkan angka di depan, lalu tanggal yang ditulis tahun-bulan-hari, lalu teks, dan sel kosong di akhir. Penyaringan yang membandingkan angka dengan teks atau tanggal tidak menyimpan apa pun.

## Edit Tautan

Jika sebuah buku kerja memiliki rumus yang membaca buku kerja lain (seperti ='[Harga.xlsx]Sheet1'!A1), **Edit Tautan** pada grup **Dapatkan Data** mencantumkan buku kerja lain tersebut, yang disebut sumber. Setiap baris menampilkan lokasi sumber dan statusnya. Sampai buku kerja dibuka lagi bersama sumbernya, buku kerja menampilkan angka yang disimpan berkasnya dari sumber tersebut.

- **Periksa Status** mencari setiap sumber di komputer ini dan menampilkan **Ditemukan**, atau menyatakan bahwa sumber tidak ditemukan. Sumber di web tidak pernah diambil: statusnya **Tidak diperbarui**, dan **Perbarui Nilai** serta **Ubah Sumber** ke alamat web tidak mengubah apa pun, dan nilai yang tersimpan di berkas ditampilkan. Tautan disimpan seperti semula saat Anda menyimpan.
- **Perbarui Nilai** membaca sumber yang dipilih dari komputer ini dan memberi setiap sel yang hanya merupakan referensi ke salah satu selnya nilai yang dimiliki sel itu sekarang. Sel yang melakukan lebih dari sekadar menyalin nilai, seperti `=[1]Harga!A1*2`, tetap memakai angka yang disimpan berkasnya, dan pesan di bawah daftar menyebutkan berapa sel yang diperbarui dan berapa yang tidak. Perbarui Nilai adalah satu langkah, sehingga **Urungkan** mengembalikan nilai lama. Nilai baru juga ditulis ke bagian tautan itu di dalam berkas saat Anda menyimpan, sehingga buku kerja menampilkannya saat dibuka lagi, bahkan ketika sumbernya tidak ada.
- **Ubah Sumber** memungkinkan Anda memilih berkas lain untuk tautan yang dipilih, misalnya ketika buku kerja dipindahkan. Rumusnya tetap seperti semula. Lokasi baru ditulis ke berkas saat Anda menyimpan, dan **Urungkan** membatalkan perubahan ini.
- **Buka Sumber** membuka sumber yang dipilih di jendela baru, jika sumber itu dapat ditemukan.
- **Putus Tautan** mengubah setiap sel yang membaca sumber yang dipilih menjadi nilai yang ditampilkannya sekarang, dan nama yang mewakili suatu tempat di dalamnya menjadi **#REF!**. JeffCrunch bertanya dulu. Putus Tautan adalah satu langkah, sehingga **Urungkan** mengembalikan rumus, nama, dan tautan, sampai Anda menyimpan buku kerja. Jika tidak ada tautan yang tersisa, berkas disimpan tanpa bagian-bagian yang memuatnya.

### Mengetik tautan ke buku kerja lain

Anda dapat mengetik nama buku kerja dalam rumus, seperti `=[Harga.xlsx]Sheet1!A1*10`, atau dengan folder, seperti `='Anggaran/[Harga.xlsx]Sheet1'!A1` atau `='/home/saya/Anggaran/[Harga.xlsx]Sheet1'!A1`. Jika buku kerja itu terbuka, rumus membacanya. Jika tidak terbuka, JeffCrunch mencari di folder buku kerja ini (atau folder yang Anda ketik), dan tidak ada yang dibaca sampai sebuah kotak menampilkan jalur lengkap berkas dan Anda mengklik **Baca Berkas**. Jika Anda mengklik **Jangan Baca**, atau berkasnya tidak ada, rumus tidak dimasukkan dan sebuah pesan menjelaskan alasannya. Buku kerja yang belum Anda simpan tidak memiliki folder, jadi simpan dulu. Jawabannya diingat dengan cara yang sama seperti untuk tautan buku kerja yang Anda buka (lihat Keamanan). Alamat web tidak pernah dibaca, dan buku kerja di komputer lain tidak dibaca dari rumus: gunakan **Edit Tautan** untuk itu. Buku kerja yang dibuka dari salinan yang disimpan JeffCrunch setelah kerusakan tidak pernah membaca tautannya saat dibuka; nilai yang tersimpan di dalamnya yang ditampilkan, dan **Perbarui Nilai** tergantung pada Anda untuk diklik. Hanya apa yang Anda ketik sendiri, di sel atau di formulir data, yang dapat memunculkan pertanyaan ini; nilai yang tersimpan dalam skenario, kontrol formulir, atau daftar tidak pernah membuat tautan ke buku kerja yang tidak terbuka, dan tidak ada yang ditanyakan atau dibaca untuknya. Alamat web, berkas di komputer lain, dan nama yang tidak dibaca program ini (seperti `CON` atau nama yang diawali `\\?\`) tidak pernah dibaca dari rumus, dan pesan hanya menampilkan awal dan akhir nama yang sangat panjang.

## Formulir

**Formulir** (pada grup **Alat Data**, dan di kotak pencarian) menampilkan satu baris daftar dalam satu waktu, sebagai formulir kecil. Daftar adalah tabel, atau blok sel dengan baris nama di atas dan baris data di bawah setiap nama. Klik sel mana pun di dalam daftar terlebih dahulu.

- Setiap kotak adalah satu kolom, diberi label dengan nama di baris teratas. Ketik di dalam kotak untuk mengubah nilai. Kotak yang berwarna abu-abu berisi rumus: formulir menampilkan hasilnya, dan Anda mengubah rumus di lembar.
- **Temukan Berikutnya** dan **Temukan Sebelumnya** pindah ke baris berikutnya dan sebelumnya. Berpindah ke baris lain, atau menekan **Enter**, menulis apa yang Anda ketik di baris ini.
- **Baru** menampilkan formulir kosong. Isi, lalu tekan **Baru** lagi, **Temukan Berikutnya**, atau **Tutup**. Baris ditambahkan di bawah baris terakhir daftar. Tabel bertambah satu baris. Jika sel di bawah daftar tidak kosong, formulir memberi tahu Anda dan tidak menambahkan apa pun.
- **Hapus** menghapus baris yang sedang Anda lihat, setelah bertanya kepada Anda. Baris di bawahnya naik. Tabel selalu menyimpan setidaknya satu baris data. Baris yang tersembunyi, atau yang disembunyikan filter, tidak ditampilkan di formulir, tidak dihitung, dan tidak pernah dihapus olehnya. Jika daftar terlalu panjang untuk ditelusuri seluruhnya, formulir memberi tahu bahwa ia hanya menampilkan baris pertama.
- **Pulihkan** membatalkan apa yang Anda ketik di baris ini, sebelum Anda meninggalkannya.
- **Kriteria** memungkinkan Anda mencari baris. Ketik kondisi di satu atau beberapa kotak, lalu tekan **Temukan Berikutnya** atau **Temukan Sebelumnya**. Kondisi adalah sebuah nilai, seperti **Ann** (teks cocok dengan awal kata, dan **?** serta ***** mewakili huruf), atau nilai setelah tanda: **>100**, **<=5**, **<>0**, **=Oslo**. Sebuah baris harus memenuhi setiap kondisi yang Anda ketik. Tekan **Formulir** untuk kembali, atau **Hapus** untuk mulai lagi. Selama kriteria ditetapkan, **Temukan Berikutnya** dan **Temukan Sebelumnya** melewati baris yang tidak memenuhinya.
- **Tutup** menulis baris dan menutup formulir.

Setiap baris yang Anda ubah, tambahkan, atau hapus adalah satu langkah, sehingga **Urungkan** di lembar mengembalikannya sekaligus.

## Sortir dan filter

Grup **Urutkan & Filter** memiliki perintah yang sama dengan menu **Urutkan dan Pilih Baris** pada tab Beranda. Lihat [Urutkan dan filter](sort-filter).

## Teks ke Kolom

Gunakan ini ketika satu kolom berisi beberapa potongan teks yang ingin Anda pisahkan ke kolom terpisah, seperti "Smith, Ann, 31".

1. Pilih sel dari **satu** kolom.
2. Pilih **Teks ke Kolom** pada tab **Data**.
3. Pilih cara memecah teks:
   - **Pisah pada pemisah**: centang tanda yang berada di antara potongan: **Tab**, **Titik koma**, **Koma**, **Spasi**, atau **Lainnya**, tempat Anda mengetik tanda sendiri. **Perlakukan pemisah berurutan sebagai satu** mencegah dua koma berturut-turut menjadi potongan kosong. **Teks dalam tanda kutip** menyebutkan tanda yang membungkus potongan yang tidak boleh dipisah, seperti "Lee, Bo". Di dalam tanda kutip, dua tanda berturut-turut berarti satu.
   - **Pisah pada posisi tetap**: ketik posisi tempat kolom baru dimulai, dengan menghitung karakter dari 1. Misalnya, 5, 12 memulai kolom baru pada karakter kelima dan kedua belas.
4. Pilih apa isi setiap potongan: **Umum** membaca angka dan tanggal seolah-olah Anda mengetiknya, dan **Teks** menyimpan setiap potongan apa adanya, sehingga "007" tetap "007".
   Untuk memperlakukan satu potongan secara berbeda, ketik nomornya di **Potongan** dan pilih cara membacanya: **Sama seperti di atas**, **Seperti yang diketik**, **Teks**, tanggal yang ditulis sebagai **bulan, hari, tahun**, **hari, bulan, tahun**, atau **tahun, bulan, hari**, atau **Lewati**, yang menempatkan potongan itu di mana pun. Potongan pertama adalah 1. Potongan tanggal boleh memiliki bulan berupa nama (**5 Mar 2024**, **March 5, 2024**) dalam bahasa Inggris atau bahasa Anda, boleh dipisah dengan /, -, titik, koma, atau spasi, dan boleh diikuti waktu (**10:30**, **10:30:45**, atau **10:30 PM**). Potongan yang bukan tanggal dalam urutan yang Anda pilih (bulan 13, hari yang tidak ada, tahun yang bukan dua atau empat digit, atau waktu yang tidak masuk akal) disimpan sebagai teks, sebagaimana diketik; potongan itu tidak pernah dibaca dengan urutan lain.
5. Pada **Letakkan potongan mulai dari**, ketik sel pertama untuk potongan-potongan itu. Awalnya adalah sel pertama yang Anda pilih.
6. Kotak di bawah pilihan menampilkan baris-baris pertama yang dipecah sesuai pilihan Anda. Tekan **OK**.

Potongan-potongan diletakkan di sel-sel di sebelah kanan sel pertama, dan menggantikan isi sel tersebut. Teks ke Kolom adalah satu langkah yang dapat Anda urungkan.

## Hapus Duplikat

Gunakan ini untuk menyimpan hanya yang pertama dari setiap kelompok baris yang berulang.

1. Pilih sel-sel daftar, atau satu sel di dalamnya. JeffCrunch mengambil seluruh blok data di sekitar satu sel.
2. Pilih **Hapus Duplikat**.
3. Centang **Data saya memiliki baris judul** jika baris pertama memuat nama. Baris itu tetap ada, dan tidak dibandingkan.
4. Centang kolom yang harus sama agar dua baris dihitung sebagai berulang. Dua baris berulang hanya jika setiap kolom yang dicentang sama. Huruf besar dan huruf kecil dianggap sama, dan rumus dihitung sebagai nilai yang dihasilkannya.
5. Tekan **OK**. Kotak dialog memberi tahu berapa baris yang dihapus dan berapa yang tersisa.

Baris di bawah baris yang dihapus naik di dalam sel yang dipilih, beserta format dan rumusnya. Sel di bawah pilihan tidak bergerak. Baris kosong yang tersisa di bagian bawah pilihan dikosongkan. Hapus Duplikat adalah satu langkah yang dapat Anda urungkan.

## Goal Seek

Gunakan ini ketika Anda tahu jawaban yang diinginkan tetapi belum tahu angka yang menghasilkannya. Misalnya, sebuah sel pembayaran berisi rumus yang memakai suku bunga, dan Anda ingin pembayarannya 500. Goal Seek mencoba angka di sel suku bunga sampai pembayarannya 500.

1. Pilih **Goal Seek** pada tab **Data**.
2. Pada **Sel dengan rumus**, ketik sel yang berisi rumus, seperti B3. Awalnya adalah sel yang Anda pilih.
3. Pada **Nilai yang diinginkan**, ketik jawaban yang Anda inginkan dari rumus.
4. Pada **Sel yang diubah**, ketik sel yang boleh diubah Goal Seek, seperti B1. Sel itu harus berisi angka, bukan rumus.
5. Tekan **OK**.

Jika Goal Seek menemukan angka, angka itu tetap berada di sel yang diubah, dan bilah status menyebutkan angkanya. Jika tidak menemukan, tidak ada yang berubah dan Anda diberi tahu. Coba angka awal yang berbeda di sel yang diubah, dan periksa bahwa rumus benar-benar memakai sel itu. Goal Seek adalah satu langkah yang dapat Anda urungkan.

## Pengelola Skenario

Skenario adalah sekumpulan nilai bernama untuk beberapa sel. Gunakan skenario untuk mencoba "apa jika" pada satu lembar. Misalnya, simpan skenario "Penjualan rendah" dan "Penjualan tinggi" untuk sel masukan yang sama, lalu tampilkan yang ingin Anda lihat.

1. Pilih **Pengelola Skenario** pada tab **Data**.
2. Tekan **Tambah**. Ketik nama, seperti Penjualan tinggi. Pada **Sel yang diubah**, ketik sel yang diatur skenario, seperti B1:B3 atau D5. Sebuah skenario dapat mengubah hingga 32 sel. Sel yang Anda pilih sudah diisi untuk Anda. Setiap sel mulai dengan nilai yang dimilikinya sekarang. Ketik nilai yang harus dipakai skenario ini di tabel, lalu tekan **OK**.
3. Pilih skenario di daftar dan tekan **Tampilkan** untuk menempatkan nilainya di sel-sel. Mengklik dua kali nama juga melakukan hal yang sama. Tekan **Edit** untuk mengubah namanya, komentarnya, atau nilainya. Tekan **Hapus** untuk menghapusnya.

Tampilkan, Tambah, Edit, dan Hapus masing-masing adalah satu langkah yang dapat Anda urungkan.

**Ringkasan** menempatkan semua skenario berdampingan pada lembar baru bernama Ringkasan Skenario. Ringkasan meminta sel hasil, yaitu sel yang ingin Anda bandingkan, seperti total di B10. Untuk setiap skenario, ringkasan menampilkan nilai sel yang berubah dan hasil sel-sel hasil, dihitung dengan nilai skenario tersebut. Kolom bernama Nilai Saat Ini menampilkan keadaan sel saat Anda membuat ringkasan. Sel Anda sendiri dibiarkan seperti semula.

Skenario disimpan di dalam buku kerja. Buku kerja yang dibuat program lain mempertahankan skenarionya, dan Anda melihatnya di sini. Salinan yang disimpan sebagai berkas .xls versi lama atau sebagai .ods tidak menyimpannya, dan penyimpanan akan memberi tahu Anda.

## Subtotal

Gunakan ini untuk menempatkan baris total di bawah setiap kelompok baris yang memiliki entri sama pada satu kolom, dan total keseluruhan di bagian bawah. Daftar memerlukan baris judul, dan sebaiknya diurutkan menurut kolom yang Anda kelompokkan, sehingga entri yang sama berdampingan.

1. Pilih sebuah sel di dalam daftar.
2. Pilih **Subtotal** pada grup **Garis Besar** di tab **Data**.
3. Pada **Setiap perubahan di**, pilih kolom yang mengelompokkan baris, seperti Wilayah.
4. Pada **Gunakan fungsi**, pilih apa yang akan dihitung: **Jumlah**, **Hitung**, **Rata-rata**, **Maks**, **Min**, dan lainnya.
5. Pada **Tambahkan subtotal ke**, centang setiap kolom yang akan dijumlahkan.
6. Biarkan **Ganti subtotal saat ini** tercentang untuk menggantikan subtotal yang sudah ada.
7. **Ringkasan di bawah data** mengikuti pengaturan garis besar lembar. Biarkan tercentang untuk menempatkan setiap baris total di bawah kelompoknya, atau hapus centangnya untuk menempatkan setiap baris total di atas kelompoknya, dengan total keseluruhan di bagian atas. Tekan **OK**.

Setiap baris total bertuliskan "Total Timur" (atau entri yang dimaksud) dan memuat rumus SUBTOTAL, sehingga melewati baris total lainnya. Baris-baris di setiap kelompok dikelompokkan, sehingga Anda dapat memakai tombol 1, 2, dan 3 di samping baris untuk hanya menampilkan total. Untuk menghapus total, buka **Subtotal** lagi dan tekan **Hapus Semua**. Jika total dipindahkan ke sisi lain lembar yang sudah memiliki kelompoknya sendiri, bilah status memberi tahu bahwa kelompok-kelompok itu sekarang memiliki baris ringkasannya di sisi tersebut, dan Hapus Semua mengembalikan sisi seperti sebelum subtotal pertama, kecuali Anda mengubahnya sendiri setelah itu. Ketika total berada di atas, tombol garis besar berada di baris total, sehingga tombol plus atau minus di samping "Total Timur" menampilkan atau menyembunyikan baris Timur di bawahnya. Jika Anda mematikan **Ganti subtotal saat ini**, subtotal baru harus berada di sisi yang sama dengan yang sudah ada. Jika tidak, tidak ada yang diubah, dan sebuah pesan mengatakannya. Menambah atau menghapus subtotal adalah satu langkah yang dapat Anda urungkan.

## Filter Lanjutan

Tombol Filter memilih baris berdasarkan satu kolom setiap kali. **Lanjutan** (pada grup **Urutkan & Filter**) memungkinkan Anda menulis kondisi di lembar, sehingga dapat sepanjang yang Anda perlukan.

1. Di samping daftar, salin judul kolom yang ingin Anda uji ke dalam satu baris sel kosong.
2. Di bawah setiap judul, tulis sebuah kondisi. Kondisi di **baris yang sama** harus semuanya benar (ini "dan"). Kondisi di **baris yang berbeda** adalah alternatif: sebuah baris daftar cukup memenuhi salah satu baris tersebut (ini "atau").
3. Pilih **Lanjutan**. Pastikan **Rentang daftar** adalah daftar dengan baris judulnya, dan ketik sel judul dan kondisi Anda di **Rentang kondisi**.
4. Pilih **Sembunyikan baris lain dalam daftar**, atau **Salin baris ke tempat lain** lalu ketik sel pertama tempat itu, seperti H1. Centang **Abaikan baris yang menduplikasi baris sebelumnya** untuk menyalin hanya satu dari setiap jenis.
5. Tekan **OK**.

Cara menulis kondisi:

- Sebuah kata, seperti **An**, memilih teks yang diawali dengannya. Huruf besar dan huruf kecil dianggap sama. **?** mewakili satu karakter apa pun dan ***** mewakili rangkaian karakter apa pun.
- Sebuah angka memilih sel yang sama dengannya.
- **=Ann** memilih teks yang persis Ann. **=** saja memilih sel kosong.
- **>**, **>=**, **<**, **<=**, dan **<>** (tidak sama) di depan angka atau kata membandingkan dengannya, seperti **>25**. **<>** saja memilih sel yang tidak kosong.

Baris kondisi yang kosong memilih setiap baris. Untuk menampilkan kembali baris yang tersembunyi, pilih **Hapus**. Salinan dibuat seketika dan tidak berubah ketika daftar berubah. Filter Lanjutan adalah satu langkah yang dapat Anda urungkan.

## Validasi Data

Gunakan ini untuk menentukan apa yang boleh diketik di sebagian sel, sehingga entri yang salah dihentikan atau dipertanyakan.

1. Pilih sel-selnya.
2. Pilih **Validasi Data** pada grup **Alat Data** di tab **Data**.
3. Pada tab **Pengaturan**, pilih apa yang **Izinkan**: **Nilai apa saja** (tanpa aturan), **Bilangan bulat**, **Desimal**, **Daftar**, **Tanggal**, **Waktu**, **Panjang teks**, atau **Kustom**.
4. Untuk angka, tanggal, waktu, atau panjang teks, pilih **Data** (**di antara**, **tidak di antara**, **sama dengan**, dan seterusnya) lalu ketik batasnya. Batas dapat berupa nilai atau rumus yang diawali =.
5. Untuk **Daftar**, ketik pilihan dengan koma di antaranya, seperti Merah,Hijau,Biru, atau ketik rentang sel setelah =, seperti =$A$1:$A$5. Sel kemudian menampilkan panah dengan pilihan-pilihannya. Matikan **Tarik-turun dalam sel** untuk menyembunyikan panahnya.
6. Untuk **Kustom**, ketik rumus yang diawali =. Entri diizinkan ketika rumus benar.
7. **Abaikan kosong** membiarkan sel kosong lolos.

Pada tab **Pesan Masukan**, centang kotaknya lalu tulis judul dan pesan. Keduanya ditampilkan di samping sel setiap kali sel dipilih.

Pada tab **Peringatan Galat**, pilih apa yang terjadi pada entri yang tidak diizinkan. **Stop** menolaknya. **Peringatan** menanyakan apakah akan tetap disimpan. **Informasi** memberi tahu pengguna dan tetap menyimpannya. Tulis judul dan pesan untuk peringatan itu.

**Lingkari Data Tidak Valid** (di samping **Validasi Data**) menempatkan lingkaran merah di sekitar setiap sel pada lembar yang nilainya tidak diizinkan aturannya, seperti angka yang sudah ada sebelum aturan dibuat, atau hasil rumus. Sebuah pesan memberi tahu Anda jika semua sel baik-baik saja. Sel yang Anda perbaiki kehilangan lingkarannya. **Hapus Lingkaran Validasi** menghilangkan semua lingkaran.

**Hapus Semua** menghapus aturan dari sel yang dipilih. Aturan baru menggantikan aturan apa pun yang dimiliki sel yang dipilih; sel lain mempertahankan aturannya. Mengubah aturan adalah satu langkah yang dapat Anda urungkan, dan aturannya disimpan di dalam berkas.

## Konsolidasi

Gunakan ini untuk menggabungkan rentang yang mirip, seperti tabel yang sama dari beberapa lembar, menjadi satu tabel.

1. Pilih **Konsolidasi** pada grup **Alat Data** di tab **Data**.
2. Pilih **Fungsi** untuk digabungkan, seperti **Jumlah** atau **Rata-rata**.
3. Ketik rentang di kotak dan tekan **Tambah**. Gunakan **Lembar2!A1:C10** untuk rentang di lembar lain. Tambahkan setiap rentang yang ingin digabungkan. Pilih rentang di daftar dan tekan **Hapus** untuk mengeluarkannya.
4. Jika rentang memiliki nama di baris pertamanya, centang **Baris teratas berisi nama kolom**. Jika memiliki nama di kolom pertamanya, centang **Kolom kiri berisi nama baris**.
5. Pada **Letakkan hasil di**, ketik sel pertama untuk hasilnya.
6. Centang **Buat tautan ke data sumber** jika setiap hasil harus berupa rumus yang membaca sel sumbernya, sehingga berubah ketika sel-sel itu berubah. Tanpa centang ini, hasilnya adalah angka biasa.
7. Tekan **OK**.

Jika tidak ada nama yang dicentang, sel di posisi yang sama pada setiap rentang digabungkan (sel pertama dari setiap rentang, lalu sel kedua, dan seterusnya). Jika nama dicentang, sel dengan nama yang sama digabungkan, di mana pun letaknya dalam setiap rentang, dan nama yang hanya dimiliki sebagian rentang tetap mendapat baris atau kolom. Konsolidasi adalah satu langkah yang dapat Anda urungkan.

## Lembar Prakiraan

Lembar Prakiraan membuat lembar baru berisi tabel dan bagan nilai masa depan, dihitung dari garis waktu dan serangkaian nilai. Ia menemukan tren dan musim berulang dari nilai-nilai itu, dan menambahkan pita tempat nilai masa depan kemungkinan besar berada.

1. Pilih garis waktu dan nilainya, dua kolom berdampingan (garis waktu di depan). Garis waktu adalah tanggal atau angka yang berjarak sama, seperti setiap bulan atau setiap 5 satuan. Baris pertama berisi nama dikecualikan.
2. Pilih **Lembar Prakiraan** pada grup **Prakiraan** di tab **Data**.
3. Sebuah gambar menampilkan prakiraan, dan berubah saat Anda mengubah pilihan. Pilih **Bagan garis** atau **Bagan kolom**.
4. Atur pilihannya:
   - **Rentang garis waktu** dan **Rentang nilai** adalah sel yang dibaca. Tulis sel lain di sini jika pilihan awal salah.
   - **Awal prakiraan** dikosongkan untuk mulai setelah titik terakhir. Tanggal atau angka sebelum titik terakhir memulai di sana dan hanya memakai titik-titik sebelumnya, sehingga Anda dapat membandingkan prakiraan dengan yang sebenarnya terjadi.
   - **Akhir prakiraan** adalah waktu terakhir yang diprakirakan. Paling banyak 10.000 titik yang diprakirakan.
   - **Interval kepercayaan** adalah seberapa yakin pita tersebut, mulai dari 95%.
   - **Musiman** ditemukan dengan memeriksa nilai, atau Anda dapat mengatur panjang musim dalam titik, atau memilih tidak ada. Nilai harus memuat dua musim penuh.
   - **Isi titik yang hilang dengan** menentukan apa yang didapat waktu yang tidak memiliki nilai: garis lurus di antara tetangganya, atau nol.
   - **Gabungkan duplikat dengan** menentukan cara nilai pada waktu yang sama digabungkan: Rata-rata, Hitung, CountA, Maks, Median, Min, atau Jumlah.
   - **Sertakan statistik prakiraan** menambahkan tabel Alpha, Beta, Gamma, MASE, SMAPE, MAE, dan RMSE, yang menunjukkan seberapa baik prakiraan sesuai dengan nilainya.
5. Jika ada yang salah, kotak dialog menjelaskannya dengan kata-kata sederhana (langkah yang tidak sama, titik terlalu sedikit, teks pada nilai), dan **Buat** menunggu.
6. Tekan **Buat**.

Lembar baru ditempatkan sebelum lembar yang sedang Anda buka. Tabelnya memiliki kolom Garis Waktu, Nilai, Prakiraan, Batas Kepercayaan Bawah, dan Batas Kepercayaan Atas. Prakiraan dan batasnya adalah rumus yang memakai `FORECAST.ETS` dan `FORECAST.ETS.CONFINT` pada kolom Garis Waktu dan Nilai tabel itu sendiri, sehingga dihitung ulang ketika Anda mengubah nilai. Bagan menampilkan nilai, prakiraan, dan pita. Lembar Prakiraan adalah satu langkah yang dapat Anda urungkan.

Angkanya dapat berbeda beberapa persen dari program lembar kerja lain, yang menggunakan cara sendiri untuk menyesuaikan pemulusan, dan prakiraan yang sudah ada di dalam berkas mempertahankan nilai yang disimpan berkas tersebut sampai data yang dibacanya diubah.

Berkas dengan lebih dari 1.000.000 titik tidak digunakan.
