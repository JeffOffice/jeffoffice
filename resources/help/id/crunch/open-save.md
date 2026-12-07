# Membuka dan menyimpan buku kerja
<!-- keywords: pulihkan pekerjaan yang belum disimpan, pemulihan otomatis, macet, salin, format lama, opendocument, kompatibilitas, baru, kosong, buku1, tanpa judul, buka, simpan, simpan sebagai, berkas, buku kerja, xlsx, xlsm, xls, ods, csv, tsv, berkas teks, dipisahkan, impor, ekspor, terbaru, disematkan, seret, lepas, memuat, besar, makro, belum disimpan, perubahan, tutup, salinan, rantai penghitungan, templat, xltx, xltm, tidak dapat dibuka, rusak, terenkripsi, kata sandi, simpan salinan, hanya baca, read only, buka sebagai salinan, jendela baru, salinan cadangan, templat saya, simpan sebagai templat, ots, perbaiki, buka dan perbaiki, templat bawaan, anggaran, faktur, lembar waktu kerja, pinjaman, kalender, buku nilai, lebar tetap, kolom tetap, tanda desimal, tanda ribuan, tanda minus di belakang, baris perintah, opsi pemisah, opsi pengodean, opsi desimal, html, halaman web, htm, tabel dari halaman -->

Ketika JeffCrunch dibuka tanpa berkas yang akan dibuka, jendelanya berisi buku kerja baru yang kosong dengan satu lembar, bernama Book1. Setiap buku kerja baru mendapat nomor berikutnya (Book2, Book3, dan seterusnya), dan nomor yang sudah dipakai tidak digunakan lagi setelah jendelanya ditutup. Untuk memulai buku kerja lain, tekan **{key:New}**, atau klik **File**, lalu **New**, dan pilih **Blank Workbook**; buku kerja itu terbuka di jendelanya sendiri. Buku kerja baru yang belum Anda ubah akan digantikan ketika Anda membuka berkas di jendelanya; yang sudah Anda ubah akan tetap, dan berkas dibuka di jendela lain. **Save** pada buku kerja baru meminta nama, seperti **Save As**, dan menyimpannya sebagai berkas .xlsx. Menutup buku kerja baru yang belum Anda ubah tidak menanyakan apa pun.

Untuk membuka buku kerja, tekan **{key:Open}**, atau klik **File** lalu **Open**, dan pilih **Browse**. Anda juga dapat menyeret buku kerja dari pengelola berkas ke jendela. Buku kerja yang sudah terbuka di sebuah jendela tidak dibuka lagi untuk kedua kalinya: jendela itu yang dibawa ke depan.

JeffCrunch membuka buku kerja **.xlsx** dan buku kerja **.xlsm** (yang berisi makro), serta templat **.xltx** dan **.xltm** (templat yang berisi makro). JeffCrunch tidak menjalankan makro, dan membiarkannya tetap utuh: proyek makro, tanda tangannya, dan bagian yang menyebutnya ditulis kembali persis seperti semula. Templat disimpan sebagai templat, dan buku kerja dengan makro sebagai buku kerja dengan makro, karena jenis berkas merupakan bagian dari berkas itu.

## Pulihkan pekerjaan yang belum disimpan

Jika JeffCrunch berhenti tiba-tiba, misalnya karena listrik padam, saat dibuka berikutnya akan muncul daftar salinan pekerjaan Anda yang belum disimpan. Pilih salinan yang ingin dibuka lalu klik **Open**; setiap salinan terbuka sebagai buku kerja baru yang belum punya berkas, jadi klik **Save** dan pilih nama. **Delete** membuang salinan yang dicentang, dan **Not Now** membiarkannya untuk nanti. Anda dapat meminta daftar ini kapan saja dengan **File > Open > Recover Unsaved Work**. Lihat [Ubah pengaturan JeffCrunch](options) untuk mengetahui seberapa sering salinan dibuat.

## Jenis berkas lain

JeffCrunch juga membuka buku kerja **.xls** yang lama, lembar sebar OpenDocument (**.ods** dan **.fods** yang datar), serta berkas teks berisi nilai (**.csv**, **.tsv**, dan **.txt**). Buku kerja yang dibuka dari salah satunya disimpan sebagai berkas **.xlsx** baru (atau sebagai salinan **.xls** atau **.ods**: lihat di bawah). Saat Anda menekan **{key:Save}**, JeffCrunch memberi tahu hal itu dan meminta nama, dan berkas yang Anda buka tidak pernah diubah. Gambar, bentuk, kotak teks, kelompok, garis, dan Seni Teks dari berkas **.ods** masuk ke berkas baru dengan posisi, ukuran, putaran, urutan, nama, teks alternatif, isian, dan garis tepinya; bagannya ikut serta, digambar dari sel yang dibacanya.

Lembar sebar OpenDocument dibaca beserta lembar, nilai, rumus (dengan hasil yang disimpan berkas), format angka, font, isian, bingkai, sel gabungan, lebar kolom dan tinggi baris, baris dan kolom tersembunyi, panel beku, nama, dan format bersyarat (aturan yang bergantung pada fitur yang tidak dimiliki program dilewati, dan pesan menyebutkannya). Kontrol formulir, bentuk bebas, tabel pivot, dan makro belum dapat dibaca; pesan di bagian atas memberi tahu jenis yang dimiliki berkas, dan salinan yang disimpan dari sini tidak akan memilikinya. Komentar, validasi data, dan format bersyarat dibaca dan disimpan dalam salinan .xlsx atau .ods. Lembar sebar yang dilindungi kata sandi meminta kata sandinya saat dibuka: lihat [Buka buku kerja yang dilindungi kata sandi](open-password).

Berkas teks berisi satu lembar. JeffCrunch mencari tahu bagaimana nilainya dipisahkan (dengan koma, titik koma, tab, atau garis tegak) dan bagaimana hurufnya dikodekan (UTF-8 atau UTF-16, atau halaman kode bahasa Anda), lalu membaca setiap nilai seperti jika Anda mengetiknya dalam bahasa Anda: angka seperti 1.234,5 dalam bahasa Jerman, persen, jumlah uang, tanggal dengan tahunnya (misalnya 3/15/2024, atau 15.03.2024 dalam bahasa Jerman), waktu, serta TRUE atau FALSE (dalam bahasa Anda, misalnya WAHR dan FALSCH dalam bahasa Jerman, dan dalam bahasa Inggris). Nilai yang diawali tanda sama dengan adalah rumus. Angka yang diawali nol (seperti 007) dan angka lebih dari 15 digit tetap berupa teks, sehingga kode pos atau nomor rekening tidak berubah; begitu pula tanggal berisi hari dan bulan tanpa tahun, dalam urutan dan bahasa apa pun (seperti 3/4, 12.5, 1-2, March 1, atau Dec 25), karena tahunnya harus dikarang, serta teks seperti nama gen MARCH1. Sebuah lembar memuat 1.048.576 baris dan 16.384 kolom; jika berkas memiliki lebih banyak, JeffCrunch membuka bagian yang muat dan memberi tahu Anda.

Saat Anda membuka berkas teks, sebuah jendela lebih dulu menampilkan baris-baris pertamanya dan menanyakan cara membacanya: apa yang memisahkan kolom (salah satu dari koma, titik koma, tab, spasi, garis tegak, atau karakter yang Anda ketik, dengan beberapa karakter berurutan dihitung sebagai satu jika Anda mau), apa yang memberi tanda kutip pada kolom yang berisi pemisah, pengodean teks (Unicode, halaman kode Windows, halaman ISO 8859, Mac Roman, dan halaman Asia Timur), serta baris tempat mulai membaca. Di atas setiap kolom, Anda memilih cara membacanya: **As typed** (sebagaimana diketik), **Text** (untuk menyimpan nomor suku cadang seperti 007 atau nomor rekening panjang apa adanya), **Date** dengan urutan yang Anda tentukan, atau **Leave out** (abaikan). Beberapa berkas menyusun nilainya dalam kolom dengan lebar sama, diberi spasi di antaranya, tanpa pemisah sama sekali. Centang **The columns have a fixed width**, dan baris-baris pertama berkas akan tampil dalam sebuah kotak. Klik di antara dua karakter untuk memulai kolom di sana, dan klik lagi untuk menghapusnya; atau ketik posisinya di **Columns begin at**, misalnya 10, 25, 40. Setiap bagian dipotong pada posisi itu, dan spasi di sekitarnya dihapus. **Decimal mark** dan **Thousands mark** memberi tahu JeffCrunch cara penulisan angka dalam berkas ini, apa pun bahasa Anda, sehingga 1.234,50 berarti seribu dua ratus tiga puluh empat setengah jika berkas memakai koma sebagai tanda desimal. Centang **A minus sign may come after the number** untuk berkas yang menulis -12 sebagai 12-. Pratinjau mengikuti setiap perubahan dan menampilkan paling banyak 200 baris pertama dan 100 kolom pertama, tetapi seluruh berkas tetap dibuka. **File > Open > Open a Text File** menanyakan hal ini meskipun nama berkasnya tidak biasa.

Anda juga dapat menentukan cara membaca berkas teks saat memulai JeffCrunch dari baris perintah, sehingga tidak ada jendela yang muncul. **--separator** menentukan apa yang memisahkan kolom: **comma**, **semicolon**, **tab**, **space**, **bar**, atau satu karakter. **--encoding** menentukan pengodean hurufnya: **utf-8**, **utf-8-bom**, **utf-16le**, **utf-16be**, **latin1**, **mac-roman**, **windows-1252** (atau halaman lain seperti **windows-1250**), atau **iso-8859-N**. **--decimal** menentukan tanda pada angka: **point** atau **comma**. Jika salah satunya dihilangkan, JeffCrunch mencari tahu bagian itu seperti biasa. Contoh: JeffCrunch --separator semicolon --decimal comma --encoding windows-1252 harga.csv. Nilai yang tidak dimengerti JeffCrunch (pemisah kosong, akhir baris sebagai pemisah, atau karakter yang sama untuk pemisah dan tanda desimal) ditampilkan di layar, dan tidak ada yang dibuka. Opsi ini hanya berlaku untuk berkas teks yang disebut pada baris perintah itu. Berkas yang Anda buka kemudian dengan **File > Open**, atau seret ke jendela, akan ditanyakan seperti biasa.

JeffCrunch juga membuka **halaman web** (**.html** dan **.htm**), dan halaman yang disimpan dengan nama buku kerja. Setiap tabel dalam halaman menjadi satu lembar, bernama **Table1**, **Table2**, dan seterusnya. Sel dibaca seolah-olah Anda yang mengetiknya: angka menjadi angka, dan tanggal menjadi tanggal. Sel yang digabung di beberapa kolom atau baris meninggalkan sel kosong, sehingga sel lain tetap berada di kolomnya. Kata-kata di luar tabel, gambar, dan tampilan halaman tidak dibaca, dan halaman tanpa tabel tidak dibuka. Tidak ada yang dirujuk halaman itu yang diambil dari internet.

Untuk menyimpan hanya nilai dari lembar yang sedang Anda lihat, klik **File**, lalu **Save As**, dan pilih jenis berkas **.csv** (atau **.tsv** dan **.txt**, yang dipisahkan tab). Sebelum menulis berkas, JeffCrunch memberi tahu apa saja dalam buku kerja Anda yang tidak akan tersimpan di berkas itu (misalnya lembar lain, rumus, gambar, bagan, catatan, dan makro), lalu menanyakan cara menulisnya, dan apakah akan **Save Values Only** (simpan hanya nilai), **Save as .xlsx** (simpan sebagai .xlsx agar semuanya tetap ada), atau **Cancel**:

- **Separator.** Koma, titik koma, tab, spasi, garis tegak, atau karakter yang Anda ketik. Berkas **.csv** memakai titik koma jika bahasa Anda menulis koma pada angkanya, dan koma di tempat lain; berkas **.tsv** atau **.txt** memakai tab.
- **Text encoding.** UTF-8 dengan tanda (agar program lain membaca huruf beraksen dengan benar), UTF-8 tanpa tanda, UTF-16, atau halaman kode seperti Eropa Barat (1252), halaman ISO 8859, Mac Roman, dan halaman Jepang, Tionghoa, Korea, Ibrani, Arab, Baltik, Vietnam, dan Thai. Huruf yang tidak memiliki byte di halaman kode ditulis sebagai tanda tanya, dan bilah status menyebutkan jumlahnya.
- **Line ends.** Windows (carriage return dan line feed), Linux dan Mac (line feed), atau Mac lama (carriage return).
- **Cells.** **As shown in the cells** menulis apa yang terlihat. **As stored** menulis setiap digit angka (0,1 dan bukan 10%), serta tanggal sebagai teks ISO seperti 2026-03-04.

Teks diapit tanda kutip jika berisi pemisah, tanda kutip, pemisah baris, atau spasi di salah satu ujungnya. Lembar lain, rumus, format, dan pengaturan tidak ada dalam berkas, dan buku kerja Anda tidak berubah karena menulis berkas tersebut.

Buku kerja yang berasal dari berkas teks ditulis kembali dalam bentuk yang sama dengan berkas aslinya: pemisah, akhir baris, dan pengodean yang sama. Jika Anda menyimpannya sebagai salinan tanpa mengubah sel, salinannya sama persis dengan berkas aslinya, byte demi byte, dan tidak ada yang ditanyakan.

## Menyimpan salinan sebagai .xls atau .ods

Untuk membuat salinan yang dapat dibuka program lama, atau program yang membaca OpenDocument, klik **File**, lalu **Save As**, dan pilih jenis berkas **.xls** atau **.ods**. Salinan dibuat dari buku kerja Anda seperti keadaannya sekarang, dengan perubahan yang belum Anda simpan, dan memuat:

- nilai, beserta teksnya, angkanya, nilai benar-salahnya, dan kesalahannya;
- rumus, dengan hasil yang dimilikinya sekarang (rumus larik tetap menjadi rumus larik);
- format angka, font, isian, bingkai, perataan, dan apakah sel dikunci;
- sel gabungan, lebar kolom dan tinggi baris, baris dan kolom tersembunyi, garis besar baris dan kolom, serta panel beku;
- lembar, dengan urutan, nama, dan mana yang tersembunyi, serta nama yang Anda tentukan (dan area cetak);
- bagan setiap lembar (hanya dalam salinan **.ods**): kolom, batang, garis, area, pai, donat, dan bagan sebar, dengan seri dan sel yang dibacanya, kategori, judul, keterangan, sumbu (judul, skala, format angka), label data, warna, dan posisinya (yang tidak dimiliki bagan **.ods**, seperti garis tren, bilah kesalahan, dan sumbu sekunder, disebutkan dalam pesan);
- gambar, bentuk, kotak teks, kelompok, garis, dan Seni Teks setiap lembar (hanya dalam salinan **.ods**), dengan posisi, ukuran, putaran, urutan, nama, teks alternatif, isian, garis tepi, kata-katanya, serta gambarnya sendiri beserta potongannya (Seni Teks disimpan sebagai bentuk fontwork yang dimiliki OpenDocument);
- tautan, dan cara setiap lembar dicetak (kertas, margin, orientasi, skala, header dan footer, serta pemisah halaman).

Berkas **.xls** juga memuat tabel data, dan menyimpan pengaturan penghitungan buku kerja. Salinan tidak dapat memuat semuanya. Sebelum JeffCrunch menulis berkas, ia memberi tahu apa saja dalam buku kerja Anda yang tidak akan tersimpan: bagan, gambar dan gambar lainnya (untuk salinan **.xls**; salinan **.ods** menyimpannya, termasuk bagan, kecuali diagram), catatan, tabel pivot, tabel, format bersyarat, validasi data, filter, proteksi lembar, kontrol formulir, makro, dan tautan ke buku kerja lain (rumus yang memakainya tetap menyimpan nilai yang dimilikinya). Rumus yang tidak dapat dinyatakan dalam bentuk lama (fungsi yang tidak dimilikinya, atau sel di luar kolom IV atau baris 65.536) ditulis sebagai nilai hasilnya, dan pesan menghitung jumlahnya. Bentuk lama juga berhenti pada 65.536 baris, 256 kolom, 255 lembar, dan 32.767 karakter dalam satu sel, serta sekitar 4.000 format sel dan 56 warna: yang tidak muat akan dipotong, dan pesan menyebutkan jumlahnya. Anda kemudian dapat memilih **Save Copy**, **Save as .xlsx** untuk menyimpan semuanya, atau **Cancel**.

Buku kerja Anda tidak berubah karena pembuatan salinan, dan tidak ditandai sebagai sudah disimpan. Berkas yang Anda buka tidak pernah ditulis ulang: beri salinan nama lain. Salinan dari berkas **.xls** atau **.ods** yang Anda buka dapat disimpan dalam jenis lainnya.

## Simpan salinan

Klik **File > Save a Copy** dan pilih nama. JeffCrunch menulis buku kerja ke berkas itu, dengan perubahan yang belum Anda simpan, dan Anda tetap bekerja di buku kerja yang sama. Nama dan perubahan yang belum disimpan tetap seperti semula. Anda dapat memilih jenis berkas apa pun yang ditawarkan **Save As**. Salinan tidak pernah ditulis di atas berkas buku kerja itu sendiri.

## Simpan salinan cadangan

Klik **File > Options**, dan pada halaman **General** aktifkan **Always create backup copy**. Setiap kali Anda menyimpan, JeffCrunch lebih dulu menyalin berkas lama ke berkas bernama "Backup of" ditambah namanya, di folder yang sama. Jika salinan tidak dapat dibuat, aplikasi bertanya apakah tetap menyimpan tanpa cadangan. Jawabannya Tidak kecuali Anda memilih Ya, dan berkas tetap seperti semula.

## Simpan sebagai templat

Templat adalah buku kerja yang Anda gunakan sebagai titik awal. Templat dapat berisi rumus, gaya, dan lembar. Klik **File > Save as Template** dan ketik nama. Templat (berkas **.xltx**) masuk ke **My Templates**, dan buku kerja Anda tidak berubah. Di **Save As**, Anda juga dapat memilih **Templates (*.xltx)**, atau **OpenDocument spreadsheet templates (*.ots)**, untuk menyimpan berkas templat di lokasi yang Anda inginkan.

Untuk memulai buku kerja dari templat Anda, klik **File > New**. Templat Anda tercantum di bawah **My Templates**. Klik salah satunya. Buku kerja baru terbuka dengan sel dan lembar dari templat. Buku kerja itu belum punya berkas sendiri, jadi **Save** akan meminta nama, dan templat tidak berubah. Untuk menghapus templat dari daftar, klik kanan padanya dan pilih **Remove from My Templates**.

## Cara lain membuka berkas

Pada halaman **Open**, klik **More Ways to Open**. Anda juga dapat mengklik kanan sebuah nama dalam daftar Terbaru.

- **Open Read-Only** membuka buku kerja hanya untuk dibaca. Anda dapat melihat, menggulir, mencari, dan menyalin, tetapi tidak dapat mengubah sel. Bilah judul menampilkan "Read-Only". Jika Anda menekan **Save**, JeffCrunch meminta nama baru, sehingga berkas yang Anda buka tidak berubah.
- **Open as Copy** membuka buku kerja tanpa berkas sendiri. **Save** akan menanyakan tempat penyimpanannya. Berkas yang Anda buka tidak pernah diubah.
- **Open in New Window** membuka buku kerja di jendelanya sendiri, meskipun jendela yang sedang Anda gunakan kosong.
- **Open and Repair** untuk berkas .xlsx atau .xls yang rusak. Lihat di bawah.

## Buka dan perbaiki

Kadang berkas .xlsx menjadi rusak. Unduhan terhenti di tengah jalan, atau disk mengalami kesalahan. Berkas .xlsx adalah kumpulan bagian yang lebih kecil, seperti lembar, gaya, dan teks bersama. **Open and Repair** membaca setiap bagian yang dapat dibaca. Bagian yang terhenti di tengah dipertahankan sampai titik ia berhenti, sehingga Anda mungkin hanya mendapat baris-baris pertama sebuah lembar. Bagian yang tidak dapat dibaca dilewati. Jika daftar bagian atau tautan di antaranya hilang, JeffCrunch membuatnya kembali.

Buku kerja yang diperbaiki terbuka tanpa berkas sendiri, dengan nama seperti "Repaired budget". Sebuah pesan memberi tahu apa yang dipertahankan sampai titik putus dan apa yang dilewati. Berkas yang rusak tidak diubah. Simpan buku kerja yang diperbaiki dengan nama baru, dan periksa angkanya sebelum Anda mempercayainya.

### Berkas .xls

Berkas .xls juga bisa rusak. Jika pembungkus luarnya terpotong atau daftarnya rusak, **Open and Repair** mengikuti pembungkus sejauh yang dapat dibaca, dan jika gagal, mencari awal buku kerja di dalam berkas lalu membaca dari sana. Program memulihkan sebanyak mungkin. Lembar yang terpotong mempertahankan sel sebelum potongan, dan apa pun setelah potongan hilang. Jika daftar yang menjelaskan cara bagian-bagian berkas saling terhubung rusak, program mengambil setiap bagian untuk mengikuti bagian sebelumnya, dan menampilkan apa yang ditemukan di sana. Sel-sel itu mungkin milik salinan lama lembar atau bagian lain berkas, sehingga pesan menyebutkan lembar dan baris tempat sel-sel itu mulai, dan meminta Anda membandingkannya dengan cadangan jika Anda memilikinya. Jika tebakan jatuh sebelum lembar pertama, pesan menyatakan bahwa seluruh buku kerja disusun ulang. Pesan juga menyebutkan setiap lembar yang terpotong dan baris tempat selnya berakhir, serta lembar yang kosong karena datanya tidak dapat ditemukan. Pesan hanya menyatakan bahwa lembar dibaca utuh, atau bahwa format sel dan font dipulihkan, jika tidak ada yang harus ditebak dalam berkas. Buku kerja yang diperbaiki terbuka sebagai salinan, jadi simpan dengan nama baru.

## Buku kerja besar

JeffCrunch membaca buku kerja di latar belakang. Baris-baris pertama lembar yang terbuka saat buku kerja disimpan muncul hampir seketika, meskipun buku kerjanya sangat besar. Bilah status di kiri bawah menunjukkan apa yang sedang dikerjakan: **Opening**, **Reading** sebuah lembar dengan jumlah sel yang sudah dibaca, **Calculating** dengan persen, dan kemudian **Ready**.

Anda dapat menggulir, memilih, dan menyalin selama pembacaan berlangsung. Tab lembar lain aktif ketika lembar itu sudah dibaca. Buku kerja yang rusak dibuka sejauh yang dapat dibaca, dan sebuah pesan menyebutkan apa yang dilewati.

## Jika berkas tidak dapat dibuka

Jika JeffCrunch tidak dapat membuka berkas, ia menjelaskan alasannya dengan kata-kata sederhana dan membiarkan buku kerja yang sedang terbuka tetap seperti semula. Ia membedakan berkas yang kosong dari berkas yang bukan buku kerja sama sekali (misalnya dokumen PDF, gambar, dokumen teks, atau presentasi); paket zip yang terpotong atau rusak, yang biasanya berarti unduhan atau salinan terputus, sehingga salin ulang dari sumber aslinya; buku kerja yang dilindungi kata sandi, yang akan diminta (lihat [Buka buku kerja yang dilindungi kata sandi](open-password)); dan berkas compound yang tidak memuat buku kerja.

## Buku kerja terbaru

Halaman **Open** pada layar File mencantumkan buku kerja yang baru Anda buka. Klik kanan salah satunya untuk **menyematkannya** ke bagian atas daftar atau menghapusnya dari daftar.

## Menyimpan

Tekan **{key:Save}**, atau klik **File** lalu **Save**, untuk menyimpan perubahan ke buku kerja yang Anda buka. Untuk mempertahankan aslinya dan membuat berkas baru, klik **File** lalu **Save As**, dan pilih nama. Buku kerja dengan makro disimpan sebagai berkas **.xlsm**, templat sebagai **.xltx** atau **.xltm**, dan lainnya sebagai berkas **.xlsx**. Nama yang berakhiran jenis buku kerja lain tidak diterima, dan pesan menyebutkan akhiran yang harus dipakai; nama berakhiran **.xls**, **.ods**, **.csv**, **.tsv**, dan **.txt** membuat salinan, seperti dijelaskan di atas.

JeffCrunch hanya menyimpan apa yang Anda ubah. Semua yang lain dalam berkas, seperti lembar lain, bagan, gambar, makro, dan pengaturan yang tidak ditampilkan JeffCrunch, disalin apa adanya, byte demi byte. Pada lembar yang Anda ubah, hanya sel yang Anda ubah yang ditulis ulang, beserta rumus yang bergantung padanya, yang mendapat nilai barunya. Jika Anda tidak mengubah sel apa pun, berkasnya dibiarkan.

Jika program lain mengubah berkas setelah Anda membukanya, JeffCrunch tidak menimpanya tanpa bertanya, karena perubahan program lain akan hilang. Ia menanyakan apakah akan **Save a Copy**, **Overwrite** berkas itu, atau **Cancel**.

Berkas baru ditulis lebih dulu di sebelah berkas lama, dan hanya menggantikannya setelah lengkap. Jika terjadi kesalahan, Anda melihat pesan, dan berkas yang ada tetap seperti semula.

Jika rumus masih dihitung saat Anda menyimpan, JeffCrunch menunggu sampai selesai, sehingga berkas memuat hasilnya. Jika Anda menekan **Esc** untuk menghentikan penghitungan sementara itu, penyimpanan dibatalkan, dan bilah status memberi tahu Anda; simpan lagi saat Anda siap. JeffCrunch tidak menyertakan satu hal dalam berkas: daftar urutan rumus terakhir kali dihitung oleh suatu program (rantai penghitungan). Program yang membuka buku kerja berikutnya akan membuatnya lagi. Jika JeffCrunch tidak dapat menghitung sebagian rumus, atau Anda menghentikan penghitungan, berkas meminta program lain menghitung ulang semua rumus saat membuka buku kerja.

## Menutup dengan perubahan

Jika Anda menutup buku kerja yang memiliki perubahan belum disimpan, JeffCrunch menanyakan apakah akan **Save** perubahan itu, **Don't Save**, atau **Cancel** dan melanjutkan bekerja. Tanda bintang (*) di judul jendela menunjukkan adanya perubahan yang belum disimpan.

## Templat bawaan

Pada **File > New**, di bawah buku kerja kosong, terdapat buku kerja siap pakai dalam beberapa kelompok: **Finance** (anggaran bulanan, jadwal pinjaman, dan register buku cek), **Business** (faktur, laporan pengeluaran, lembar waktu kerja, daftar inventaris, catatan jarak tempuh, dan laporan penjualan), **Planning** (kalender dan rencana proyek), serta **Education** (buku nilai). Setiap templat menampilkan gambar kecil bagian atasnya. Klik salah satu untuk memulai buku kerja baru darinya. Ketik di kotak kuning. Angka lain dihitung untuk Anda. Buku kerja tidak memiliki berkas sendiri sampai Anda menyimpannya.
